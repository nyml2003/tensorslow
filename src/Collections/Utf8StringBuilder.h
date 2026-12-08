#ifndef TENSORSLOW_COLLECTIONS_UTF8STRINGBUILDER_H
#define TENSORSLOW_COLLECTIONS_UTF8STRINGBUILDER_H

#include <cstddef>
#include <cstdint>

#include "Collections/Utf8String.h"

namespace tensorslow::Collections {

/**
 * Utf8String 的构建器。
 *
 * Utf8String 是不可变的，但词法阶段需要"边解码边追加"，
 * 所以这里提供一个 64 字节内联的临时缓冲：
 *  - 短字面量（绝大多数）全程零分配；
 *  - 构建时一次性拷进 Utf8String（≤22 字节则落在它的 SSO 里）。
 *
 * 与 std::string 的区别：追加码点时直接做 UTF-8 编码，
 * 不需要先转成宽字符再转回来。
 */
class Utf8StringBuilder {
 public:
  Utf8StringBuilder() = default;
  ~Utf8StringBuilder();

  Utf8StringBuilder(const Utf8StringBuilder&) = delete;
  Utf8StringBuilder& operator=(const Utf8StringBuilder&) = delete;
  Utf8StringBuilder(Utf8StringBuilder&&) = delete;
  Utf8StringBuilder& operator=(Utf8StringBuilder&&) = delete;

  // 追加一个原始字节（用于 \xNN）
  void AppendByte(char byte);

  // 追加一个 Unicode 码点，按 UTF-8 编码（用于 \uXXXX 与源码字符）
  void AppendCodepoint(std::uint32_t codepoint);

  void AppendBytes(const char* data, std::size_t size);

  void Clear() { byteSize = 0; }

  [[nodiscard]] std::size_t Size() const { return byteSize; }
  [[nodiscard]] const char* Data() const {
    return heap != nullptr ? heap : inlineBuffer;
  }

  // 把已追加的字节定格成不可变字符串
  [[nodiscard]] Utf8String Build() const { return Utf8String(Data(), byteSize); }

 private:
  void Ensure(std::size_t extra);

  static constexpr std::size_t inlineCapacity = 64;

  char inlineBuffer[inlineCapacity] = {};
  char* heap = nullptr;
  std::size_t byteSize = 0;
  std::size_t capacity = inlineCapacity;
};

}  // namespace tensorslow::Collections

#endif  // TENSORSLOW_COLLECTIONS_UTF8STRINGBUILDER_H
