#include <cstdint>
#include <stdexcept>
#include <string>

#include "../TestFramework.h"

#include "Collections/Utf8String.h"

using namespace tensorslow::Collections;  // NOLINT

TEST(Utf8StringTest, EmptyAndBasics) {
  const Utf8String empty;
  EXPECT_TRUE(empty.Empty());
  EXPECT_EQ(empty.ByteSize(), 0U);
  EXPECT_TRUE(empty.IsInline());
  EXPECT_EQ(empty.Length(), 0U);

  const Utf8String ascii("hello");
  EXPECT_EQ(ascii.ByteSize(), 5U);
  EXPECT_EQ(ascii.Length(), 5U);
  EXPECT_EQ(ascii.ToStdString(), "hello");
  EXPECT_TRUE(ascii.IsValidUtf8());
}

TEST(Utf8StringTest, SmallStringOptimizationBoundary) {
  // 22 字节以内走内联
  const std::string inlineText(Utf8String::inlineCapacity, 'a');
  const Utf8String inlineStr(inlineText);
  EXPECT_EQ(inlineStr.ByteSize(), 22U);
  EXPECT_TRUE(inlineStr.IsInline());

  // 23 字节开始进堆
  const std::string heapText(Utf8String::inlineCapacity + 1, 'b');
  const Utf8String heapStr(heapText);
  EXPECT_EQ(heapStr.ByteSize(), 23U);
  EXPECT_FALSE(heapStr.IsInline());
  EXPECT_EQ(heapStr.ToStdString(), heapText);
}

TEST(Utf8StringTest, CodepointLengthAndAt) {
  const Utf8String cjk("中文");  // 每个 3 字节
  EXPECT_EQ(cjk.ByteSize(), 6U);
  EXPECT_EQ(cjk.Length(), 2U);
  EXPECT_EQ(cjk.At(0), 0x4E2DU);
  EXPECT_EQ(cjk.At(1), 0x6587U);

  const Utf8String emoji("a🎉b");  // emoji 4 字节
  EXPECT_EQ(emoji.Length(), 3U);
  EXPECT_EQ(emoji.At(0), static_cast<std::uint32_t>('a'));
  EXPECT_EQ(emoji.At(1), 0x1F389U);
  EXPECT_EQ(emoji.At(2), static_cast<std::uint32_t>('b'));

  EXPECT_THROW(static_cast<void>(cjk.At(2)), std::out_of_range);
}

TEST(Utf8StringTest, ValidatesUtf8) {
  EXPECT_TRUE(Utf8String("abc").IsValidUtf8());
  EXPECT_TRUE(Utf8String("中文").IsValidUtf8());
  EXPECT_TRUE(Utf8String("🎉").IsValidUtf8());

  // 孤立续字节
  EXPECT_FALSE(Utf8String(std::string_view("\x80", 1)).IsValidUtf8());
  // 截断的两字节序列
  EXPECT_FALSE(Utf8String(std::string_view("\xE4\xB8", 2)).IsValidUtf8());
  // overlong 编码
  EXPECT_FALSE(Utf8String(std::string_view("\xC0\x80", 2)).IsValidUtf8());
  // 代理区 U+D800
  EXPECT_FALSE(Utf8String(std::string_view("\xED\xA0\x80", 3)).IsValidUtf8());
  // 超过 U+10FFFF
  EXPECT_FALSE(
    Utf8String(std::string_view("\xF4\x90\x80\x80", 4)).IsValidUtf8()
  );
}

TEST(Utf8StringTest, HashAndEquality) {
  const Utf8String a("tensorslow");
  const Utf8String b("tensorslow");
  const Utf8String c("tensorsloW");
  EXPECT_EQ(a, b);
  EXPECT_NE(a, c);
  EXPECT_EQ(a.Hash(), b.Hash());
  EXPECT_NE(a.Hash(), c.Hash());

  // 内联与堆上的同一内容必须相等
  const std::string longText(64, 'x');
  const Utf8String longA(longText);
  const Utf8String longB(longText);
  EXPECT_EQ(longA, longB);
  EXPECT_EQ(longA.Hash(), longB.Hash());
  EXPECT_LT(Utf8String("a"), Utf8String("b"));
}

TEST(Utf8StringTest, CopyAndMoveSemantics) {
  const std::string longText(40, 'x');
  Utf8String original(longText);

  Utf8String copied(original);
  EXPECT_EQ(copied.ToStdString(), longText);
  EXPECT_NE(copied.Data(), original.Data());  // 堆上应各自持有

  Utf8String moved(std::move(copied));
  EXPECT_EQ(moved.ToStdString(), longText);
  EXPECT_TRUE(copied.Empty());  // 被移动后清空

  Utf8String assigned;
  assigned = original;
  EXPECT_EQ(assigned.ToStdString(), longText);

  Utf8String moveAssigned;
  moveAssigned = std::move(assigned);
  EXPECT_EQ(moveAssigned.ToStdString(), longText);
  EXPECT_TRUE(assigned.Empty());
}

TEST(Utf8StringTest, Concat) {
  const Utf8String hello("hello, ");
  const Utf8String world("世界");
  const Utf8String joined = hello.Concat(world);
  EXPECT_EQ(joined.ToStdString(), "hello, 世界");
  EXPECT_EQ(joined.Length(), 9U);
  EXPECT_TRUE(joined.IsValidUtf8());

  // 拼接后跨过 SSO 边界
  Utf8String acc;
  for (int i = 0; i < 10; ++i) {
    acc = acc.Concat(Utf8String("abc"));
  }
  EXPECT_EQ(acc.ByteSize(), 30U);
  EXPECT_FALSE(acc.IsInline());
  EXPECT_EQ(acc.ToStdString(), "abcabcabcabcabcabcabcabcabcabc");
}
