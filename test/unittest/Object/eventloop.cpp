
#include <memory>
#include <string>
// NOLINTBEGIN(*)
#include "../test_default.h"

#include "Function/BuiltinFunction.h"
#include "Object/Container/PyList.h"
#include "Object/Core/CoreHelper.h"
#include "Object/Core/PyNone.h"
#include "Object/Core/PyPromise.h"
#include "Object/Function/PyNativeFunction.h"
#include "Object/Number/PyInteger.h"
#include "Object/String/PyString.h"
#include "Runtime/EventLoop.h"
#include "Runtime/VirtualMachine.h"

using namespace tensorslow::Object;       // NOLINT
using namespace tensorslow::Collections;  // NOLINT
using namespace tensorslow::Runtime;      // NOLINT

namespace {
constexpr int64_t TEST_VALUE_1 = 100;
constexpr int64_t TEST_VALUE_2 = 2;
constexpr int64_t TEST_VALUE_3 = 5;

int64_t AsI64(const PyObjPtr& obj) {
  return obj->as<PyInteger>()->ToI64();
}

// 同步 resolve 的 executor
PyObjPtr MakeResolveExecutor(int64_t value) {
  return CreatePyNativeFunction([value](const PyObjPtr& args) {
    auto resolve = args->as<PyList>()->GetItem(0);
    tensorslow::Runtime::Evaluator::InvokeCallable(
      resolve, CreatePyList({CreatePyInteger(tensorslow::Index(value))})
    );
    return CreatePyNone();
  });
}

// 同步 reject 的 executor
PyObjPtr MakeRejectExecutor(const std::string& reason) {
  return CreatePyNativeFunction([reason](const PyObjPtr& args) {
    auto reject = args->as<PyList>()->GetItem(1);
    tensorslow::Runtime::Evaluator::InvokeCallable(
      reject, CreatePyList({CreatePyString(reason)})
    );
    return CreatePyNone();
  });
}
}  // namespace

class EventLoopTest : public ::testing::Test {
 protected:
  void SetUp() override {
    LoadBootstrapClasses();
    LoadRuntimeSupportClasses();
  }
  void TearDown() override {
    // 排空队列，避免用例之间互相污染
    EventLoop::Instance().Run();
  }
};

// then 链：回调必须经由事件循环异步执行，并且顺序正确
TEST_F(EventLoopTest, PromiseChaining) {
  auto promise = CreatePyPromise(MakeResolveExecutor(TEST_VALUE_1));
  auto promise2 =
    promise->Then(CreatePyNativeFunction([](const PyObjPtr& args) -> PyObjPtr {
      auto value = args->as<PyList>()->GetItem(0);
      return value->mul(CreatePyInteger(tensorslow::Index(TEST_VALUE_2)));
    }));
  auto promise3 =
    promise2->Then(CreatePyNativeFunction([](const PyObjPtr& args) -> PyObjPtr {
      auto value = args->as<PyList>()->GetItem(0);
      return value->add(CreatePyInteger(tensorslow::Index(TEST_VALUE_3)));
    }));

  // Run() 之前不应该有回调被执行
  EXPECT_EQ(promise3->GetState(), PyPromise::State::PENDING);
  EventLoop::Instance().Run();

  EXPECT_EQ(promise2->GetState(), PyPromise::State::FULFILLED);
  EXPECT_EQ(promise3->GetState(), PyPromise::State::FULFILLED);
  EXPECT_EQ(
    AsI64(promise3->GetValue()), TEST_VALUE_1 * TEST_VALUE_2 + TEST_VALUE_3
  );
}

// 回归：catch 挂在已经 fulfilled 的 promise 上时，必须把 value 透传给下游，
// 否则下游 promise 永远停在 PENDING（原实现的 bug）
TEST_F(EventLoopTest, CatchOnFulfilledIsTransparent) {
  auto promise = CreatePyPromise(MakeResolveExecutor(TEST_VALUE_1));
  bool handlerCalled = false;
  auto caught =
    promise->Catch(CreatePyNativeFunction([&handlerCalled](const PyObjPtr&) {
      handlerCalled = true;
      return CreatePyNone();
    }));

  EventLoop::Instance().Run();

  EXPECT_FALSE(handlerCalled);
  EXPECT_EQ(caught->GetState(), PyPromise::State::FULFILLED);
  EXPECT_EQ(AsI64(caught->GetValue()), TEST_VALUE_1);
}

// catch 正常捕获 rejection，并让下游 fulfilled
TEST_F(EventLoopTest, CatchHandlesRejection) {
  auto promise = CreatePyPromise(MakeRejectExecutor("boom"));
  auto caught = promise->Catch(
    CreatePyNativeFunction([](const PyObjPtr& args) -> PyObjPtr {
      auto reason = args->as<PyList>()->GetItem(0);
      EXPECT_EQ(reason->as<PyString>()->ToCppString(), "boom");
      return CreatePyInteger(tensorslow::Index(TEST_VALUE_3));
    })
  );

  EventLoop::Instance().Run();

  EXPECT_EQ(caught->GetState(), PyPromise::State::FULFILLED);
  EXPECT_EQ(AsI64(caught->GetValue()), TEST_VALUE_3);
}

// then 挂在上游 rejection 上时：不执行 onFulfilled，reason 原样传给下游
TEST_F(EventLoopTest, ThenSkipsHandlerOnRejection) {
  auto promise = CreatePyPromise(MakeRejectExecutor("upstream failed"));
  bool handlerCalled = false;
  auto chained =
    promise->Then(CreatePyNativeFunction([&handlerCalled](const PyObjPtr&) {
      handlerCalled = true;
      return CreatePyNone();
    }));

  EventLoop::Instance().Run();

  EXPECT_FALSE(handlerCalled);
  EXPECT_EQ(chained->GetState(), PyPromise::State::REJECTED);
  EXPECT_EQ(
    chained->GetValue()->as<PyString>()->ToCppString(), "upstream failed"
  );
}

// 一个 promise 只能 settle 一次，后续 resolve 必须被忽略
TEST_F(EventLoopTest, SettlesOnlyOnce) {
  PyObjPtr capturedResolve;
  auto promise = CreatePyPromise(
    CreatePyNativeFunction([&capturedResolve](const PyObjPtr& args) {
      capturedResolve = args->as<PyList>()->GetItem(0);
      return CreatePyNone();
    })
  );

  tensorslow::Runtime::Evaluator::InvokeCallable(
    capturedResolve, CreatePyList({CreatePyInteger(tensorslow::Index(1))})
  );
  tensorslow::Runtime::Evaluator::InvokeCallable(
    capturedResolve, CreatePyList({CreatePyInteger(tensorslow::Index(2))})
  );

  EXPECT_EQ(promise->GetState(), PyPromise::State::FULFILLED);
  EXPECT_EQ(AsI64(promise->GetValue()), 1);
}

// 回归：promise 不能通过 resolve/reject 闭包把自己引用住（引用环泄漏）。
// 把 resolve 存到外面、再丢掉 promise，promise 必须真正被析构。
TEST_F(EventLoopTest, PromiseDoesNotReferenceItself) {
  std::weak_ptr<PyPromise> weakPromise;
  {
    PyObjPtr capturedResolve;
    auto promise = CreatePyPromise(
      CreatePyNativeFunction([&capturedResolve](const PyObjPtr& args) {
        capturedResolve = args->as<PyList>()->GetItem(0);
        return CreatePyNone();
      })
    );
    weakPromise = promise;
    // 顺带挂一条链：回调里也不允许把上游 promise 强引用住
    auto chained =
      promise->Then(CreatePyNativeFunction([](const PyObjPtr&) -> PyObjPtr {
        return CreatePyNone();
      }));
    EXPECT_FALSE(chained->GetState() == PyPromise::State::FULFILLED);
  }
  EXPECT_TRUE(weakPromise.expired());
}
