#ifndef MOCKTAIL_WINDOW_WINDOW_VIDEO_DRIVER_H_
#define MOCKTAIL_WINDOW_WINDOW_VIDEO_DRIVER_H_

#include "window/video_driver_policy.h"

namespace mocktail {
namespace window {

bool ShouldUseAngleBackend();
bool ShouldUseNativeVulkanBackend();
bool ShouldUseAngleVulkanBackend();
bool ShouldUseAngleSwiftShader();

VideoDriverChoice ResolveConfiguredVideoDriverChoice();
void SanitizeSdlVideoDriverOverrides();

}  // namespace window
}  // namespace mocktail

#endif  // MOCKTAIL_WINDOW_WINDOW_VIDEO_DRIVER_H_
