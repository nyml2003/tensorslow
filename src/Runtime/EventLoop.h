#ifndef TENSORSLOW_RUNTIME_EVENTLOOP_H
#define TENSORSLOW_RUNTIME_EVENTLOOP_H

#include <mutex>
#include <queue>

#include "Object/Core/PyObject.h"

namespace tensorslow::Runtime {

/**
 * 单线程事件循环：微任务优先，宏任务每次只取一个，取完再回头清微任务。
 *
 * Run() 的语义是“跑到没有任务为止”：虚拟机在执行完模块代码后调用它，把模块里
 * 已经投递的 promise 回调排空后返回。因此这里不等待新任务到来。
 */
class EventLoop {
 private:
  std::queue<Object::PyObjPtr> macroTaskQueue;  // 宏任务队列
  std::queue<Object::PyObjPtr> microTaskQueue;  // 微任务队列
  mutable std::mutex queueMutex;
  bool running = false;

 public:
  static EventLoop& Instance();

  void Run();
  void Stop();

  void EnqueueTask(const Object::PyObjPtr& task);
  void EnqueueMicroTask(const Object::PyObjPtr& task);
  [[nodiscard]] bool Idle() const;
};

}  // namespace tensorslow::Runtime

#endif  // TENSORSLOW_RUNTIME_EVENTLOOP_H
