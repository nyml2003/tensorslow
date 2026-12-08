#include "Tools/Wrapper/EventBus.h"
#include <algorithm>

EventBus& EventBus::get_instance() {
  static EventBus instance;
  return instance;
}

EventId EventBus::subscribe(EventType type, const Callback& callback) {
  std::lock_guard<std::mutex> lock(mtx);
  EventId event_id = generate_id();
  subscriptions[type].push_back({.id = event_id, .callback = callback});
  return event_id;
}

void EventBus::unsubscribe(EventId event_id) {
  std::lock_guard<std::mutex> lock(mtx);
  for (auto& [type, handlerList] : subscriptions) {
    auto range = std::ranges::remove_if(
      handlerList,
      [event_id](const Subscription& subscription) {
        return subscription.id == event_id;
      }
    );
    handlerList.erase(range.begin(), range.end());
  }
}

void EventBus::publish(EventType type, const std::string& data) {
  // 先加锁把回调拷出来，再在锁外调用：回调里如果再次 subscribe/unsubscribe/
  // publish（例如日志回调里报错再发一个 ERROR 事件），持锁调用会直接自死锁。
  std::vector<Callback> callbacks;
  {
    std::lock_guard<std::mutex> lock(mtx);
    auto it = subscriptions.find(type);
    if (it == subscriptions.end()) {
      return;
    }
    callbacks.reserve(it->second.size());
    for (const auto& subscription : it->second) {
      callbacks.push_back(subscription.callback);
    }
  }
  for (const auto& callback : callbacks) {
    callback(data);
  }
}

EventId EventBus::generate_id() {
  return ++next_id;
}

// void EventBus::print_subscriptions() {
//   for (auto &[type, handlerList] : subscriptions) {
//     std::cout << "Event Type: " << type << std::endl;
//     for (const auto &subscription : handlerList) {
//       std::cout << "  Subscription ID: " << subscription.id << std::endl;
//     }
//   }
// }
// std::ostream &operator<<(std::ostream &os, const EventType &type) {
//   switch (type) {
//   case EventType::DATA:
//     os << "Data";
//     break;
//   case EventType::ERROR:
//     os << "Error";
//     break;
//   }
//   return os;
// }
