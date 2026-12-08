#include <cstdint>

#include "../TestFramework.h"

#include "Collections/InlineArray.h"

using tensorslow::Collections::InlineArray;  // NOLINT

TEST(InlineArrayTest, StaysInlineWithinCapacity) {
  InlineArray<std::uint32_t, 4> array;
  EXPECT_TRUE(array.Empty());
  EXPECT_TRUE(array.IsInline());
  for (std::uint32_t i = 0; i < 4; ++i) {
    array.PushBack(i);
  }
  EXPECT_EQ(array.Size(), 4U);
  EXPECT_TRUE(array.IsInline());  // 4 个以内零分配
  for (std::uint32_t i = 0; i < 4; ++i) {
    EXPECT_EQ(array[i], i);
  }
}

TEST(InlineArrayTest, SpillsToHeapBeyondCapacity) {
  InlineArray<std::uint32_t, 4> array;
  for (std::uint32_t i = 0; i < 9; ++i) {
    array.PushBack(i * 10);
  }
  EXPECT_EQ(array.Size(), 9U);
  EXPECT_FALSE(array.IsInline());
  for (std::uint32_t i = 0; i < 9; ++i) {
    EXPECT_EQ(array[i], i * 10);
  }
  // 预留后仍然是堆
  array.Reserve(64);
  EXPECT_EQ(array[8], 80U);
}

TEST(InlineArrayTest, CopyAndMoveSemantics) {
  InlineArray<std::uint32_t, 4> small;
  small.PushBack(1);
  InlineArray<std::uint32_t, 4> copiedSmall(small);
  EXPECT_EQ(copiedSmall[0], 1U);
  EXPECT_TRUE(copiedSmall.IsInline());

  InlineArray<std::uint32_t, 4> large;
  for (std::uint32_t i = 0; i < 20; ++i) {
    large.PushBack(i);
  }
  EXPECT_FALSE(large.IsInline());

  InlineArray<std::uint32_t, 4> copiedLarge(large);
  EXPECT_EQ(copiedLarge.Size(), 20U);
  EXPECT_FALSE(copiedLarge.IsInline());
  EXPECT_NE(copiedLarge.Data(), large.Data());  // 深拷贝
  EXPECT_EQ(copiedLarge[19], 19U);

  InlineArray<std::uint32_t, 4> moved(std::move(copiedLarge));
  EXPECT_EQ(moved.Size(), 20U);
  EXPECT_EQ(moved[19], 19U);
  EXPECT_TRUE(copiedLarge.Empty());

  InlineArray<std::uint32_t, 4> assigned;
  assigned = large;
  EXPECT_EQ(assigned.Size(), 20U);
  EXPECT_EQ(assigned[0], 0U);

  // 自赋值不应出错
  assigned = assigned;
  EXPECT_EQ(assigned.Size(), 20U);

  moved = std::move(assigned);
  EXPECT_EQ(moved.Size(), 20U);
  EXPECT_TRUE(assigned.Empty());
}

TEST(InlineArrayTest, ClearKeepsCapacity) {
  InlineArray<std::uint32_t, 4> array;
  for (std::uint32_t i = 0; i < 10; ++i) {
    array.PushBack(i);
  }
  array.Clear();
  EXPECT_TRUE(array.Empty());
  array.PushBack(42);
  EXPECT_EQ(array.Size(), 1U);
  EXPECT_EQ(array[0], 42U);
}
