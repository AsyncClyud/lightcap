#include "runtime/json_file.h"

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <utility>

#include "mocktail/atomic_file.h"
#include "mocktail/scoped_file_descriptor.h"

namespace mocktail {
namespace runtime {
namespace {

constexpr std::uintmax_t kMaximumJsonBytes = 16U * 1024U * 1024U;

}  // namespace

JsonFileReadResult ReadJsonObjectFile(const std::filesystem::path& path,
                                      std::string_view label) {
  const int descriptor = open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
  if (descriptor < 0) {
    if (errno == ENOENT) {
      return {};
    }
    return {JsonFileStatus::kInvalid,
            {},
            "cannot safely open " + std::string(label)};
  }
  const ScopedFileDescriptor file(descriptor);
  struct stat status{};
  if (fstat(file.get(), &status) != 0 || !S_ISREG(status.st_mode) ||
      status.st_size < 0 ||
      static_cast<std::uintmax_t>(status.st_size) > kMaximumJsonBytes) {
    return {JsonFileStatus::kInvalid,
            {},
            std::string(label) + " is not a bounded regular file"};
  }

  std::string bytes(static_cast<std::size_t>(status.st_size), '\0');
  std::size_t offset = 0;
  while (offset < bytes.size()) {
    const ssize_t count =
        read(file.get(), bytes.data() + offset, bytes.size() - offset);
    if (count < 0) {
      if (errno == EINTR) {
        continue;
      }
      return {JsonFileStatus::kInvalid,
              {},
              "cannot read " + std::string(label)};
    }
    if (count == 0) {
      return {JsonFileStatus::kInvalid,
              {},
              std::string(label) + " changed while being read"};
    }
    offset += static_cast<std::size_t>(count);
  }
  nlohmann::json parsed = nlohmann::json::parse(bytes, nullptr, false, true);
  std::fill(bytes.begin(), bytes.end(), '\0');
  if (parsed.is_discarded() || !parsed.is_object()) {
    return {JsonFileStatus::kInvalid,
            {},
            std::string(label) + " is not a JSON object"};
  }
  return {JsonFileStatus::kReady, std::move(parsed), {}};
}

bool WriteJsonFileAtomically(const std::filesystem::path& path,
                             const nlohmann::json& value,
                             const JsonFileWriteNames& names,
                             std::string* error) {
  const std::string label(names.label);
  file::AtomicWriteOptions options;
  options.temporary_prefix = std::string(names.temporary_prefix);
  const file::AtomicWriteResult written =
      file::WriteFileAtomically(path, value.dump(), options);
  switch (written.stage) {
    case file::AtomicWriteStage::kNone:
      return true;
    case file::AtomicWriteStage::kCreateDirectory:
      *error = "cannot create " + label + " directory";
      break;
    case file::AtomicWriteStage::kInspectTarget:
      *error = "cannot inspect " + std::string(names.target);
      break;
    case file::AtomicWriteStage::kSymlinkTarget:
      *error = std::string(names.target) + " is a symlink";
      break;
    case file::AtomicWriteStage::kCreateTemporary:
      *error = "cannot create temporary " + label;
      break;
    case file::AtomicWriteStage::kOpenDirectory:
      *error = "cannot open " + label + " directory for sync";
      break;
    case file::AtomicWriteStage::kSyncDirectory:
      *error = "cannot sync " + label + " directory";
      break;
    default:
      *error = "cannot atomically store " + label;
      break;
  }
  return false;
}

}  // namespace runtime
}  // namespace mocktail
