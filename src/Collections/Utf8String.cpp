#include "Collections/Utf8String.h"

#include <cstring>
#include <stdexcept>
#include <utility>

namespace tensorslow::Collections {

namespace {

constexpr std::uint32_t replacementChar = 0xFFFDU;

}  // namespace

bool DecodeUtf8(
  const char* data,
  std::size_t size,
  std::size_t& offset,
  std::uint32_t& codepoint
) {
  if (offset >= size) {
    return false;
  }
  const auto lead = static_cast<std::uint8_t>(data[offset]);
  std::size_t extra = 0;
  std::uint32_t value = 0;
  std::uint32_t minimum = 0;

  if (lead < 0x80U) {
    codepoint = lead;
    offset += 1;
    return true;
  }
  if ((lead & 0xE0U) == 0xC0U) {
    extra = 1;
    value = lead & 0x1FU;
    minimum = 0x80U;
  } else if ((lead & 0xF0U) == 0xE0U) {
    extra = 2;
    value = lead & 0x0FU;
    minimum = 0x800U;
  } else if ((lead & 0xF8U) == 0xF0U) {
    extra = 3;
    value = lead & 0x07U;
    minimum = 0x10000U;
  } else {
    return false;  // 续字节或非法首字节
  }

  if (offset + extra >= size) {
    return false;  // 截断：后续续字节不够
  }
  for (std::size_t i = 1; i <= extra; ++i) {
    const auto byte = static_cast<std::uint8_t>(data[offset + i]);
    if ((byte & 0xC0U) != 0x80U) {
      return false;
    }
    value = (value << 6U) | (byte & 0x3FU);
  }

  // overlong、代理区、越界
  if (value < minimum || value > 0x10FFFFU ||
      (value >= 0xD800U && value <= 0xDFFFU)) {
    return false;
  }

  codepoint = value;
  offset += extra + 1;
  return true;
}

Utf8String::Utf8String(const char* text) {
  if (text != nullptr) {
    AssignFrom(text, std::strlen(text));
  }
}

Utf8String::Utf8String(const char* data, std::size_t size) {
  if (data != nullptr) {
    AssignFrom(data, size);
  }
}

Utf8String::Utf8String(std::string_view text) {
  AssignFrom(text.data(), text.size());
}

Utf8String::Utf8String(const std::string& text) {
  AssignFrom(text.data(), text.size());
}

Utf8String::Utf8String(const Utf8String& other) {
  AssignFrom(other.Data(), other.byteSize);
}

Utf8String::Utf8String(Utf8String&& other) noexcept {
  byteSize = other.byteSize;
  heap = other.heap;
  if (heap == nullptr) {
    std::memcpy(inlineBuffer, other.inlineBuffer, byteSize + 1);
  } else {
    inlineBuffer[0] = '\0';
  }
  other.byteSize = 0;
  other.heap = nullptr;
  other.inlineBuffer[0] = '\0';
}

Utf8String& Utf8String::operator=(const Utf8String& other) {
  if (this != &other) {
    AssignFrom(other.Data(), other.byteSize);
  }
  return *this;
}

Utf8String& Utf8String::operator=(Utf8String&& other) noexcept {
  if (this != &other) {
    Release();
    byteSize = other.byteSize;
    heap = other.heap;
    if (heap == nullptr) {
      std::memcpy(inlineBuffer, other.inlineBuffer, byteSize + 1);
    }
    other.byteSize = 0;
    other.heap = nullptr;
    other.inlineBuffer[0] = '\0';
  }
  return *this;
}

Utf8String::~Utf8String() { Release(); }

void Utf8String::Release() {
  delete[] heap;
  heap = nullptr;
  byteSize = 0;
  inlineBuffer[0] = '\0';
}

void Utf8String::AssignFrom(const char* data, std::size_t size) {
  Release();
  byteSize = size;
  if (size <= inlineCapacity) {
    std::memcpy(inlineBuffer, data, size);
    inlineBuffer[size] = '\0';
    return;
  }
  heap = new char[size + 1];
  std::memcpy(heap, data, size);
  heap[size] = '\0';
}

bool Utf8String::IsValidUtf8() const {
  std::size_t offset = 0;
  std::uint32_t codepoint = 0;
  while (offset < byteSize) {
    if (!DecodeUtf8(Data(), byteSize, offset, codepoint)) {
      return false;
    }
  }
  return true;
}

std::size_t Utf8String::Length() const {
  const std::size_t cached = lengthCache.load(std::memory_order_relaxed);
  if (cached != lengthUnknown) {
    return cached;
  }
  std::size_t offset = 0;
  std::size_t count = 0;
  const char* data = Data();
  while (offset < byteSize) {
    std::uint32_t codepoint = 0;
    if (!DecodeUtf8(data, byteSize, offset, codepoint)) {
      offset += 1;  // 非法字节按一个替换字符算
    }
    count += 1;
  }
  lengthCache.store(count, std::memory_order_relaxed);
  return count;
}

std::uint32_t Utf8String::At(std::size_t index) const {
  // 只扫首字节、跳过续字节（0b10xxxxxx）来定位码点边界，
  // 比对每个码点做完整解码快一截；只对命中的那个码点解码。
  const auto* bytes = reinterpret_cast<const std::uint8_t*>(Data());
  std::size_t current = 0;
  for (std::size_t i = 0; i < byteSize; ++i) {
    if ((bytes[i] & 0xC0U) == 0x80U) {
      continue;  // 续字节，不是码点起点
    }
    if (current == index) {
      std::size_t offset = i;
      std::uint32_t codepoint = 0;
      if (!DecodeUtf8(Data(), byteSize, offset, codepoint)) {
        return replacementChar;
      }
      return codepoint;
    }
    current += 1;
  }
  throw std::out_of_range("Utf8String::At: index out of range");
}

std::uint64_t Utf8String::Hash() const {
  // 8 字节分段的乘法-异或混合（wyhash 风格）：
  // 比逐字节 FNV-1a 快数倍，分布也足够好，可直接当 dict 键。
  const auto* cursor = reinterpret_cast<const std::uint8_t*>(Data());
  std::size_t remaining = byteSize;
  std::uint64_t hash = 0x9E3779B97F4A7C15ULL ^
                       (static_cast<std::uint64_t>(remaining) *
                        0xC2B2AE3D27D4EB4FULL);
  while (remaining >= 8) {
    std::uint64_t chunk = 0;
    std::memcpy(&chunk, cursor, 8);
    chunk *= 0x87C37B91114253D5ULL;
    chunk ^= chunk >> 31U;
    chunk *= 0x4CF5AD432745937FULL;
    hash ^= chunk;
    hash = (hash << 27U) | (hash >> 37U);
    hash = hash * 5U + 0x52DCE729U;
    cursor += 8;
    remaining -= 8;
  }
  std::uint64_t tail = 0;
  if (remaining != 0) {
    std::memcpy(&tail, cursor, remaining);
  }
  hash ^= tail * 0xC2B2AE3D27D4EB4FULL;
  hash ^= hash >> 33U;
  hash *= 0xFF51AFD7ED558CCDULL;
  hash ^= hash >> 33U;
  return hash;
}

Utf8String Utf8String::Concat(const Utf8String& other) const {
  const std::size_t total = byteSize + other.byteSize;
  Utf8String result;
  if (total <= inlineCapacity) {
    // 目标内联：直接写进去，零分配
    std::memcpy(result.inlineBuffer, Data(), byteSize);
    std::memcpy(result.inlineBuffer + byteSize, other.Data(), other.byteSize);
    result.inlineBuffer[total] = '\0';
    result.byteSize = total;
    return result;
  }
  // 目标进堆：只分配一次，不再经过临时缓冲
  char* heap = new char[total + 1];
  std::memcpy(heap, Data(), byteSize);
  std::memcpy(heap + byteSize, other.Data(), other.byteSize);
  heap[total] = '\0';
  result.heap = heap;
  result.byteSize = total;
  return result;
}

}  // namespace tensorslow::Collections
