#include "mocktail/atomic_file.h"

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace mocktail {
namespace file {
namespace {

AtomicWriteResult Failure(AtomicWriteStage stage, int error_number = 0) {
  AtomicWriteResult result;
  result.stage = stage;
  result.error_number = error_number;
  return result;
}

}  // namespace

bool WriteAll(int descriptor, std::string_view bytes) {
  std::size_t offset = 0;
  while (offset < bytes.size()) {
    const ssize_t written =
        write(descriptor, bytes.data() + offset, bytes.size() - offset);
    if (written < 0) {
      if (errno == EINTR) {
        continue;
      }
      return false;
    }
    if (written == 0) {
      return false;
    }
    offset += static_cast<std::size_t>(written);
  }
  return true;
}

AtomicWriteResult WriteFileAtomically(const std::filesystem::path& path,
                                      std::string_view bytes,
                                      const AtomicWriteOptions& options) {
  std::filesystem::path parent = path.parent_path();
  if (parent.empty()) {
    parent = ".";
  }
  if (options.create_parent_directories) {
    std::error_code error;
    std::filesystem::create_directories(parent, error);
    if (error) {
      return Failure(AtomicWriteStage::kCreateDirectory, error.value());
    }
  }

  if (options.reject_symlink) {
    std::error_code error;
    const std::filesystem::file_status status =
        std::filesystem::symlink_status(path, error);
    if (!error && std::filesystem::is_symlink(status)) {
      return Failure(AtomicWriteStage::kSymlinkTarget);
    }
    if (error != std::errc::no_such_file_or_directory && error) {
      return Failure(AtomicWriteStage::kInspectTarget, error.value());
    }
  }

  std::string prefix = options.temporary_prefix;
  if (prefix.empty()) {
    prefix = "." + path.filename().string() + ".tmp.";
  }
  std::string pattern = (parent / (prefix + "XXXXXX")).string();
  std::vector<char> temporary(pattern.begin(), pattern.end());
  temporary.push_back('\0');
  const int descriptor = mkstemp(temporary.data());
  if (descriptor < 0) {
    return Failure(AtomicWriteStage::kCreateTemporary, errno);
  }

  bool stored = fcntl(descriptor, F_SETFD, FD_CLOEXEC) == 0 &&
                fchmod(descriptor, static_cast<mode_t>(options.mode)) == 0 &&
                WriteAll(descriptor, bytes);
  if (stored && options.sync_file) {
    stored = fsync(descriptor) == 0;
  }
  const int write_error = errno;
  if (close(descriptor) != 0 || !stored) {
    const int saved_errno = stored ? errno : write_error;
    (void)unlink(temporary.data());
    return Failure(AtomicWriteStage::kWrite, saved_errno);
  }

  if (options.validate) {
    std::string message = options.validate(temporary.data());
    if (!message.empty()) {
      (void)unlink(temporary.data());
      AtomicWriteResult result = Failure(AtomicWriteStage::kValidation);
      result.message = std::move(message);
      return result;
    }
  }

  if (rename(temporary.data(), path.c_str()) != 0) {
    const int saved_errno = errno;
    (void)unlink(temporary.data());
    return Failure(AtomicWriteStage::kRename, saved_errno);
  }
  if (!options.sync_directory) {
    return {};
  }

  const int directory =
      open(parent.c_str(), O_RDONLY | O_CLOEXEC | O_DIRECTORY);
  if (directory < 0) {
    if (options.directory_sync_failure_is_error) {
      return Failure(AtomicWriteStage::kOpenDirectory, errno);
    }
    return {};
  }
  const bool synced = fsync(directory) == 0;
  const int sync_error = errno;
  (void)close(directory);
  if (!synced && options.directory_sync_failure_is_error) {
    return Failure(AtomicWriteStage::kSyncDirectory, sync_error);
  }
  return {};
}

}  // namespace file
}  // namespace mocktail
