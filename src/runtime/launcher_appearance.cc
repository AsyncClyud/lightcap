#include "runtime/launcher_appearance.h"

#include <algorithm>
#include <cctype>

namespace mocktail {
namespace runtime {
namespace {

int HexValue(char character) {
  if (character >= '0' && character <= '9') return character - '0';
  if (character >= 'a' && character <= 'f') return character - 'a' + 10;
  if (character >= 'A' && character <= 'F') return character - 'A' + 10;
  return -1;
}

}  // namespace

std::optional<std::string> NormalizeHexColor(std::string_view value) {
  if (value.size() != 4 && value.size() != 7) return std::nullopt;
  if (value.front() != '#') return std::nullopt;
  std::string digits;
  if (value.size() == 4) {
    digits.reserve(6);
    for (std::size_t index = 1; index < value.size(); ++index) {
      const int digit = HexValue(value[index]);
      if (digit < 0) return std::nullopt;
      digits.push_back(value[index]);
      digits.push_back(value[index]);
    }
  } else {
    digits.reserve(6);
    for (std::size_t index = 1; index < value.size(); ++index) {
      if (HexValue(value[index]) < 0) return std::nullopt;
      digits.push_back(static_cast<char>(std::tolower(
          static_cast<unsigned char>(value[index]))));
    }
  }
  return "#" + digits;
}

bool ValidLauncherFontFamily(std::string_view value) {
  if (value.empty() || value.size() > 128) return false;
  return std::all_of(value.begin(), value.end(), [](unsigned char byte) {
    return byte >= 0x20 && byte != 0x7f;
  });
}

std::string CssQuotedFontFamily(std::string_view value) {
  std::string quoted = "\"";
  for (const char character : value) {
    if (character == '"' || character == '\\') quoted.push_back('\\');
    quoted.push_back(character);
  }
  quoted.push_back('"');
  return quoted;
}

}  // namespace runtime
}  // namespace mocktail
