#include "Collections/Utf8StringBuilder.h"

#include <cstdlib>
#include <cstring>
#include <new>

namespace tensorslow::Collections {

Utf8StringBuilder::~Utf8StringBuilder() { std::free(heap); }

void Utf8StringBuilder::Ensure(std::size_t extra) {
  if (byteSize + extra <= capacity) {
    return;
  }
  std::size_t newCapacity = capacity;
  while (newCapacity < byteSize + extra) {
    newCapacity *= 2;
  }
  auto* fresh = static_cast<char*>(std::malloc(newCapacity));
  if (fresh == nullptr) {
    throw std::bad_alloc();
  }
  std::memcpy(fresh, Data(), byteSize);
  std::free(heap);
  heap = fresh;
  capacity = newCapacity;
}

void Utf8StringBuilder::AppendByte(char byte) {
  Ensure(1);
  char* destination = heap != nullptr ? heap : inlineBuffer;
  destination[byteSize] = byte;
  byteSize += 1;
}

void Utf8StringBuilder::AppendBytes(const char* data, std::size_t size) {
  if (size == 0) {
    return;
  }
  Ensure(size);
  char* destination = heap != nullptr ? heap : inlineBuffer;
  std::memcpy(destination + byteSize, data, size);
  byteSize += size;
}

void Utf8StringBuilder::AppendCodepoint(std::uint32_t codepoint) {
  Ensure(4);
  char* destination = heap != nullptr ? heap : inlineBuffer;
  if (codepoint <= 0x7FU) {
    destination[byteSize] = static_cast<char>(codepoint);
    byteSize += 1;
    return;
  }
  if (codepoint <= 0x7FFU) {
    destination[byteSize] = static_cast<char>(0xC0U | (codepoint >> 6U));
    destination[byteSize + 1] = static_cast<char>(0x80U | (codepoint & 0x3FU));
    byteSize += 2;
    return;
  }
  if (codepoint <= 0xFFFFU) {
    destination[byteSize] = static_cast<char>(0xE0U | (codepoint >> 12U));
    destination[byteSize + 1] =
      static_cast<char>(0x80U | ((codepoint >> 6U) & 0x3FU));
    destination[byteSize + 2] = static_cast<char>(0x80U | (codepoint & 0x3FU));
    byteSize += 3;
    return;
  }
  destination[byteSize] = static_cast<char>(0xF0U | (codepoint >> 18U));
  destination[byteSize + 1] =
    static_cast<char>(0x80U | ((codepoint >> 12U) & 0x3FU));
  destination[byteSize + 2] =
    static_cast<char>(0x80U | ((codepoint >> 6U) & 0x3FU));
  destination[byteSize + 3] = static_cast<char>(0x80U | (codepoint & 0x3FU));
  byteSize += 4;
}

}  // namespace tensorslow::Collections
