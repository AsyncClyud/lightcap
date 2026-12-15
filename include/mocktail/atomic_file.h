#ifndef MOCKTAIL_ATOMIC_FILE_H_
#define MOCKTAIL_ATOMIC_FILE_H_

#include <filesystem>
#include <functional>
#include <string>
#include <string_view>

namespace mocktail {
namespace file {

// Failure point of an atomic replace. Callers map these to their own
// diagnostics; the OS error is preserved in AtomicWriteResult::error_number.
enum class AtomicWriteStage {
  kNone,
  kCreateDirectory,
  kInspectTarget,
  kSymlinkTarget,
  kCreateTemporary,
  kWrite,
  kRename,
  kOpenDirectory,
  kSyncDirectory,
  kValidation,
};

struct AtomicWriteResult {
  AtomicWriteStage stage = AtomicWriteStage::kNone;
  int error_number = 0;
  std::string message;

  bool ok() const { return stage == AtomicWriteStage::kNone; }
};

// Runs after the complete temporary file has been written and before it is
// renamed into place. A non-empty return value rejects the write.
using AtomicWriteValidator =
    std::function<std::string(const std::filesystem::path&)>;

struct AtomicWriteOptions {
  unsigned int mode = 0600;
  bool create_parent_directories = true;
  bool reject_symlink = true;
  bool sync_file = true;
  bool sync_directory = true;
  bool directory_sync_failure_is_error = true;
  // Defaults to ".<target filename>.tmp.". The helper appends "XXXXXX".
  std::string temporary_prefix;
  AtomicWriteValidator validate;
};

bool WriteAll(int descriptor, std::string_view bytes);

// Writes bytes to a same-directory temporary file and renames it over path.
// On failure the temporary file is removed. A rename that already succeeded
// is not undone when the directory sync then fails.
AtomicWriteResult WriteFileAtomically(const std::filesystem::path& path,
                                      std::string_view bytes,
                                      const AtomicWriteOptions& options = {});

}  // namespace file
}  // namespace mocktail

#endif  // MOCKTAIL_ATOMIC_FILE_H_
