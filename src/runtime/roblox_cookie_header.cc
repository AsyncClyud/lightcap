#include "runtime/roblox_cookie_header.h"

#include <algorithm>
#include <cctype>
#include <string>

namespace mocktail {
namespace runtime {
namespace {

bool CookieHasAttribute(const std::string& cookie, const char* attribute) {
  std::string lower_cookie = cookie;
  std::string lower_attribute = attribute ? attribute : "";
  std::transform(
      lower_cookie.begin(), lower_cookie.end(), lower_cookie.begin(),
      [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
  std::transform(
      lower_attribute.begin(), lower_attribute.end(), lower_attribute.begin(),
      [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
  return !lower_attribute.empty() &&
         lower_cookie.find(lower_attribute) != std::string::npos;
}

}  // namespace

std::string CookieForJNICookieManager(std::string_view cookie_header,
                                      const std::string& domain) {
  if (cookie_header.empty()) {
    return {};
  }
  std::string cookie(cookie_header);
  if (!CookieHasAttribute(cookie, "domain=")) {
    if (!cookie.empty() && cookie.back() != ';') {
      cookie += "; ";
    } else if (!cookie.empty()) {
      cookie += ' ';
    }
    cookie += "Domain=";
    cookie += domain.empty() ? "roblox.com" : domain;
  }
  return cookie;
}

}  // namespace runtime
}  // namespace mocktail
