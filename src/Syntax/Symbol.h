#ifndef TENSORSLOW_SYNTAX_SYMBOL_H
#define TENSORSLOW_SYNTAX_SYMBOL_H

#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <string_view>
#include <vector>

#include "Collections/Utf8String.h"

namespace tensorslow::Syntax {

// 标识符/键名不再存字符串，而是存一个 32 位符号 id（全局去重）
using Symbol = std::uint32_t;

inline constexpr Symbol noSymbol = 0xFFFFFFFFU;

/**
 * 符号表：所有名字只存一份，语法树里只放 4 字节的 Symbol。
 *
 * 实现是**开放寻址**的平表，而不是 std::unordered_map：
 *  - unordered_map 每个元素一次节点分配 + 指针追逐，而 interning 是
 *    词法阶段最热的操作（每个标识符一次）；
 *  - 平表把所有哈希值连续存放，探测时基本只碰一条 cacheline。
 *
 * 名字本体放 std::deque<std::string>（push_back 后已有元素地址稳定）。
 */
class NameTable {
 public:
  Symbol Intern(std::string_view name) {
    if (slots.empty()) {
      Rehash(256);
    }
    const std::uint64_t hash = Hash(name);
    std::size_t index = static_cast<std::size_t>(hash) & mask;
    while (slots[index] != emptySlot) {
      const Symbol candidate = static_cast<Symbol>(slots[index] - 1);
      if (hashes[index] == hash && Name(candidate) == name) {
        return candidate;
      }
      index = (index + 1) & mask;
    }

    const auto id = static_cast<Symbol>(names.size());
    names.emplace_back(name);
    slots[index] = id + 1;  // 0 表示空槽，所以 +1
    hashes[index] = hash;
    count += 1;
    // 负载因子超过 0.7 就扩容
    if (count * 10 > slots.size() * 7) {
      Rehash(slots.size() * 2);
    }
    return id;
  }

  [[nodiscard]] std::string_view Name(Symbol id) const {
    if (id == noSymbol || id >= names.size()) {
      return {};
    }
    return names[id].View();
  }

  [[nodiscard]] std::size_t Size() const { return names.size(); }

 private:
  static constexpr std::uint64_t emptySlot = 0;

  [[nodiscard]] static std::uint64_t Hash(std::string_view text) {
    // FNV-1a 64
    std::uint64_t hash = 1469598103934665603ULL;
    for (const char c : text) {
      hash ^= static_cast<unsigned char>(c);
      hash *= 1099511628211ULL;
    }
    return hash;
  }

  void Rehash(std::size_t capacity) {
    std::vector<std::uint64_t> oldSlots(slots);
    std::vector<std::uint64_t> oldHashes(hashes);
    slots.assign(capacity, emptySlot);
    hashes.assign(capacity, 0);
    mask = capacity - 1;
    for (std::size_t i = 0; i < oldSlots.size(); ++i) {
      if (oldSlots[i] == emptySlot) {
        continue;
      }
      const std::uint64_t hash = oldHashes[i];
      std::size_t index = static_cast<std::size_t>(hash) & mask;
      while (slots[index] != emptySlot) {
        index = (index + 1) & mask;
      }
      slots[index] = oldSlots[i];
      hashes[index] = hash;
    }
  }

  std::deque<Collections::Utf8String> names;
  std::vector<std::uint64_t> slots;
  std::vector<std::uint64_t> hashes;
  std::size_t mask = 0;
  std::size_t count = 0;
};

}  // namespace tensorslow::Syntax

#endif  // TENSORSLOW_SYNTAX_SYMBOL_H
