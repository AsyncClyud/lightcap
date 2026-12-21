#include "ui/launcher_model.h"

#include <gtest/gtest.h>
#include <stdlib.h>
#include <time.h>

#include <string>
#include <vector>

#include "runtime/launcher_appearance.h"
#include "ui/launcher_language.h"

namespace lightcap::ui {

using namespace mocktail::ui;
namespace {

using lightcap::session::PastServer;

std::vector<std::string> Keys(const std::vector<const Setting*>& settings) {
  std::vector<std::string> keys;
  for (const Setting* setting : settings) keys.emplace_back(setting->key);
  return keys;
}

// Local noon on 2026-12-10, so day labels don't depend on the machine's zone.
std::time_t Noon() {
  std::tm day{};
  day.tm_year = 2026 - 1900;
  day.tm_mon = 11;
  day.tm_mday = 10;
  day.tm_hour = 12;
  day.tm_isdst = -1;
  return std::mktime(&day);
}

PastServer Played(std::int64_t place, std::time_t when, std::string join = "") {
  PastServer server;
  server.place_id = place;
  server.job_id = "6f1d6a0e-5c1b-4d0e-9a51-1b2c3d4e5f60";
  server.public_server = join.empty();
  server.join_type = join;
  if (join == "private") server.link_code = "abc";
  if (join == "reserved") server.access_code = "def";
  server.last_played = when;
  return server;
}

TEST(LauncherModelTest, DefaultsToFourUsefulSettings) {
  EXPECT_EQ(Keys(ChosenQuickSettings("")),
            (std::vector<std::string>{"graphics.frame_rate_limit",
                                      "overlay.fps",
                                      "integrations.discord_rpc.enabled",
                                      "integrations.fleasion.enabled"}));
}

TEST(LauncherModelTest, KeepsTheSavedOrderAndDropsWhatItCannotShow) {
  EXPECT_EQ(Keys(ChosenQuickSettings(
                "overlay.ping,nope,overlay.ping,window.width,overlay.fps")),
            (std::vector<std::string>{"overlay.ping", "overlay.fps"}));
}

TEST(LauncherModelTest, ShowsAtMostFour) {
  EXPECT_EQ(ChosenQuickSettings("overlay.fps,overlay.ping,"
                                "integrations.fleasion.enabled,"
                                "integrations.discord_rpc.enabled,"
                                "graphics.frame_rate_limit")
                .size(),
            kQuickSettingsMax);
}

TEST(LauncherModelTest, TheVariableOverridesTheSavedChoiceForOneRun) {
  EXPECT_EQ(std::string(kQuickSettingsVariable), "LIGHTCAP_QUICK_SETTINGS");
  EXPECT_EQ(QuickSettingsInUse("overlay.fps", nullptr), "overlay.fps");
  EXPECT_EQ(QuickSettingsInUse("overlay.fps", "overlay.ping"), "overlay.ping");
  // Set but empty means the defaults, as for an unset key.
  EXPECT_EQ(QuickSettingsInUse("overlay.fps", ""), "");
}

TEST(LauncherModelTest, HomeBackgroundDefaultsToTheLightcapScene) {
  EXPECT_EQ(HomeBackgroundInUse("", nullptr, "", nullptr).kind,
            HomeBackground::kLightcap);
  EXPECT_EQ(HomeBackgroundInUse("lightcap", nullptr, "", nullptr).kind,
            HomeBackground::kLightcap);
  // A value from a newer release shows the scene rather than nothing.
  EXPECT_EQ(HomeBackgroundInUse("aurora", nullptr, "", nullptr).kind,
            HomeBackground::kLightcap);
  EXPECT_EQ(HomeBackgroundInUse("off", nullptr, "", nullptr).kind,
            HomeBackground::kOff);
}

TEST(LauncherModelTest, CustomHomeBackgroundNeedsAnAbsolutePicture) {
  const HomeBackgroundChoice custom =
      HomeBackgroundInUse("custom", nullptr, "/home/a/dusk.jpg", nullptr);
  EXPECT_EQ(custom.kind, HomeBackground::kCustom);
  EXPECT_EQ(custom.image, "/home/a/dusk.jpg");
  EXPECT_EQ(HomeBackgroundInUse("custom", nullptr, "", nullptr).kind,
            HomeBackground::kOff);
  EXPECT_EQ(HomeBackgroundInUse("custom", nullptr, "dusk.jpg", nullptr).kind,
            HomeBackground::kOff);
  // The picture is kept but unused while another background is chosen.
  EXPECT_EQ(HomeBackgroundInUse("off", nullptr, "/home/a/dusk.jpg", nullptr).image,
            "");
}

TEST(LauncherModelTest, HomeBackgroundVariablesOverrideForOneRun) {
  EXPECT_EQ(std::string(kHomeBackgroundVariable), "LIGHTCAP_HOME_BACKGROUND");
  EXPECT_EQ(std::string(kHomeBackgroundImageVariable),
            "LIGHTCAP_HOME_BACKGROUND_IMAGE");
  EXPECT_EQ(HomeBackgroundInUse("lightcap", "off", "", nullptr).kind,
            HomeBackground::kOff);
  const HomeBackgroundChoice custom =
      HomeBackgroundInUse("custom", nullptr, "/a.png", "/b.png");
  EXPECT_EQ(custom.image, "/b.png");
}

TEST(LauncherModelTest, WindowOpacityIsAPercentFromFiftyToAHundred) {
  EXPECT_EQ(std::string(kWindowOpacityVariable), "LIGHTCAP_WINDOW_OPACITY");
  EXPECT_EQ(WindowOpacityInUse("", nullptr), 100);
  EXPECT_EQ(WindowOpacityInUse("80", nullptr), 80);
  EXPECT_EQ(WindowOpacityInUse("80", "60"), 60);
  // Anything out of range or not a number keeps the window solid.
  EXPECT_EQ(WindowOpacityInUse("20", nullptr), 100);
  EXPECT_EQ(WindowOpacityInUse("101", nullptr), 100);
  EXPECT_EQ(WindowOpacityInUse("80%", nullptr), 100);
}

TEST(LauncherModelTest, LauncherBackgroundColorIsAHexColor) {
  EXPECT_EQ(std::string(kBackgroundColorVariable), "LIGHTCAP_BACKGROUND_COLOR");
  EXPECT_EQ(LauncherBackgroundColorInUse("", nullptr), "");
  EXPECT_EQ(LauncherBackgroundColorInUse("#1F1F23", nullptr), "#1f1f23");
  EXPECT_EQ(LauncherBackgroundColorInUse("#abc", nullptr), "#aabbcc");
  // The variable wins for one run; invalid values fall back to the theme.
  EXPECT_EQ(LauncherBackgroundColorInUse("#1f1f23", "#000000"), "#000000");
  EXPECT_EQ(LauncherBackgroundColorInUse("#gggggg", nullptr), "");
  EXPECT_EQ(LauncherBackgroundColorInUse("#1f1f23", "nope"), "");
  EXPECT_EQ(LauncherBackgroundColorInUse("red", nullptr), "");
}

TEST(LauncherModelTest, LauncherFontIsAValidFamilyName) {
  EXPECT_EQ(std::string(kLauncherFontVariable), "LIGHTCAP_LAUNCHER_FONT");
  EXPECT_EQ(LauncherFontInUse("", nullptr), "");
  EXPECT_EQ(LauncherFontInUse("DejaVu Sans", nullptr), "DejaVu Sans");
  EXPECT_EQ(LauncherFontInUse("DejaVu Sans", "Noto Sans"),
            "Noto Sans");
  EXPECT_EQ(LauncherFontInUse(std::string(129, 'a'), nullptr), "");
  EXPECT_EQ(LauncherFontInUse("Bad\nFont", nullptr), "");
  EXPECT_EQ(mocktail::runtime::CssQuotedFontFamily("DejaVu \"Sans\""),
            "\"DejaVu \\\"Sans\\\"\"");
}

TEST(LauncherModelTest, NothingValidFallsBackToTheDefaults) {
  EXPECT_EQ(ChosenQuickSettings("nope,window.width").size(), 4u);
}

TEST(LauncherModelTest, OffersOnlySwitchesAndChoices) {
  const std::vector<QuickSettingCandidate> candidates = QuickSettingCandidates();
  ASSERT_FALSE(candidates.empty());
  for (const QuickSettingCandidate& candidate : candidates) {
    const SettingKind kind = candidate.setting->kind;
    EXPECT_TRUE(kind == SettingKind::kToggle || kind == SettingKind::kChoice ||
                kind == SettingKind::kFrameRate)
        << candidate.setting->key;
    // A tile has no room for the question these ask before turning off.
    EXPECT_TRUE(candidate.setting->confirm_off_body.empty())
        << candidate.setting->key;
    EXPECT_FALSE(candidate.page_title.empty());
    // Home could not turn these back off.
    EXPECT_NE(candidate.setting->key, "runtime.headless");
    EXPECT_NE(candidate.setting->key, "launcher.open_game_directly");
  }
  for (const Setting* chosen : ChosenQuickSettings("")) {
    bool offered = false;
    for (const QuickSettingCandidate& candidate : candidates) {
      offered = offered || candidate.setting == chosen;
    }
    EXPECT_TRUE(offered) << chosen->key;
  }
}

TEST(LauncherModelTest, GivesEachSettingItsGroupForContext) {
  for (const QuickSettingCandidate& candidate : QuickSettingCandidates()) {
    if (candidate.setting->key == "overlay.fps") {
      EXPECT_EQ(candidate.context, "Performance overlay");
    }
    EXPECT_FALSE(candidate.context.empty()) << candidate.setting->key;
  }
  EXPECT_EQ(QuickSettingContext("overlay.fps"), "Performance overlay");
  EXPECT_EQ(QuickSettingContext("nope"), "");
}

TEST(LauncherModelTest, FormatsWhatItParses) {
  const std::string saved = FormatQuickSettings(ChosenQuickSettings(""));
  EXPECT_EQ(saved,
            "graphics.frame_rate_limit,overlay.fps,"
            "integrations.discord_rpc.enabled,integrations.fleasion.enabled");
  EXPECT_EQ(Keys(ChosenQuickSettings(saved)),
            Keys(ChosenQuickSettings("")));
}

TEST(LauncherModelTest, GroupsRejoinableServersByDayWithoutTeleports) {
  const std::time_t now = Noon();
  const std::vector<PastServer> servers = {
      Played(1, now - 600), Played(2, now - 3600, "teleport"),
      Played(3, now - 7200, "private"), Played(4, now - 86400, "reserved"),
      Played(5, now - 3 * 86400)};
  const std::vector<ServerDay> days = GroupServersByDay(servers, now);
  ASSERT_EQ(days.size(), 3u);
  EXPECT_EQ(days[0].label, "Today");
  ASSERT_EQ(days[0].servers.size(), 2u);
  EXPECT_EQ(days[0].servers[0].place_id, 1);
  EXPECT_EQ(days[0].servers[1].place_id, 3);
  EXPECT_EQ(days[1].label, "Yesterday");
  EXPECT_EQ(days[2].label, "Monday");
}

TEST(LauncherModelTest, RecentServersSkipTeleportsAndRepeats) {
  const std::time_t now = Noon();
  PastServer again = Played(1, now - 900);
  again.job_id = "0a1b2c3d-4e5f-4a6b-8c7d-9e0f1a2b3c4d";
  const std::vector<PastServer> recent = RecentServers(
      {Played(1, now - 60), Played(2, now - 120, "teleport"), again,
       Played(3, now - 300), Played(4, now - 400), Played(5, now - 500)},
      4);
  ASSERT_EQ(recent.size(), 4u);
  EXPECT_EQ(recent[0].place_id, 1);
  EXPECT_EQ(recent[1].place_id, 3);
  EXPECT_EQ(recent[3].place_id, 5);
}

TEST(LauncherModelTest, NamesAndLabels) {
  const std::time_t now = Noon();
  PastServer named = Played(920587237, now - 120);
  EXPECT_EQ(ServerName(named), "Place 920587237");
  named.place_name = "Tower Climb";
  EXPECT_EQ(ServerName(named), "Tower Climb");
  EXPECT_EQ(ServerKind(named), "Public");
  EXPECT_EQ(ServerKind(Played(1, now, "private")), "Private");
  EXPECT_EQ(ServerKind(Played(1, now, "reserved")), "Reserved");
  EXPECT_EQ(PlayedAgo(now - 30, now), "Just now");
  EXPECT_EQ(PlayedAgo(now - 120, now), "2 minutes ago");
  EXPECT_EQ(PlayedAgo(now - 3600, now), "1 hour ago");
  EXPECT_EQ(PlayedAgo(now - 86400, now), "Yesterday");
  EXPECT_EQ(PlayedAgo(now - 3 * 86400, now), "Monday");
  EXPECT_EQ(PlayedAgo(now - 30 * 86400, now), "Nov 10");
  EXPECT_EQ(PlayedAgo(now - 366 * 86400, now), "Dec 9, 2025");
}

TEST(LauncherModelTest, TranslatesLauncherTextAndElapsedTime) {
  SetLauncherLanguage(LauncherLanguage::kGerman);
  EXPECT_EQ(TranslateLauncherText("Jump back in"), "Weiterspielen");
  EXPECT_EQ(PlayedAgo(Noon() - 120, Noon()), "vor 2 Minuten");
  EXPECT_EQ(PlayedAgo(Noon() - 3600, Noon()), "vor 1 Stunde");
  EXPECT_EQ(ServerKind(Played(1, Noon(), "private")), "Privat");
  SetLauncherLanguage(LauncherLanguage::kRussian);
  EXPECT_EQ(TranslateLauncherText("Servers"), "Серверы");
  EXPECT_EQ(PlayedAgo(Noon() - 120, Noon()), "2 минуты назад");
  EXPECT_EQ(PlayedAgo(Noon() - 300, Noon()), "5 минут назад");
  EXPECT_EQ(PlayedAgo(Noon() - 7200, Noon()), "2 часа назад");
  EXPECT_EQ(PlayedAgo(Noon() - 18000, Noon()), "5 часов назад");
  EXPECT_EQ(LauncherLanguageInUse("en", "ru"), "ru");
  EXPECT_EQ(LauncherLanguageInUse("de", "fr"), "en");
  SetLauncherLanguage(LauncherLanguage::kEnglish);
  EXPECT_EQ(PlayedAgo(Noon() - 120, Noon()), "2 minutes ago");
}

}  // namespace
}  // namespace lightcap::ui
