// Language of the launcher and its settings window.
#ifndef LIGHTCAP_UI_LAUNCHER_LANGUAGE_H_
#define LIGHTCAP_UI_LAUNCHER_LANGUAGE_H_

#include <cstdint>
#include <string>
#include <string_view>

namespace lightcap::ui {

inline constexpr std::string_view kLauncherLanguageKey = "launcher.language";
inline constexpr char kLauncherLanguageVariable[] = "LIGHTCAP_LAUNCHER_LANGUAGE";

enum class LauncherLanguage : std::uint8_t { kEnglish, kGerman, kRussian };

bool ParseLauncherLanguage(std::string_view value, LauncherLanguage* language);
std::string_view LauncherLanguageName(LauncherLanguage language);
// The saved value, or the one-run environment override when valid.
std::string LauncherLanguageInUse(std::string_view saved,
                                  const char* variable);
LauncherLanguage CurrentLauncherLanguage();
void SetLauncherLanguage(LauncherLanguage language);
void SetLauncherLanguageFromValue(std::string_view value);

// The English text in the selected language, or the English text itself when
// there is no translation yet.
std::string_view TranslateLauncherText(std::string_view english);

enum class ElapsedUnit { kMinute, kHour };
std::string FormatElapsedAgo(long count, ElapsedUnit unit);

}  // namespace lightcap::ui

#endif  // LIGHTCAP_UI_LAUNCHER_LANGUAGE_H_
