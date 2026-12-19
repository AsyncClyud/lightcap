#include "runtime/system_info.h"

#include <gtest/gtest.h>

#include <string>

namespace mocktail {
namespace runtime {
namespace {

TEST(SystemInfoTest, FormatsEncodedVulkanVersions) {
  EXPECT_EQ(FormatVulkanVersion((1U << 22U) | (3U << 12U) | 296U),
            "1.3.296");
  EXPECT_EQ(FormatVulkanVersion(1U << 22U), "1.0.0");
}

TEST(SystemInfoTest, DetectsTheHostAndLeavesMissingPartsUnavailable) {
  const SystemInfo info = DetectSystemInfo();
  EXPECT_FALSE(info.os.empty());
  EXPECT_FALSE(info.kernel.empty());
  EXPECT_FALSE(info.architecture.empty());
  EXPECT_FALSE(info.cpu.empty());
  EXPECT_FALSE(info.memory.empty());
  EXPECT_FALSE(info.gpu.empty());
  EXPECT_FALSE(info.gpu_driver.empty());
  EXPECT_FALSE(info.vulkan_version.empty());
  EXPECT_FALSE(info.opengl_version.empty());
}

}  // namespace
}  // namespace runtime
}  // namespace mocktail
