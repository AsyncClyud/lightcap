#include "update/state_file.h"

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <array>
#include <cerrno>
#include <string>

#include "mocktail/atomic_file.h"

namespace mocktail::update {

nlohmann::json ReadStateFile(const std::filesystem::path& path) {
  const int descriptor =
      open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
  if (descriptor < 0) return nullptr;
  struct stat status{};
  if (fstat(descriptor, &status) != 0 || !S_ISREG(status.st_mode) ||
      status.st_size > 65536) {
    close(descriptor);
    return nullptr;
  }
  std::string contents;
  std::array<char, 4096> buffer{};
  for (;;) {
    const ssize_t size = read(descriptor, buffer.data(), buffer.size());
    if (size < 0 && errno == EINTR) continue;
    if (size < 0 || contents.size() + (size > 0 ? size : 0) > 65536) {
      close(descriptor);
      return nullptr;
    }
    if (size == 0) break;
    contents.append(buffer.data(), static_cast<std::size_t>(size));
  }
  close(descriptor);
  auto document = nlohmann::json::parse(contents, nullptr, false);
  return document.is_object() ? document : nlohmann::json(nullptr);
}

bool WriteStateFile(const std::filesystem::path& path,
                    const nlohmann::json& document) {
  const std::string contents = document.dump(2) + "\n";
  file::AtomicWriteOptions options;
  options.reject_symlink = false;
  return file::WriteFileAtomically(path, contents, options).ok();
}

}
