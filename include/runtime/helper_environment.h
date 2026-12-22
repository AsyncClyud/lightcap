#ifndef MOCKTAIL_RUNTIME_HELPER_ENVIRONMENT_H_
#define MOCKTAIL_RUNTIME_HELPER_ENVIRONMENT_H_

#include <cstring>
#include <vector>

namespace mocktail::runtime {

// Helpers do not consume FFlag overrides, which may exceed exec's environment
// string limit, or the game's Roblox credentials and proxy secrets. The
// non-dumpable settings window opts in to forwarding the cookie source so a
// Play click keeps the session before it has been saved. Borrow other entries
// without changing the parent process.
inline std::vector<char*> BuildHelperEnvironment(
    char* const* inherited, bool keep_cookie_environment = false) {
  constexpr const char* kAlwaysOmitted[] = {
      "MOCKTAIL_CLIENT_SETTINGS_OVERRIDES_JSON=",
      "MOCKTAIL_HTTP_PROXY_USERNAME=",
      "MOCKTAIL_HTTP_PROXY_PASSWORD=",
  };
  constexpr const char* kCookieOmitted[] = {
      "MOCKTAIL_ROBLOX_COOKIES=",
      "MOCKTAIL_COOKIE_FILE=",
  };
  std::vector<char*> result;
  for (char* const* entry = inherited; entry != nullptr && *entry != nullptr;
       ++entry) {
    bool omit = false;
    for (const char* prefix : kAlwaysOmitted) {
      if (std::strncmp(*entry, prefix, std::strlen(prefix)) == 0) {
        omit = true;
        break;
      }
    }
    if (!omit && !keep_cookie_environment) {
      for (const char* prefix : kCookieOmitted) {
        if (std::strncmp(*entry, prefix, std::strlen(prefix)) == 0) {
          omit = true;
          break;
        }
      }
    }
    if (!omit) {
      result.push_back(*entry);
    }
  }
  result.push_back(nullptr);
  return result;
}

}  // namespace mocktail::runtime

#endif  // MOCKTAIL_RUNTIME_HELPER_ENVIRONMENT_H_
