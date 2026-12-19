// What the launcher's Home and Servers pages show. No GTK, so it is tested
// without a display.
#ifndef LIGHTCAP_UI_LAUNCHER_MODEL_H_
#define LIGHTCAP_UI_LAUNCHER_MODEL_H_

#include <cstddef>
#include <ctime>
#include <string>
#include <string_view>
#include <vector>

#include "runtime/server_history.h"
#include "ui/settings_model.h"

namespace lightcap::ui {

using mocktail::ui::Setting;

inline constexpr std::string_view kQuickSettingsKey = "launcher.quick_settings";
inline constexpr char kQuickSettingsVariable[] = "LIGHTCAP_QUICK_SETTINGS";
inline constexpr std::size_t kQuickSettingsMax = 4;
// The Play bar's "Skip launcher" switch.
inline constexpr std::string_view kOpenGameDirectlyKey = "launcher.open_game_directly";

inline constexpr std::string_view kHomeBackgroundKey = "launcher.home_background";
inline constexpr char kHomeBackgroundVariable[] = "LIGHTCAP_HOME_BACKGROUND";
inline constexpr std::string_view kHomeBackgroundImageKey =
    "launcher.home_background_image";
inline constexpr char kHomeBackgroundImageVariable[] =
    "LIGHTCAP_HOME_BACKGROUND_IMAGE";

inline constexpr std::string_view kWindowOpacityKey = "launcher.window_opacity";
inline constexpr char kWindowOpacityVariable[] = "LIGHTCAP_WINDOW_OPACITY";
inline constexpr int kWindowOpacityMinimum = 50;

inline constexpr std::string_view kBackgroundColorKey =
    "launcher.background_color";
inline constexpr char kBackgroundColorVariable[] = "LIGHTCAP_BACKGROUND_COLOR";
inline constexpr std::string_view kLauncherFontKey = "launcher.font";
inline constexpr char kLauncherFontVariable[] = "LIGHTCAP_LAUNCHER_FONT";

// The launcher window and Home banner color as #rrggbb, or empty for the
// theme's own. The variable wins for one run; invalid values are ignored.
std::string LauncherBackgroundColorInUse(std::string_view saved,
                                         const char* variable);

// The family name for the launcher and its settings window, or empty for the
// theme's own. The variable wins for one run; invalid names are ignored.
std::string LauncherFontInUse(std::string_view saved, const char* variable);

// The launcher window's opacity in percent, the variable winning for one run.
// 100, a solid window, for anything outside kWindowOpacityMinimum to 100.
int WindowOpacityInUse(std::string_view saved, const char* variable);

// What fills the banner at the top of Home.
enum class HomeBackground { kLightcap, kOff, kCustom };

struct HomeBackgroundChoice {
  HomeBackground kind = HomeBackground::kLightcap;
  // The picture; set only for kCustom.
  std::string image;
};

// The saved choice and picture, each overridden for one run by its variable
// (null when unset). Custom without an absolute picture is Off, and an
// unknown choice is the Lightcap scene.
HomeBackgroundChoice HomeBackgroundInUse(std::string_view saved, const char* variable,
                                         std::string_view saved_image,
                                         const char* image_variable);

struct QuickSettingCandidate {
  const Setting* setting = nullptr;
  std::string_view page_title;
  // Its group's title, or the page's when the group has none: "Frame rate"
  // alone does not say it is the overlay's.
  std::string_view context;
};

std::vector<QuickSettingCandidate> QuickSettingCandidates();
std::string_view QuickSettingContext(std::string_view key);

// The rows named in `saved`, in its order, without repeats or keys that are
// not candidates, cut to kQuickSettingsMax. The defaults when none is left.
std::vector<const Setting*> ChosenQuickSettings(std::string_view saved);
// `variable` (the environment's value, or null) wins for this run.
std::string_view QuickSettingsInUse(std::string_view saved, const char* variable);
std::string FormatQuickSettings(const std::vector<const Setting*>& settings);

struct ServerDay {
  std::string label;
  std::vector<lightcap::session::PastServer> servers;
};

std::vector<ServerDay> GroupServersByDay(
    const std::vector<lightcap::session::PastServer>& servers,
    std::time_t now);
// The newest rejoinable server of each place, up to `count`.
std::vector<lightcap::session::PastServer> RecentServers(
    const std::vector<lightcap::session::PastServer>& servers,
    std::size_t count);

std::string ServerName(const lightcap::session::PastServer& server);
std::string ServerKind(const lightcap::session::PastServer& server);
std::string PlayedAgo(std::int64_t played, std::time_t now);

}  // namespace lightcap::ui

#endif  // LIGHTCAP_UI_LAUNCHER_MODEL_H_
