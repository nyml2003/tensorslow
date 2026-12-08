#include <utility>

#include "Object/Container/PyList.h"
#include "Object/Core/CoreHelper.h"
#include "Object/Core/PyNone.h"
#include "Object/Core/PyPromise.h"
#include "Object/Function/PyNativeFunction.h"
#include "Object/Iterator/IteratorHelper.h"
#include "Object/Object.h"
#include "Object/String/PyString.h"
#include "Runtime/EventLoop.h"
#include "Runtime/VirtualMachine.h"

namespace tensorslow::Object {

namespace {
// 约定一：executor 收到一对 (resolve, reject) —— 下标 0 和 1
constexpr Index kExecutorResolveArg = 0;
constexpr Index kExecutorRejectArg = 1;
// 约定二：调用 resolve(v) / reject(v) 时，值只在下标 0
constexpr Index kSettledValueArg = 0;

PyObjPtr ArgumentAt(const PyObjPtr& args, Index index) {
  return args->as<PyList>()->GetItem(index);
}
}  // namespace

PyPromise::PyPromise()
  : PyObject(PromiseKlass::Self()),
    state(State::PENDING),
    value(CreatePyNone()),
    onFulfilledCallbacks(CreatePyList()),
    onRejectedCallbacks(CreatePyList()) {}

void PyPromise::EnqueueCallback(
  const PyObjPtr& callback,
  const PyObjPtr& settledValue
) {
  Runtime::EventLoop::Instance().EnqueueMicroTask(
    CreatePyNativeFunction([callback, settledValue](const PyObjPtr&) {
      Runtime::Evaluator::InvokeCallable(
        callback, CreatePyList({settledValue})
      );
      return CreatePyNone();
    })
  );
}

void PyPromise::Settle(State newState, const PyObjPtr& newValue) {
  PyListPtr callbacks;
  {
    std::lock_guard<std::mutex> lock(mutex);
    if (state != State::PENDING) {
      return;  // 只允许 settle 一次
    }
    state = newState;
    value = newValue;
    callbacks =
      (newState == State::FULFILLED) ? onFulfilledCallbacks
                                     : onRejectedCallbacks;
    onFulfilledCallbacks = CreatePyList();
    onRejectedCallbacks = CreatePyList();
  }
  // 这里已经释放了锁：EnqueueMicroTask 会去拿事件循环的锁，而事件循环执行任务时
  // 又会回来拿 promise 的锁，锁顺序必须一致才不会死锁
  ForEach(callbacks, [newValue](const PyObjPtr& callback) {
    PyPromise::EnqueueCallback(callback, newValue);
  });
}

void PyPromise::Resolve(const PyObjPtr& newValue) {
  Settle(State::FULFILLED, newValue);
}

void PyPromise::Reject(const PyObjPtr& reason) {
  Settle(State::REJECTED, reason);
}

PyPromise::State PyPromise::GetState() const {
  std::lock_guard<std::mutex> lock(mutex);
  return state;
}

PyObjPtr PyPromise::GetValue() const {
  std::lock_guard<std::mutex> lock(mutex);
  return value;
}

void PyPromise::RegisterCallbacks(
  const PyObjPtr& onFulfilled,
  const PyObjPtr& onRejected
) {
  State currentState = State::PENDING;
  PyObjPtr currentValue;
  {
    std::lock_guard<std::mutex> lock(mutex);
    currentState = state;
    currentValue = value;
    if (currentState == State::PENDING) {
      onFulfilledCallbacks->Append(onFulfilled);
      onRejectedCallbacks->Append(onRejected);
      return;
    }
  }
  EnqueueCallback(
    currentState == State::FULFILLED ? onFulfilled : onRejected, currentValue
  );
}

PyPromisePtr CreatePyPromise(const PyObjPtr& executor) {
  auto promise = std::make_shared<PyPromise>();
  // resolve/reject 持有 promise 的强引用：p.then(f).then(g) 里的中间 promise 只被
  // “父 promise 的回调表”间接持有（回调里存着子 promise 的 resolve/reject）。
  // 若这里用 weak_ptr，中间 promise 会在 settle 之前就被析构，整条链静默断掉。
  //
  // 这不会形成引用环：promise 自己不持有 resolve/reject（executor 成员已删除），
  // 环只可能出现在“promise 的成员回调捕获 promise 自己”的时候。
  auto resolve = CreatePyNativeFunction([promise](const PyObjPtr& args) {
    promise->Resolve(ArgumentAt(args, kSettledValueArg));
    return CreatePyNone();
  });
  auto reject = CreatePyNativeFunction([promise](const PyObjPtr& args) {
    promise->Reject(ArgumentAt(args, kSettledValueArg));
    return CreatePyNone();
  });

  try {
    Runtime::Evaluator::InvokeCallable(
      executor, CreatePyList({resolve, reject})
    );
  } catch (const std::exception& e) {
    reject->Call(CreatePyList({CreatePyString(e.what())}));
  }
  return promise;
}

PyPromisePtr PyPromise::Then(const PyObjPtr& onFulfilled) {
  std::weak_ptr<PyPromise> weakSelf = shared_from_this()->as<PyPromise>();

  auto executor =
    CreatePyNativeFunction([weakSelf, onFulfilled](const PyObjPtr& args) {
      auto resolve = ArgumentAt(args, kExecutorResolveArg);
      auto reject = ArgumentAt(args, kExecutorRejectArg);

      // 上游 fulfilled：用 onFulfilled 的返回值 settle 下游；抛异常则 reject 下游
      auto onSettled = CreatePyNativeFunction(
        [onFulfilled, resolve, reject](const PyObjPtr& callbackArgs) {
          try {
            auto result = Runtime::Evaluator::InvokeCallable(
              onFulfilled,
              CreatePyList({ArgumentAt(callbackArgs, kSettledValueArg)})
            );
            Runtime::Evaluator::InvokeCallable(resolve, CreatePyList({result}));
          } catch (const std::exception& e) {
            Runtime::Evaluator::InvokeCallable(
              reject, CreatePyList({CreatePyString(e.what())})
            );
          }
          return CreatePyNone();
        }
      );

      // 上游 rejected：不执行 onFulfilled，直接把 reason 透传给下游
      auto onRejected =
        CreatePyNativeFunction([reject](const PyObjPtr& callbackArgs) {
          Runtime::Evaluator::InvokeCallable(
            reject,
            CreatePyList({ArgumentAt(callbackArgs, kSettledValueArg)})
          );
          return CreatePyNone();
        });

      if (auto self = weakSelf.lock()) {
        self->RegisterCallbacks(onSettled, onRejected);
      }
      return CreatePyNone();
    });
  return CreatePyPromise(executor);
}

PyPromisePtr PyPromise::Catch(const PyObjPtr& onRejected) {
  std::weak_ptr<PyPromise> weakSelf = shared_from_this()->as<PyPromise>();

  auto executor =
    CreatePyNativeFunction([weakSelf, onRejected](const PyObjPtr& args) {
      auto resolve = ArgumentAt(args, kExecutorResolveArg);
      auto reject = ArgumentAt(args, kExecutorRejectArg);

      // 上游 fulfilled：catch 不拦截，value 直接透传给下游 resolve。
      // 原实现漏了这一支，导致 .catch() 之后的下游 promise 永远 PENDING
      auto onFulfilled =
        CreatePyNativeFunction([resolve](const PyObjPtr& callbackArgs) {
          Runtime::Evaluator::InvokeCallable(
            resolve,
            CreatePyList({ArgumentAt(callbackArgs, kSettledValueArg)})
          );
          return CreatePyNone();
        });

      auto onSettled = CreatePyNativeFunction(
        [onRejected, resolve, reject](const PyObjPtr& callbackArgs) {
          try {
            auto result = Runtime::Evaluator::InvokeCallable(
              onRejected,
              CreatePyList({ArgumentAt(callbackArgs, kSettledValueArg)})
            );
            Runtime::Evaluator::InvokeCallable(resolve, CreatePyList({result}));
          } catch (const std::exception& e) {
            Runtime::Evaluator::InvokeCallable(
              reject, CreatePyList({CreatePyString(e.what())})
            );
          }
          return CreatePyNone();
        }
      );

      if (auto self = weakSelf.lock()) {
        self->RegisterCallbacks(onFulfilled, onSettled);
      }
      return CreatePyNone();
    });
  return CreatePyPromise(executor);
}

void PromiseKlass::Initialize() {
  if (IsInitialized()) {
    return;
  }
  InitKlass(CreatePyString("Promise")->as<PyString>(), Self());

  AddAttribute(
    CreatePyString("then"),
    CreatePyNativeFunction([](const PyObjPtr& args) -> PyObjPtr {
      auto argList = args->as<PyList>();
      auto promise = argList->GetItem(0)->as<PyPromise>();
      auto onFulfilled = argList->GetItem(1);
      return promise->Then(onFulfilled);
    })
  );
  AddAttribute(
    CreatePyString("catch"),
    CreatePyNativeFunction([](const PyObjPtr& args) -> PyObjPtr {
      auto argList = args->as<PyList>();
      auto promise = argList->GetItem(0)->as<PyPromise>();
      auto onRejected = argList->GetItem(1);
      return promise->Catch(onRejected);
    })
  );
  AddAttribute(
    CreatePyString("resolve"), CreatePyNativeFunction(PromiseResolve)
  );
  AddAttribute(CreatePyString("reject"), CreatePyNativeFunction(PromiseReject));

  SetInitialized();
}

PyObjPtr PromiseKlass::init(const PyObjPtr& /*typeObj*/, const PyObjPtr& args) {
  if (args->as<PyList>()->Length() != 1) {
    throw std::runtime_error("Promise constructor requires one argument");
  }
  auto executor = args->as<PyList>()->GetItem(0);
  return CreatePyPromise(executor);
}

auto PromiseResolve(const PyObjPtr& args) -> PyObjPtr {
  auto argList = args->as<PyList>();
  auto value = argList->GetItem(kSettledValueArg);
  if (value->Klass() == PromiseKlass::Self()) {
    return value;
  }
  auto executor = CreatePyNativeFunction([value](const PyObjPtr& executorArgs) {
    auto resolve = ArgumentAt(executorArgs, kExecutorResolveArg);
    return Runtime::Evaluator::InvokeCallable(resolve, CreatePyList({value}));
  });
  return CreatePyPromise(executor);
}

auto PromiseReject(const PyObjPtr& args) -> PyObjPtr {
  auto argList = args->as<PyList>();
  auto reason = argList->GetItem(kSettledValueArg);
  auto executor =
    CreatePyNativeFunction([reason](const PyObjPtr& executorArgs) {
      auto reject = ArgumentAt(executorArgs, kExecutorRejectArg);
      return Runtime::Evaluator::InvokeCallable(reject, CreatePyList({reason}));
    });
  return CreatePyPromise(executor);
}

}  // namespace tensorslow::Object
