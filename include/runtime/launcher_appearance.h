// Validation for the launcher's own appearance settings.
#ifndef MOCKTAIL_RUNTIME_LAUNCHER_APPEARANCE_H_
#define MOCKTAIL_RUNTIME_LAUNCHER_APPEARANCE_H_

#include <optional>
#include <string>
#include <string_view>

namespace mocktail {
namespace runtime {

// Returns the color as lowercase #rrggbb, or nullopt when `value` is not a
// #rgb or #rrggbb hex color.
std::optional<std::string> NormalizeHexColor(std::string_view value);

// True for a non-empty, bounded family name without control characters.
bool ValidLauncherFontFamily(std::string_view value);

// `value` as a CSS string literal, with quotes and backslashes escaped.
std::string CssQuotedFontFamily(std::string_view value);

}  // namespace runtime
}  // namespace mocktail

#endif  // MOCKTAIL_RUNTIME_LAUNCHER_APPEARANCE_H_
