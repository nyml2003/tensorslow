#ifndef TENSORSLOW_OBJECT_PYPROMISE_H
#define TENSORSLOW_OBJECT_PYPROMISE_H

#include <memory>
#include <mutex>

#include "Object/Core/Klass.h"
#include "Object/Core/PyObject.h"
#include "Object/Object.h"

namespace tensorslow::Object {

class PyPromise;
using PyPromisePtr = std::shared_ptr<PyPromise>;

/**
 * 极简 Promise（Promise/A+ 的核心子集）。
 *
 * 回调一律通过 Runtime::EventLoop 的微任务队列异步执行，不在 settle 的调用栈里
 * 直接跑用户代码 —— 否则递归 then 链会线性增长调用栈，且容易和事件循环互相等待。
 *
 * 注意：实现里刻意不持有“指向自己的 shared_ptr”（不给 executor / 回调捕获 self），
 * 因为 resolve/reject 闭包与回调列表都挂在 promise 自身，一旦形成环就永远不会释放
 * （本项目的 GC 目前是注释掉的）。
 */
class PyPromise : public PyObject {
 public:
  enum class State : std::uint8_t { PENDING, FULFILLED, REJECTED };

  PyPromise();

  PyPromisePtr Then(const PyObjPtr& onFulfilled);
  PyPromisePtr Catch(const PyObjPtr& onRejected);

  // 状态迁移：只有 PENDING 能迁移，重复 settle 被忽略（"只 settle 一次"）
  void Resolve(const PyObjPtr& newValue);
  void Reject(const PyObjPtr& reason);

  [[nodiscard]] State GetState() const;
  [[nodiscard]] PyObjPtr GetValue() const;

  // 注册一对回调：若已 settle 则立刻把对应的那个投递到微任务队列；否则挂起等待
  void RegisterCallbacks(
    const PyObjPtr& onFulfilled,
    const PyObjPtr& onRejected
  );

 private:
  void Settle(State newState, const PyObjPtr& newValue);

  // 把“用 settledValue 调用 callback”这件事投递成微任务
  static void EnqueueCallback(
    const PyObjPtr& callback,
    const PyObjPtr& settledValue
  );

  mutable std::mutex mutex;
  State state;
  PyObjPtr value;
  PyListPtr onFulfilledCallbacks;
  PyListPtr onRejectedCallbacks;
};

PyPromisePtr CreatePyPromise(const PyObjPtr& executor);

class PromiseKlass : public KlassBase<PromiseKlass> {
 public:
  void Initialize() override;
  PyObjPtr init(const PyObjPtr& typeObj, const PyObjPtr& args) override;
};

auto PromiseResolve(const PyObjPtr& args) -> PyObjPtr;
auto PromiseReject(const PyObjPtr& args) -> PyObjPtr;

}  // namespace tensorslow::Object

#endif  // TENSORSLOW_OBJECT_PYPROMISE_H
