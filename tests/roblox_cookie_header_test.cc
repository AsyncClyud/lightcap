#include "runtime/roblox_cookie_header.h"

#include <gtest/gtest.h>

#include <string>

namespace mocktail {
namespace runtime {
namespace {

TEST(RobloxCookieHeaderTest, ReturnsEmptyForEmptyCredential) {
  EXPECT_EQ(CookieForJNICookieManager("", "roblox.com"), "");
}

TEST(RobloxCookieHeaderTest, AddsDefaultDomainWhenMissing) {
  EXPECT_EQ(CookieForJNICookieManager(".ROBLOSECURITY=secret", ""),
            ".ROBLOSECURITY=secret; Domain=roblox.com");
}

TEST(RobloxCookieHeaderTest, KeepsTrailingSemicolonSpacing) {
  EXPECT_EQ(CookieForJNICookieManager("a=1;", "roblox.com"),
            "a=1; Domain=roblox.com");
}

TEST(RobloxCookieHeaderTest, KeepsExistingDomainCaseInsensitively) {
  EXPECT_EQ(CookieForJNICookieManager("a=1; DOMAIN=.example.com", "roblox.com"),
            "a=1; DOMAIN=.example.com");
}

TEST(RobloxCookieHeaderTest, UsesExplicitDomainWhenProvided) {
  EXPECT_EQ(CookieForJNICookieManager("a=1", "example.com"),
            "a=1; Domain=example.com");
}

}  // namespace
}  // namespace runtime
}  // namespace mocktail
