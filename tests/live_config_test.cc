#include "runtime/live_config.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <unistd.h>
#include <unordered_map>

#include "support/test_support.h"

namespace mocktail::runtime {
namespace {

using nightcap_test::MapEnvironment;

class LiveConfigTest : public ::testing::Test {
 protected:
  void SetUp() override {
    file_ = std::filesystem::temp_directory_path() /
            ("live_config_" + std::to_string(getpid()) + ".yaml");
    Save("version: 1\n");
  }
  void TearDown() override { std::filesystem::remove(file_); }

  void Save(const std::string& text) {
    const std::filesystem::path next = file_.string() + ".new";
    std::ofstream(next) << text;
    std::filesystem::rename(next, file_);
  }

  LiveConfigReloader Reloader(
      std::unordered_map<std::string, std::string> values = {}) {
    auto environment = std::make_shared<MapEnvironment>(std::move(values));
    const auto written = OverlayConfigReloader::Snapshot(file_).written;
    const auto launched = LoadRuntimeConfig(*environment, file_);
    return LiveConfigReloader(file_, environment, launched.config, written);
  }

  std::filesystem::path file_;
};

TEST_F(LiveConfigTest, AnUntouchedFileChangesNothing) {
  LiveConfigReloader reloader = Reloader();
  EXPECT_FALSE(reloader.Poll().has_value());
}

TEST_F(LiveConfigTest, ReportsASavedLiveSetting) {
  LiveConfigReloader reloader = Reloader();
  Save("version: 1\ninput:\n  controller_deadzone: 20\n");

  const auto change = reloader.Poll();

  ASSERT_TRUE(change.has_value());
  EXPECT_EQ(change->before.input_capabilities().controller_deadzone, 5);
  EXPECT_EQ(change->after.input_capabilities().controller_deadzone, 20);
  EXPECT_FALSE(reloader.Poll().has_value());
}

TEST_F(LiveConfigTest, AnEnvironmentOverrideOutlastsASave) {
  LiveConfigReloader reloader =
      Reloader({{"MOCKTAIL_CONTROLLER_DEADZONE", "7"}});
  Save("version: 1\ninput:\n  controller_deadzone: 20\n");

  EXPECT_FALSE(reloader.Poll().has_value());
}

TEST_F(LiveConfigTest, ARestartOnlySettingIsNotReported) {
  LiveConfigReloader reloader = Reloader();
  Save("version: 1\nwindow:\n  width: 1600\n");

  EXPECT_FALSE(reloader.Poll().has_value());
}

TEST_F(LiveConfigTest, ABrokenSaveKeepsTheLastGoodSettings) {
  LiveConfigReloader reloader = Reloader();
  Save("version: 1\ninput: [\n");
  EXPECT_FALSE(reloader.Poll().has_value());

  Save("version: 1\ninput:\n  raw_mouse: true\n");
  const auto change = reloader.Poll();

  ASSERT_TRUE(change.has_value());
  EXPECT_TRUE(change->after.input_capabilities().raw_mouse);
}

TEST_F(LiveConfigTest, ReportsPresenceTextAndTitle) {
  LiveConfigReloader reloader = Reloader();
  Save("version: 1\nwindow:\n  title: Other\n");
  ASSERT_TRUE(reloader.Poll().has_value());

  Save(
      "version: 1\nwindow:\n  title: Other\nintegrations:\n"
      "  discord_rpc:\n    show_place_name: false\n");
  const auto change = reloader.Poll();

  ASSERT_TRUE(change.has_value());
  EXPECT_FALSE(change->after.discord_rpc().show_place_name);
}

TEST_F(LiveConfigTest, ReportsAChangedDiscordApp) {
  LiveConfigReloader reloader = Reloader();
  Save("version: 1\nintegrations:\n  discord_rpc:\n    app: roblox\n");
  const auto change = reloader.Poll();

  ASSERT_TRUE(change.has_value());
  EXPECT_EQ(change->after.discord_rpc().application_id, "363445589247131668");
}

}  // namespace
}  // namespace mocktail::runtime
