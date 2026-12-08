#ifndef TENSORSLOW_RUNTIME_VALUESTACK_H
#define TENSORSLOW_RUNTIME_VALUESTACK_H

#include "Object/Container/PyList.h"
#include "Object/Core/PyObject.h"

#include <cstddef>
#include <memory>
#include <stdexcept>
#include <utility>

namespace tensorslow::Runtime {

/**
 * 虚拟机的操作数栈。
 *
 * 这是全项目最热的容器：每条字节码都要 Push/Pop 一到三次。之所以不复用
 * Collections::List，是因为它按"通用容器"设计：
 *   - 每次下标访问都做 ValidIndex 边界检查（热路径上是纯开销）
 *   - Push 取 by-value 形参，多一次 shared_ptr 拷贝
 *   - 1.5 倍扩容 + 每次扩容都重新分配
 *
 * 这里的取舍是：裸缓冲、2 倍扩容、只在空栈时检查；首次使用就按代码对象的
 * 栈深度预留容量，运行期基本不会再扩容。
 */
class ValueStack {
 public:
  ValueStack() = default;
  ValueStack(const ValueStack&) = delete;
  ValueStack& operator=(const ValueStack&) = delete;

  void Reserve(std::size_t capacity) {
    if (capacity > capacity_) {
      Reallocate(capacity);
    }
  }

  void Push(const Object::PyObjPtr& value) {
    EnsureRoom();
    data_[size_] = value;
    size_ += 1;
  }

  void Push(Object::PyObjPtr&& value) {
    EnsureRoom();
    data_[size_] = std::move(value);
    size_ += 1;
  }

  Object::PyObjPtr Pop() {
    if (size_ == 0) {
      throw std::runtime_error("ValueStack::Pop: 栈为空");
    }
    size_ -= 1;
    return std::move(data_[size_]);
  }

  [[nodiscard]] const Object::PyObjPtr& Top() const {
    if (size_ == 0) {
      throw std::runtime_error("ValueStack::Top: 栈为空");
    }
    return data_[size_ - 1];
  }

  [[nodiscard]] std::size_t Size() const { return size_; }
  [[nodiscard]] bool Empty() const { return size_ == 0; }

  // 弹出栈顶 count 个值，按原顺序组成实参列表（CALL_FUNCTION 用）
  Object::PyListPtr PopTop(std::size_t count) {
    if (count > size_) {
      throw std::runtime_error("ValueStack::PopTop: 栈深度不足");
    }
    const std::size_t start = size_ - count;
    auto list = Object::CreatePyList();
    for (std::size_t i = start; i < size_; ++i) {
      list->Append(data_[i]);
    }
    size_ = start;
    return list;
  }

  // 调试/序列化用：拷一份当前内容（不在热路径上）
  [[nodiscard]] Object::PyListPtr Snapshot() const {
    auto list = Object::CreatePyList();
    for (std::size_t i = 0; i < size_; ++i) {
      list->Append(data_[i]);
    }
    return list;
  }

 private:
  void EnsureRoom() {
    if (size_ == capacity_) {
      Reallocate(capacity_ == 0 ? 16 : capacity_ * 2);
    }
  }

  void Reallocate(std::size_t newCapacity) {
    auto fresh = std::make_unique<Object::PyObjPtr[]>(newCapacity);
    for (std::size_t i = 0; i < size_; ++i) {
      fresh[i] = std::move(data_[i]);
    }
    data_ = std::move(fresh);
    capacity_ = newCapacity;
  }

  std::unique_ptr<Object::PyObjPtr[]> data_;
  std::size_t size_ = 0;
  std::size_t capacity_ = 0;
};

}  // namespace tensorslow::Runtime

#endif  // TENSORSLOW_RUNTIME_VALUESTACK_H
