// Host facts shown on the launcher's system information page.
#ifndef MOCKTAIL_RUNTIME_SYSTEM_INFO_H_
#define MOCKTAIL_RUNTIME_SYSTEM_INFO_H_

#include <cstdint>
#include <string>

namespace mocktail {
namespace runtime {

struct SystemInfo {
  std::string os;
  std::string kernel;
  std::string architecture;
  std::string cpu;
  unsigned int cpu_threads = 0;
  std::string memory;
  std::string gpu;
  std::string gpu_driver;
  std::string vulkan_version;
  std::string opengl_version;
  std::string opengl_renderer;
};

// "1.3.296" for an encoded Vulkan version.
std::string FormatVulkanVersion(std::uint32_t version);

// Reads the host's hardware, OS, Vulkan loader/device and EGL/OpenGL ES
// details. Missing drivers or files produce "Unavailable" instead of failing.
SystemInfo DetectSystemInfo();

}  // namespace runtime
}  // namespace mocktail

#endif  // MOCKTAIL_RUNTIME_SYSTEM_INFO_H_
