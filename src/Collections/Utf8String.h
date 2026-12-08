#ifndef TENSORSLOW_COLLECTIONS_UTF8STRING_H
#define TENSORSLOW_COLLECTIONS_UTF8STRING_H

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace tensorslow::Collections {

/**
 * 自研 UTF-8 字符串（替换 std::string 与 List<Byte> 版本的热路径）。
 *
 * 设计取舍：
 *  - **不可变**：所有变换返回新串，省掉容量管理与迭代器失效问题，
 *    也让共享（例如作为字面量常量）天然安全。
 *  - **SSO 22 字节**：标识符、类型名、常见字面量都不进堆。
 *    sizeof(Utf8String) 在 64 位下是 40 字节（22 内联 + 指针 + 长度）。
 *  - **字节存储 + 按需解码**：UTF-8 本身是字节序自描述的，比较/哈希/切片
 *    直接按字节走，只有 Length()/At() 才做码点解码。
 *  - **不做每字节边界检查**：旧的 List<Byte> 每次 operator[] 都 ValidIndex，
 *    这里把检查留在构造与解码点。
 *
 * 非法 UTF-8 序列不会导致崩溃：IsValidUtf8() 显式报告，
 * Length()/At() 把非法字节当作一个 U+FFFD 处理。
 */
class Utf8String {
 public:
  static constexpr std::size_t inlineCapacity = 22;

  Utf8String() { inlineBuffer[0] = '\0'; }
  explicit Utf8String(const char* text);
  Utf8String(const char* data, std::size_t size);
  explicit Utf8String(std::string_view text);
  explicit Utf8String(const std::string& text);

  Utf8String(const Utf8String& other);
  Utf8String(Utf8String&& other) noexcept;
  Utf8String& operator=(const Utf8String& other);
  Utf8String& operator=(Utf8String&& other) noexcept;
  ~Utf8String();

  [[nodiscard]] const char* Data() const {
    return heap != nullptr ? heap : inlineBuffer;
  }
  [[nodiscard]] std::string_view View() const { return {Data(), byteSize}; }
  [[nodiscard]] std::size_t ByteSize() const { return byteSize; }
  [[nodiscard]] bool Empty() const { return byteSize == 0; }
  [[nodiscard]] bool IsInline() const { return heap == nullptr; }

  // UTF-8 合法性（拒绝 overlong、代理区、> U+10FFFF）
  [[nodiscard]] bool IsValidUtf8() const;

  // 码点数量；遇到非法字节按一个替换字符计。首次调用 O(n)，之后命中缓存。
  [[nodiscard]] std::size_t Length() const;

  // 第 index 个码点；index 越界抛 std::out_of_range
  [[nodiscard]] std::uint32_t At(std::size_t index) const;

  // FNV-1a 64，按字节计算
  [[nodiscard]] std::uint64_t Hash() const;

  [[nodiscard]] Utf8String Concat(const Utf8String& other) const;
  [[nodiscard]] std::string ToStdString() const {
    return std::string(View());
  }

  friend bool operator==(const Utf8String& lhs, const Utf8String& rhs) {
    return lhs.View() == rhs.View();
  }
  friend bool operator!=(const Utf8String& lhs, const Utf8String& rhs) {
    return !(lhs == rhs);
  }
  friend bool operator<(const Utf8String& lhs, const Utf8String& rhs) {
    return lhs.View() < rhs.View();
  }

 private:
  void Release();
  void AssignFrom(const char* data, std::size_t size);

  static constexpr std::size_t lengthUnknown = static_cast<std::size_t>(-1);

  std::size_t byteSize = 0;
  char* heap = nullptr;
  char inlineBuffer[inlineCapacity + 1] = {};
  // 码点数是惰性缓存：不可变字符串，算一次就够。
  // 用 atomic 是为了在"只读共享"场景下避免数据竞争（写入幂等）。
  mutable std::atomic<std::size_t> lengthCache{lengthUnknown};
};

// 解一个 UTF-8 码点：offset 前进，成功返回 true 并写入 codepoint
[[nodiscard]] bool DecodeUtf8(
  const char* data,
  std::size_t size,
  std::size_t& offset,
  std::uint32_t& codepoint
);

}  // namespace tensorslow::Collections

#endif  // TENSORSLOW_COLLECTIONS_UTF8STRING_H
