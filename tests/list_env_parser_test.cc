#include "runtime/list_env_parser.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>

namespace mocktail {
namespace runtime {
namespace {

TEST(ListEnvParserTest, RejectsMissingOrEmptyLists) {
  EXPECT_FALSE(OffsetListContains(nullptr, 0));
  EXPECT_FALSE(OffsetListContains("", 0));
  EXPECT_FALSE(OffsetListContains(" , ", 0));
  EXPECT_FALSE(IndexRangeListContains(nullptr, 0));
  EXPECT_FALSE(IndexRangeListContains("", 0));
}

TEST(ListEnvParserTest, MatchesDecimalAndHexOffsets) {
  EXPECT_TRUE(OffsetListContains("0x100, 0x200", 0x100));
  EXPECT_TRUE(OffsetListContains("0x100, 0x200", 0x200));
  EXPECT_FALSE(OffsetListContains("0x100, 0x200", 0x300));
  EXPECT_TRUE(OffsetListContains("4096", 4096));
  EXPECT_FALSE(OffsetListContains("4096x, 8192", 8192));
}

TEST(ListEnvParserTest, MatchesIndicesAndInclusiveRanges) {
  EXPECT_TRUE(IndexRangeListContains("0, 2-4, 8", 0));
  EXPECT_TRUE(IndexRangeListContains("0, 2-4, 8", 2));
  EXPECT_TRUE(IndexRangeListContains("0, 2-4, 8", 4));
  EXPECT_TRUE(IndexRangeListContains("0, 2-4, 8", 8));
  EXPECT_FALSE(IndexRangeListContains("0, 2-4, 8", 1));
  EXPECT_FALSE(IndexRangeListContains("0, 2-4, 8", 5));
  EXPECT_FALSE(IndexRangeListContains("2-", 2));
  EXPECT_FALSE(IndexRangeListContains("junk, 4", 4));
}

}  // namespace
}  // namespace runtime
}  // namespace mocktail
