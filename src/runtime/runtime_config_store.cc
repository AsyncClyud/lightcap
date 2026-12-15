#include "runtime/runtime_config_store.h"

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

#include "mocktail/atomic_file.h"
#include "runtime/environment.h"
#include "runtime/runtime_config_file.h"

namespace mocktail {
namespace runtime {
namespace {

// Validation reads the file alone. With the process environment, a variable
// such as MOCKTAIL_GRAPHICS_BACKEND would replace the file's value and hide
// a bad one.
class NoEnvironment final : public Environment {
 public:
  std::optional<std::string> Get(std::string_view) const override {
    return std::nullopt;
  }
};

std::string ErrorMessage(std::string_view action, int error_number) {
  return std::string(action) + ": " + std::strerror(error_number);
}

// Reads `path` as text. When `missing` is not null, a file that does not
// exist reads as empty text and sets it. At most one byte more than `limit`
// is read.
RuntimeConfigText ReadText(const std::filesystem::path& path, bool* missing,
                           std::size_t limit = kNoReadLimit) {
  RuntimeConfigText result;
  // Errors name the file, since more than one file is read this way.
  const std::string name = path.filename().string() + ": ";
  if (missing != nullptr) {
    *missing = false;
  }
  // O_NONBLOCK keeps a named pipe at this path from blocking the open.
  const int file =
      open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
  if (file < 0) {
    if (errno == ENOENT && missing != nullptr) {
      *missing = true;
      return result;
    }
    result.error =
        name + (errno == ELOOP ? "refusing to read through a symlink"
                               : ErrorMessage("cannot open the file", errno));
    return result;
  }
  struct stat metadata = {};
  if (fstat(file, &metadata) != 0 || !S_ISREG(metadata.st_mode)) {
    result.error = name + "the file must be a regular file";
    (void)close(file);
    return result;
  }
  char buffer[4096];
  while (true) {
    if (result.text.size() > limit) {
      break;
    }
    // One byte past the limit shows that the file is larger.
    const std::size_t room = limit - result.text.size();
    const ssize_t count = read(
        file, buffer, room < sizeof(buffer) ? room + 1 : sizeof(buffer));
    if (count < 0 && errno == EINTR) {
      continue;
    }
    if (count < 0) {
      result.error = name + ErrorMessage("cannot read the file", errno);
      result.text.clear();
      break;
    }
    if (count == 0) {
      break;
    }
    result.text.append(buffer, static_cast<std::size_t>(count));
  }
  (void)close(file);
  return result;
}

// Publishes `text` as `config_file` once `check` accepts it. `may_be_missing`
// lets the save create the file.
RuntimeConfigSaveResult Save(const std::filesystem::path& config_file,
                             std::string_view original, std::string_view text,
                             bool may_be_missing, const TextFileCheck& check) {
  RuntimeConfigSaveResult result;
  if (config_file.empty() || config_file.filename().empty()) {
    result.error = "the path must name a file";
    return result;
  }
  const std::string name = config_file.filename().string() + ": ";
  bool missing = false;
  // A file longer than `original` has changed, so no more of it is read.
  const RuntimeConfigText current = ReadText(
      config_file, may_be_missing ? &missing : nullptr, original.size());
  if (!current) {
    result.error = current.error;
    return result;
  }
  if (current.text != original) {
    result.error = name + "the file changed on disk since it was read";
    return result;
  }

  file::AtomicWriteOptions options;
  options.create_parent_directories = false;
  options.reject_symlink = false;
  options.temporary_prefix = "." + config_file.filename().string() + ".tmp.";
  options.directory_sync_failure_is_error = false;
  options.validate = check;
  const file::AtomicWriteResult written =
      file::WriteFileAtomically(config_file, text, options);
  switch (written.stage) {
    case file::AtomicWriteStage::kNone:
      return result;
    case file::AtomicWriteStage::kValidation:
      result.error = written.message;
      return result;
    case file::AtomicWriteStage::kCreateTemporary:
      result.error =
          name + ErrorMessage("cannot create a temporary file",
                              written.error_number);
      return result;
    case file::AtomicWriteStage::kWrite:
      result.error =
          name + ErrorMessage("cannot write the temporary file",
                              written.error_number);
      return result;
    case file::AtomicWriteStage::kRename:
      result.error = name + ErrorMessage("cannot replace the file",
                                         written.error_number);
      return result;
    default:
      result.error = name + "cannot save the file";
      return result;
  }
}

}  // namespace

RuntimeConfigText ReadRuntimeConfigText(
    const std::filesystem::path& config_file) {
  return ReadText(config_file, nullptr);
}

RuntimeConfigSaveResult SaveRuntimeConfigText(
    const std::filesystem::path& config_file, std::string_view original,
    std::string_view text) {
  // Settings the file already had that this build leaves out, such as ones a
  // nightly build wrote, may stay as they are. A save that adds or changes
  // one is refused. Save() refuses unless the file still holds `original`.
  std::vector<std::pair<std::string, std::string>> already_ignored;
  for (const IgnoredConfigKey& ignored :
       LoadRuntimeConfigText(NoEnvironment(), original).ignored) {
    already_ignored.emplace_back(ignored.key, ignored.value);
  }
  return Save(config_file, original, text, false,
              [&already_ignored](const std::filesystem::path& candidate) {
                const RuntimeConfigLoadResult loaded =
                    LoadRuntimeConfig(NoEnvironment(), candidate);
                if (!loaded) return loaded.error;
                for (const IgnoredConfigKey& ignored : loaded.ignored) {
                  if (std::find(already_ignored.begin(), already_ignored.end(),
                                std::pair(ignored.key, ignored.value)) ==
                      already_ignored.end()) {
                    return ignored.reason;
                  }
                }
                return std::string();
              });
}

RuntimeConfigText ReadOptionalTextFile(const std::filesystem::path& file,
                                       std::size_t limit) {
  bool missing = false;
  return ReadText(file, &missing, limit);
}

RuntimeConfigSaveResult SaveCheckedTextFile(const std::filesystem::path& file,
                                            std::string_view original,
                                            std::string_view text,
                                            const TextFileCheck& check) {
  return Save(file, original, text, true, check);
}

}  // namespace runtime
}  // namespace mocktail
