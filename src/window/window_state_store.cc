#include "window/window_state_store.h"

#define JSON_NOEXCEPTION 1
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <nlohmann/json.hpp>
#include <string>
#include <string_view>
#include <utility>

#include "mocktail/atomic_file.h"
#include "mocktail/scoped_file_descriptor.h"

namespace mocktail {
namespace window {
namespace {

constexpr int kSchemaVersion = 1;
constexpr std::uintmax_t kMaximumStateBytes = 32U * 1024U;
constexpr int kMaximumExtent = 16384;
constexpr int kMaximumCoordinateMagnitude = 131072;

Status InvalidState(std::string message) {
  return Status::Error(StatusCode::kInvalidArgument, std::move(message));
}

Status PlatformError(std::string message) {
  return Status::Error(StatusCode::kPlatformError, std::move(message));
}

bool IsValidState(const PersistedWindowState& state) {
  return state.width >= kMinimumWindowWidth &&
         state.width <= kMaximumExtent &&
         state.height >= kMinimumWindowHeight &&
         state.height <= kMaximumExtent &&
         (!state.has_configured_size ||
          (state.configured_width > 0 && state.configured_height > 0)) &&
         (!state.has_position || (state.x >= -kMaximumCoordinateMagnitude &&
                                  state.x <= kMaximumCoordinateMagnitude &&
                                  state.y >= -kMaximumCoordinateMagnitude &&
                                  state.y <= kMaximumCoordinateMagnitude));
}

bool ReadInteger(const nlohmann::json& object, const char* name, int* value) {
  const auto found = object.find(name);
  if (found == object.end() || !found->is_number_integer()) {
    return false;
  }
  const std::int64_t decoded = found->get<std::int64_t>();
  if (decoded < std::numeric_limits<int>::min() ||
      decoded > std::numeric_limits<int>::max()) {
    return false;
  }
  *value = static_cast<int>(decoded);
  return true;
}

bool ReadBoolean(const nlohmann::json& object, const char* name, bool* value) {
  const auto found = object.find(name);
  if (found == object.end() || !found->is_boolean()) {
    return false;
  }
  *value = found->get<bool>();
  return true;
}

}  // namespace

WindowStartupPresentationPlan PlanWindowStartupPresentation(
    const PersistedWindowState& state) {
  if (state.fullscreen) {
    return {true, false};
  }
  return {false, state.maximized};
}

WindowStateLoadResult LoadWindowState(const std::filesystem::path& path) {
  WindowStateLoadResult result;
  if (!path.is_absolute()) {
    result.status = InvalidState("window state path must be absolute");
    return result;
  }

  const int descriptor = open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
  if (descriptor < 0) {
    if (errno == ENOENT) {
      return result;
    }
    result.status = PlatformError("cannot safely open window state");
    return result;
  }
  const ScopedFileDescriptor file(descriptor);
  struct stat file_status{};
  if (fstat(file.get(), &file_status) != 0 || !S_ISREG(file_status.st_mode) ||
      file_status.st_size < 0 ||
      static_cast<std::uintmax_t>(file_status.st_size) > kMaximumStateBytes) {
    result.status = InvalidState("window state is not a bounded regular file");
    return result;
  }

  std::string bytes(static_cast<std::size_t>(file_status.st_size), '\0');
  std::size_t offset = 0;
  while (offset < bytes.size()) {
    const ssize_t count =
        read(file.get(), bytes.data() + offset, bytes.size() - offset);
    if (count < 0) {
      if (errno == EINTR) {
        continue;
      }
      result.status = PlatformError("cannot read window state");
      return result;
    }
    if (count == 0) {
      result.status = InvalidState("window state changed while being read");
      return result;
    }
    offset += static_cast<std::size_t>(count);
  }

  const nlohmann::json parsed =
      nlohmann::json::parse(bytes, nullptr, false, true);
  if (parsed.is_discarded() || !parsed.is_object()) {
    result.status = InvalidState("window state is not a JSON object");
    return result;
  }
  int schema_version = 0;
  const auto windowed = parsed.find("windowed");
  if (!ReadInteger(parsed, "schema_version", &schema_version) ||
      schema_version != kSchemaVersion || windowed == parsed.end() ||
      !windowed->is_object() ||
      !ReadInteger(*windowed, "width", &result.state.width) ||
      !ReadInteger(*windowed, "height", &result.state.height) ||
      !ReadBoolean(*windowed, "has_position", &result.state.has_position) ||
      !ReadBoolean(parsed, "fullscreen", &result.state.fullscreen) ||
      !ReadBoolean(parsed, "maximized", &result.state.maximized)) {
    result.status = InvalidState("window state has an unsupported schema");
    return result;
  }
  if (result.state.has_position &&
      (!ReadInteger(*windowed, "x", &result.state.x) ||
       !ReadInteger(*windowed, "y", &result.state.y))) {
    result.status = InvalidState("window state position is incomplete");
    return result;
  }
  const auto configured = parsed.find("configured");
  if (configured != parsed.end()) {
    if (!configured->is_object() ||
        !ReadInteger(*configured, "width",
                     &result.state.configured_width) ||
        !ReadInteger(*configured, "height",
                     &result.state.configured_height)) {
      result.status = InvalidState("window state configured size is malformed");
      return result;
    }
    result.state.has_configured_size = true;
  }
  if (!IsValidState(result.state)) {
    result.status = InvalidState("window state geometry is out of range");
    return result;
  }
  result.found = true;
  return result;
}

Status StoreWindowState(const std::filesystem::path& path,
                        const PersistedWindowState& state) {
  if (!path.is_absolute()) {
    return InvalidState("window state path must be absolute");
  }
  if (!IsValidState(state)) {
    return InvalidState("window state geometry is out of range");
  }

  nlohmann::json windowed = {
      {"has_position", state.has_position},
      {"width", state.width},
      {"height", state.height},
  };
  if (state.has_position) {
    windowed["x"] = state.x;
    windowed["y"] = state.y;
  }
  nlohmann::json encoded = {
      {"schema_version", kSchemaVersion},
      {"fullscreen", state.fullscreen},
      {"maximized", state.maximized},
      {"windowed", std::move(windowed)},
  };
  if (state.has_configured_size) {
    encoded["configured"] = {
        {"width", state.configured_width},
        {"height", state.configured_height},
    };
  }
  const std::string bytes = encoded.dump();

  // No fsync: this runs on the game's event loop, and a lost window
  // position only falls back to the default. The rename keeps readers from
  // seeing a partial file; a crash before writeback can leave it empty.
  file::AtomicWriteOptions options;
  options.sync_file = false;
  options.sync_directory = false;
  const file::AtomicWriteResult written =
      file::WriteFileAtomically(path, bytes, options);
  switch (written.stage) {
    case file::AtomicWriteStage::kNone:
      return Status::Ok();
    case file::AtomicWriteStage::kCreateDirectory:
      return PlatformError("cannot create window state directory");
    case file::AtomicWriteStage::kInspectTarget:
      return PlatformError("cannot inspect window state target");
    case file::AtomicWriteStage::kSymlinkTarget:
      return InvalidState("window state target is a symlink");
    case file::AtomicWriteStage::kCreateTemporary:
      return PlatformError("cannot create temporary window state");
    default:
      return PlatformError("cannot atomically store window state");
  }
}

}  // namespace window
}  // namespace mocktail
