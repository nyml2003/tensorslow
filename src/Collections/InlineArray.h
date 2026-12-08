#ifndef TENSORSLOW_COLLECTIONS_INLINEARRAY_H
#define TENSORSLOW_COLLECTIONS_INLINEARRAY_H

#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <new>
#include <span>
#include <type_traits>

namespace tensorslow::Collections {

/**
 * 带内联存储的小数组：≤ Inline 个元素时**零堆分配**。
 *
 * 为什么不用 std::vector：parser 里形参、实参、对象字面量的键都是
 * "绝大多数 0~4 个"的小集合，std::vector 每个都要一次 malloc + free。
 * 实测这一项占掉了解析阶段一半以上的分配次数。
 *
 * 限制：只支持可平凡拷贝的类型（Symbol / AstId / 指针等），
 * 这样扩容可以直接 memcpy，也不需要元素级构造析构。
 */
template <class T, std::size_t Inline>
class InlineArray {
  static_assert(std::is_trivially_copyable_v<T>, "InlineArray 只支持平凡可拷贝类型");
  static_assert(Inline > 0, "内联容量必须大于 0");

 public:
  InlineArray() = default;

  InlineArray(const InlineArray& other) { Assign(other); }

  InlineArray& operator=(const InlineArray& other) {
    if (this != &other) {
      Release();
      Assign(other);
    }
    return *this;
  }

  InlineArray(InlineArray&& other) noexcept { Steal(other); }

  InlineArray& operator=(InlineArray&& other) noexcept {
    if (this != &other) {
      Release();
      Steal(other);
    }
    return *this;
  }

  ~InlineArray() { Release(); }

  void PushBack(const T& value) {
    if (size == capacity) {
      Grow();
    }
    data[size] = value;
    size += 1;
  }

  void Clear() { size = 0; }

  void Reserve(std::size_t newCapacity) {
    if (newCapacity > capacity) {
      Reallocate(newCapacity);
    }
  }

  [[nodiscard]] std::size_t Size() const { return size; }
  [[nodiscard]] bool Empty() const { return size == 0; }
  [[nodiscard]] const T* Data() const { return data; }
  [[nodiscard]] T* Data() { return data; }
  [[nodiscard]] std::span<const T> View() const { return {data, size}; }
  // 当前是否还在内联缓冲里（测试用）
  [[nodiscard]] bool IsInline() const {
    return data == reinterpret_cast<const T*>(inlineStorage);
  }

  T& operator[](std::size_t index) { return data[index]; }
  const T& operator[](std::size_t index) const { return data[index]; }

 private:
  void Release() {
    if (data != Buffer()) {
      std::free(data);
    }
    data = Buffer();
    size = 0;
    capacity = Inline;
  }

  void Assign(const InlineArray& other) {
    size = other.size;
    if (size <= Inline) {
      data = Buffer();
      capacity = Inline;
    } else {
      data = static_cast<T*>(std::malloc(sizeof(T) * size));
      capacity = size;
    }
    std::memcpy(data, other.data, sizeof(T) * size);
  }

  void Steal(InlineArray& other) {
    size = other.size;
    if (other.data == other.Buffer()) {
      data = Buffer();
      capacity = Inline;
      std::memcpy(data, other.data, sizeof(T) * size);
    } else {
      data = other.data;
      capacity = other.capacity;
      other.data = other.Buffer();
      other.capacity = Inline;
    }
    other.size = 0;
  }

  void Grow() { Reallocate(capacity == 0 ? 1 : capacity * 2); }

  void Reallocate(std::size_t newCapacity) {
    T* fresh = static_cast<T*>(std::malloc(sizeof(T) * newCapacity));
    if (fresh == nullptr) {
      throw std::bad_alloc();
    }
    std::memcpy(fresh, data, sizeof(T) * size);
    if (data != Buffer()) {
      std::free(data);
    }
    data = fresh;
    capacity = newCapacity;
  }

  [[nodiscard]] T* Buffer() {
    return reinterpret_cast<T*>(inlineStorage);
  }

  T* data = reinterpret_cast<T*>(inlineStorage);
  std::size_t size = 0;
  std::size_t capacity = Inline;
  alignas(T) unsigned char inlineStorage[sizeof(T) * Inline];
};

}  // namespace tensorslow::Collections

#endif  // TENSORSLOW_COLLECTIONS_INLINEARRAY_H
