#include <chrono>
#include <functional>
#include <print>
#include <queue>
#include <thread>
#include <vector>

#include "final_implementations/monitor.hpp"

class ThreadPool {
 private:
  using Task = std::move_only_function<void()>;
  using TaskQueue = std::queue<Task>;

 public:
  explicit ThreadPool(std::size_t numThreads)
      : tasks_{TaskQueue{}} {
    for (std::size_t i = 0; i < numThreads; ++i) {
      threads_.emplace_back(&ThreadPool::processing_loop, this,
                            stopSource_.get_token());
    }
  }

  ~ThreadPool() { cancel(); }

  auto cancel() -> void {
    {
      auto queue = tasks_.getAccess();
      stopSource_.request_stop();
    }
    tasks_.cancel_wait();
  }

  template <typename F>
  auto enqueue(F&& f) -> bool {
    auto queueAccess = tasks_.getAccess();
    if (stopSource_.stop_requested()) {
      return false;
    }
    queueAccess->push(std::forward<F>(f));
    return true;
  }

 private:
  auto processing_loop(std::stop_token stopToken) -> void {
    while (not stopToken.stop_requested()) {
      auto task = tasks_
                      .wait_unique([](const TaskQueue& queue) {
                        return not queue.empty();
                      })
                      .transform([](auto&& queueAccess) {
                        auto front =
                            std::move(queueAccess->front());
                        queueAccess->pop();
                        return front;
                      });
      if (not task) {
        break;
      }
      try {
        (*task)();
      } catch (const std::exception& e) {
        std::println("Task failed: {}", e.what());
      } catch (...) {
        std::println("Task failed");
      }
    }
  }

  Monitor<TaskQueue> tasks_;
  std::stop_source stopSource_;
  std::vector<std::jthread> threads_;
};

int main() {
  using std::chrono_literals::operator""ms;

  auto pool = ThreadPool{4};

  auto enqueueAll = std::jthread([&pool] {
    for (int i = 0; i < 8; ++i) {
      auto result = pool.enqueue([i] {
        std::println("Task {} is running", i);
        std::this_thread::sleep_for(15ms);
      });
      if (result) {
        std::println("Task {} added to queue", i);
      } else {
        std::println(
            "Task {} not added to queue, pool cancelled", i);
      }
      std::this_thread::sleep_for(10ms);
    }
  });
  std::this_thread::sleep_for(60ms);
  pool.cancel();
}
// Listing 7.10: ThreadPool using Monitor pattern
