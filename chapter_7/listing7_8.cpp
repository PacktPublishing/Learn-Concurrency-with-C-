#include <functional>
#include <print>
#include <thread>

#include "final_implementations/concurrent_queue.hpp"

class ThreadPool {
 private:
  using Task = std::move_only_function<void()>;
  using TaskQueue = ConcurrentQueue<Task>;
  using PopResult = TaskQueue::ExpectedPopResult;
  using Expected = TaskQueue::ExpectedPopResult::value_type;
  using Unexpected = TaskQueue::ExpectedPopResult::error_type;

 public:
  explicit ThreadPool(std::size_t numThreads,
                      std::size_t maxTasks)
      : taskQueue_{maxTasks} {
    for (std::size_t i = 0; i < numThreads; ++i) {
      threads_.emplace_back(&ThreadPool::processing_loop, this,
                            stopSource_.get_token());
    }
  }
  ~ThreadPool() { cancel(); }

  auto cancel() -> void {
    stopSource_.request_stop();
    taskQueue_.cancel();
  }

  template <typename F>
  auto enqueue(F&& f) -> QueueOperationStatus {
    return taskQueue_.push(std::forward<F>(f));
  }

 private:
  auto processing_loop(std::stop_token stopToken) -> void {
    const auto id = std::this_thread::get_id();
    while (not stopToken.stop_requested()) {
      std::println("Thread id: {} waiting for task", id);
      std::ignore =
          taskQueue_.pop()
              .and_then([&id](Expected&& task) {
                std::println("Thread id: {} got task", id);
                task();
                std::println("Thread id: {} finished task", id);
                return PopResult{std::move(task)};
              })
              .or_else([&id](Unexpected&& status) {
                std::println(
                    "Unable to pop task from queue, status: {}",
                    toString(status));
                return PopResult{std::unexpected{status}};
              });
    }
    std::println("Thread id: {} finished", id);
  }

  TaskQueue taskQueue_;
  std::stop_source stopSource_;
  std::vector<std::jthread> threads_;
};

int main() {
  using std::chrono_literals::operator""s;
  using std::chrono_literals::operator""ms;

  const auto numThreads = 4;
  const auto maxTasks = 10;

  auto pool = ThreadPool{numThreads, maxTasks};

  auto enqueueAll = std::jthread([&pool, maxTasks] {
    for (const auto i : std::views::iota(0, maxTasks)) {
      auto result = pool.enqueue([i] {
        std::println("Running task: {}", i);
        std::this_thread::sleep_for(500ms);
        std::println("Task {} ended", i);
      });
      if (result == QueueOperationStatus::Success) {
        std::println("Task {} added", i);
      } else if (result == QueueOperationStatus::Cancelled) {
        std::println("Task {} not added, pool cancelled", i);
      } else {
        std::println("Task {} not added, pool full", i);
      }
      std::this_thread::sleep_for(10ms);
    }
  });
  std::this_thread::sleep_for(60ms);
  pool.cancel();
}
// Listing 7.8: Thread pool with ConcurrentQueue from Chapter 6
