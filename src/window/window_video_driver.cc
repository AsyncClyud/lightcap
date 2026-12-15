#include "window/window_video_driver.h"

#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_video.h>

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <vector>

#include "window/window_env.h"

namespace mocktail {
namespace window {
namespace {

bool StartsWith(const char* value, const char* prefix) {
  if (value == nullptr || prefix == nullptr) {
    return false;
  }
  return std::strncmp(value, prefix, std::strlen(prefix)) == 0;
}

bool HasWaylandSession() {
  return GetEnvNonEmpty("WAYLAND_DISPLAY") != nullptr &&
         GetEnvNonEmpty("XDG_RUNTIME_DIR") != nullptr;
}

std::vector<std::string_view> AvailableSdlVideoDrivers() {
  std::vector<std::string_view> drivers;
  const int count = SDL_GetNumVideoDrivers();
  if (count > 0) {
    drivers.reserve(static_cast<std::size_t>(count));
  }
  for (int index = 0; index < count; ++index) {
    const char* driver = SDL_GetVideoDriver(index);
    if (driver != nullptr && driver[0] != '\0') {
      drivers.emplace_back(driver);
    }
  }
  return drivers;
}

bool DropUnavailableSdlVideoDriverOverride(
    const char* variable,
    const std::vector<std::string_view>& available_drivers) {
  const char* requested = std::getenv(variable);
  if (requested == nullptr || requested[0] == '\0' ||
      HasAvailableVideoDriverCandidate(requested, available_drivers)) {
    return false;
  }
  if (unsetenv(variable) != 0) {
    std::fprintf(stderr,
                 "  [window] cannot clear unavailable %s override: %s\n",
                 variable, std::strerror(errno));
    return false;
  }
  std::fprintf(stderr,
               "  [window] ignoring unavailable %s override; using SDL "
               "automatic video-driver detection\n",
               variable);
  return true;
}

}  // namespace

bool ShouldUseAngleBackend() {
  const char* backend = GetEnvNonEmpty("MOCKTAIL_GRAPHICS_BACKEND");
  return StartsWith(backend, "angle") ||
         GetEnvNonEmpty("MOCKTAIL_ANGLE_LIB_DIR") != nullptr;
}

bool ShouldUseNativeVulkanBackend() {
  const char* backend = GetEnvNonEmpty("MOCKTAIL_GRAPHICS_BACKEND");
  return StringEquals(backend, "vulkan") ||
         StringEquals(backend, "native-vulkan") ||
         StringEquals(backend, "direct-vulkan");
}

bool ShouldUseAngleVulkanBackend() {
  const char* backend = GetEnvNonEmpty("MOCKTAIL_GRAPHICS_BACKEND");
  return StringEquals(backend, "angle-vulkan") ||
         StringEquals(backend, "angle-swiftshader");
}

bool ShouldUseAngleSwiftShader() {
  return StringEquals(GetEnvNonEmpty("MOCKTAIL_GRAPHICS_BACKEND"),
                      "angle-swiftshader");
}

VideoDriverChoice ResolveConfiguredVideoDriverChoice() {
  VideoDriverPolicyInput input;
  input.has_explicit_sdl_driver =
      GetEnvNonEmpty("SDL_VIDEODRIVER") != nullptr ||
      GetEnvNonEmpty("SDL_VIDEO_DRIVER") != nullptr;
  input.force_wayland = IsEnabledEnv("MOCKTAIL_FORCE_WAYLAND");
  input.force_x11 = IsEnabledEnv("MOCKTAIL_FORCE_X11") ||
                    IsEnabledEnv("MOCKTAIL_ANGLE_FORCE_X11");
  input.prefer_wayland =
      !IsDisabledEnv("MOCKTAIL_PREFER_WAYLAND") &&
      !StringEquals(GetEnvNonEmpty("MOCKTAIL_FORCE_WAYLAND"), "0");
  input.has_wayland_session = HasWaylandSession();
  input.has_x11_display = GetEnvNonEmpty("DISPLAY") != nullptr;
  return ResolveVideoDriverChoice(input);
}

void SanitizeSdlVideoDriverOverrides() {
  const std::vector<std::string_view> available_drivers =
      AvailableSdlVideoDrivers();
  if (available_drivers.empty()) {
    return;
  }
  (void)DropUnavailableSdlVideoDriverOverride("SDL_VIDEODRIVER",
                                              available_drivers);
  if (DropUnavailableSdlVideoDriverOverride("SDL_VIDEO_DRIVER",
                                            available_drivers)) {
    SDL_ResetHint(SDL_HINT_VIDEO_DRIVER);
  }
}

}  // namespace window
}  // namespace mocktail
