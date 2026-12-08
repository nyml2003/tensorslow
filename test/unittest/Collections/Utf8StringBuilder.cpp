#include <cstdint>
#include <string>

#include "../TestFramework.h"

#include "Collections/Utf8StringBuilder.h"

using tensorslow::Collections::Utf8String;
using tensorslow::Collections::Utf8StringBuilder;  // NOLINT

TEST(Utf8StringBuilderTest, AppendsAsciiAndBytes) {
  Utf8StringBuilder builder;
  builder.AppendBytes("hello", 5);
  builder.AppendByte('!');
  const Utf8String built = builder.Build();
  EXPECT_EQ(built.ToStdString(), "hello!");
  EXPECT_TRUE(built.IsValidUtf8());
  EXPECT_TRUE(built.IsInline());  // 短串应落在 SSO 里
}

TEST(Utf8StringBuilderTest, EncodesCodepointsByWidth) {
  Utf8StringBuilder builder;
  builder.AppendCodepoint('A');      // 1 字节
  builder.AppendCodepoint(0x00E9);   // é   2 字节
  builder.AppendCodepoint(0x4E2D);   // 中  3 字节
  builder.AppendCodepoint(0x1F389);  // 🎉 4 字节
  const Utf8String built = builder.Build();

  EXPECT_EQ(built.ToStdString(), "Aé中🎉");
  EXPECT_EQ(built.ByteSize(), 1U + 2U + 3U + 4U);
  EXPECT_EQ(built.Length(), 4U);
  EXPECT_TRUE(built.IsValidUtf8());
  EXPECT_EQ(built.At(3), 0x1F389U);
}

TEST(Utf8StringBuilderTest, SpillsPastInlineCapacity) {
  Utf8StringBuilder builder;
  for (int i = 0; i < 200; ++i) {
    builder.AppendCodepoint(0x4E2D);
  }
  EXPECT_EQ(builder.Size(), 600U);
  const Utf8String built = builder.Build();
  EXPECT_EQ(built.ByteSize(), 600U);
  EXPECT_EQ(built.Length(), 200U);
  EXPECT_FALSE(built.IsInline());

  // Clear 之后可以复用
  builder.Clear();
  EXPECT_EQ(builder.Size(), 0U);
  builder.AppendByte('x');
  EXPECT_EQ(builder.Build().ToStdString(), "x");
}
