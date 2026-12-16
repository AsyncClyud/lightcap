// Shared helpers for Lightcap tests.
#ifndef LIGHTCAP_TESTS_SUPPORT_TEST_SUPPORT_H_
#define LIGHTCAP_TESTS_SUPPORT_TEST_SUPPORT_H_

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

#include "runtime/environment.h"

namespace lightcap_test {

// Owns a unique directory under /tmp and removes it on destruction.
class TemporaryDirectory final {
 public:
  explicit TemporaryDirectory(const char* prefix = "/tmp/lightcap_test_") {
    std::string pattern = prefix;
    pattern += "XXXXXX";
    const char* created = mkdtemp(pattern.data());
    if (created != nullptr) path_ = created;
  }

  ~TemporaryDirectory() {
    std::error_code error;
    std::filesystem::remove_all(path_, error);
  }

  TemporaryDirectory(const TemporaryDirectory&) = delete;
  TemporaryDirectory& operator=(const TemporaryDirectory&) = delete;

  const std::filesystem::path& root() const { return path_; }
  const std::filesystem::path& path() const { return path_; }

 private:
  std::filesystem::path path_;
};

inline std::string ReadFile(const std::filesystem::path& path) {
  std::ifstream input(path, std::ios::binary);
  std::ostringstream content;
  content << input.rdbuf();
  return content.str();
}

inline bool WriteFile(const std::filesystem::path& path,
                      std::string_view contents) {
  const std::filesystem::path parent = path.parent_path();
  if (!parent.empty()) {
    std::error_code error;
    std::filesystem::create_directories(parent, error);
  }
  std::ofstream output(path, std::ios::binary | std::ios::trunc);
  output.write(contents.data(), static_cast<std::streamsize>(contents.size()));
  return output.good();
}

// Sets an environment variable for the lifetime of the object and restores the
// previous value (or absence) on destruction.
class ScopedEnvironment final {
 public:
  ScopedEnvironment(const char* name, const char* value) : name_(name) {
    const char* current = std::getenv(name);
    if (current != nullptr) {
      had_value_ = true;
      old_value_ = current;
    }
    setenv(name, value, 1);
  }

  ~ScopedEnvironment() {
    if (had_value_) {
      setenv(name_.c_str(), old_value_.c_str(), 1);
    } else {
      unsetenv(name_.c_str());
    }
  }

  ScopedEnvironment(const ScopedEnvironment&) = delete;
  ScopedEnvironment& operator=(const ScopedEnvironment&) = delete;

 private:
  std::string name_;
  std::string old_value_;
  bool had_value_ = false;
};

class MapEnvironment final : public mocktail::runtime::Environment {
 public:
  explicit MapEnvironment(
      std::unordered_map<std::string, std::string> values = {})
      : values_(std::move(values)) {}

  std::optional<std::string> Get(std::string_view name) const override {
    const auto found = values_.find(std::string(name));
    return found == values_.end() ? std::nullopt
                                  : std::optional<std::string>(found->second);
  }

  void Set(std::string name, std::string value) {
    values_[std::move(name)] = std::move(value);
  }

 private:
  std::unordered_map<std::string, std::string> values_;
};

}  // namespace lightcap_test

#endif  // LIGHTCAP_TESTS_SUPPORT_TEST_SUPPORT_H_
