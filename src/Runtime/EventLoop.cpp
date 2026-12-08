#include "Runtime/EventLoop.h"

#include <exception>
#include <utility>

#include "Object/Container/PyList.h"
#include "Runtime/VirtualMachine.h"

namespace tensorslow::Runtime {

EventLoop& EventLoop::Instance() {
  static EventLoop instance;
  return instance;
}

void EventLoop::Run() {
  std::unique_lock<std::mutex> lock(queueMutex);

  if (running) {
    // 重入（任务里又调 Run）：交给外层的循环继续排空，直接返回
    return;
  }
  running = true;

  while (running) {
    if (microTaskQueue.empty() && macroTaskQueue.empty()) {
      break;  // 没有任务了：虚拟机依赖这个语义，Run() 必须能返回
    }

    // 微任务优先；没有微任务时才取一个宏任务
    auto& source =
      microTaskQueue.empty() ? macroTaskQueue : microTaskQueue;
    auto task = source.front();
    source.pop();

    lock.unlock();
    try {
      Evaluator::InvokeCallable(task, Object::CreatePyList());
    } catch (...) {
      // 任务抛异常：复位状态再往外抛，避免事件循环永远停在 running
      lock.lock();
      running = false;
      throw;
    }
    lock.lock();
  }

  running = false;
}

void EventLoop::Stop() {
  std::lock_guard<std::mutex> lock(queueMutex);
  running = false;
}

void EventLoop::EnqueueTask(const Object::PyObjPtr& task) {
  std::lock_guard<std::mutex> lock(queueMutex);
  macroTaskQueue.push(task);
}

void EventLoop::EnqueueMicroTask(const Object::PyObjPtr& task) {
  std::lock_guard<std::mutex> lock(queueMutex);
  microTaskQueue.push(task);
}

bool EventLoop::Idle() const {
  std::lock_guard<std::mutex> lock(queueMutex);
  return macroTaskQueue.empty() && microTaskQueue.empty();
}

}  // namespace tensorslow::Runtime
