#include "mocktail/atomic_file.h"

#include <gtest/gtest.h>
#include <sys/stat.h>
#include <unistd.h>

#include <filesystem>
#include <string>

#include "support/test_support.h"

namespace mocktail {
namespace file {
namespace {

using lightcap_test::ReadFile;
using lightcap_test::TemporaryDirectory;
using lightcap_test::WriteFile;

TEST(AtomicFileTest, CreatesParentAndReplacesWithPrivateMode) {
  TemporaryDirectory directory;
  const std::filesystem::path path = directory.root() / "nested" / "state.json";

  ASSERT_TRUE(WriteFileAtomically(path, "first", {}).ok());
  EXPECT_EQ(ReadFile(path), "first");

  struct stat metadata = {};
  ASSERT_EQ(stat(path.c_str(), &metadata), 0);
  EXPECT_EQ(metadata.st_mode & 0777, 0600);

  ASSERT_TRUE(WriteFileAtomically(path, "second", {}).ok());
  EXPECT_EQ(ReadFile(path), "second");
}

TEST(AtomicFileTest, RejectsSymlinkTargetWithoutTouchingIt) {
  TemporaryDirectory directory;
  const std::filesystem::path target = directory.root() / "target";
  const std::filesystem::path link = directory.root() / "link";
  ASSERT_TRUE(WriteFile(target, "original"));
  ASSERT_EQ(symlink(target.c_str(), link.c_str()), 0);

  const AtomicWriteResult result = WriteFileAtomically(link, "replacement", {});
  EXPECT_EQ(result.stage, AtomicWriteStage::kSymlinkTarget);
  EXPECT_TRUE(std::filesystem::is_symlink(link));
  EXPECT_EQ(ReadFile(target), "original");
}

TEST(AtomicFileTest, ValidatorRejectsWithoutChangingTarget) {
  TemporaryDirectory directory;
  const std::filesystem::path path = directory.root() / "state.json";
  ASSERT_TRUE(WriteFile(path, "original"));

  AtomicWriteOptions options;
  options.validate = [](const std::filesystem::path& temporary) {
    EXPECT_EQ(ReadFile(temporary), "replacement");
    return std::string("not acceptable");
  };
  const AtomicWriteResult result =
      WriteFileAtomically(path, "replacement", options);
  EXPECT_EQ(result.stage, AtomicWriteStage::kValidation);
  EXPECT_EQ(result.message, "not acceptable");
  EXPECT_EQ(ReadFile(path), "original");

  std::size_t files = 0;
  for (const auto& entry :
       std::filesystem::directory_iterator(directory.root())) {
    (void)entry;
    ++files;
  }
  EXPECT_EQ(files, 1u);
}

TEST(AtomicFileTest, CanSkipFileAndDirectorySync) {
  TemporaryDirectory directory;
  const std::filesystem::path path = directory.root() / "state.json";

  AtomicWriteOptions options;
  options.sync_file = false;
  options.sync_directory = false;
  ASSERT_TRUE(WriteFileAtomically(path, "value", options).ok());
  EXPECT_EQ(ReadFile(path), "value");
}

}  // namespace
}  // namespace file
}  // namespace mocktail
