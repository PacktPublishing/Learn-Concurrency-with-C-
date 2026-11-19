#include <expected>
#include <functional>
#include <future>
#include <print>
#include <stdexcept>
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

  template <typename F>
  using FutureResult = std::expected<
      std::future<std::invoke_result_t<std::decay_t<F>>>,
      QueueOperationStatus>;

  template <typename F>
  auto submit(F&& f) -> FutureResult<F> {
    using Result = std::invoke_result_t<std::decay_t<F>>;
    auto task = std::packaged_task<Result()>(std::forward<F>(f));
    auto future = task.get_future();
    const auto status = enqueue(std::move(task));
    if (status != QueueOperationStatus::Success) {
      return std::unexpected(status);
    }
    return future;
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
                try {
                  task();
                } catch (const std::exception& e) {
                  std::println("Thread id: {} task failed: {}",
                               id, e.what());
                } catch (...) {
                  std::println("Thread id: {} task failed", id);
                }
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
  const auto numThreads = 4;
  const auto maxTasks = 10;

  auto pool = ThreadPool{numThreads, maxTasks};

  auto result = pool.submit([] { return 21 * 42; });
  auto fail =
      pool.submit([] { throw std::runtime_error{"error"}; });

  std::println("First task result: {}", result->get());
  try {
    fail->get();
  } catch (const std::exception& e) {
    std::println("Second task result: {}", e.what());
  }
}
// Listing 7.9: ThreadPool with improved submitting and error
// handling
