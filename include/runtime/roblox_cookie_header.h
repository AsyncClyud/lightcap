#ifndef MOCKTAIL_RUNTIME_ROBLOX_COOKIE_HEADER_H_
#define MOCKTAIL_RUNTIME_ROBLOX_COOKIE_HEADER_H_

#include <string>
#include <string_view>

namespace mocktail {
namespace runtime {

// Returns the desktop WebView cookie header, adding a Domain attribute when
// the source credential has none.
std::string CookieForJNICookieManager(std::string_view cookie_header,
                                      const std::string& domain);

}  // namespace runtime
}  // namespace mocktail

#endif  // MOCKTAIL_RUNTIME_ROBLOX_COOKIE_HEADER_H_
