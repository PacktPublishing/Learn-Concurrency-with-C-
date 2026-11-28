#include <coroutine>
#include <exception>
#include <optional>
#include <stdexcept>
#include <utility>

template <typename T>
struct Task {
  struct promise_type {
    std::optional<T> finalValue_;
    std::exception_ptr exception_;
    std::coroutine_handle<> continuation_ = nullptr;

    struct FinalAwaiter {
      auto await_ready() noexcept { return false; }
      auto await_suspend(std::coroutine_handle<promise_type>
                             finishedTaskHandle) noexcept {
        auto cont = finishedTaskHandle.promise().continuation_;
        return cont ? cont : std::noop_coroutine();
      }
      auto await_resume() noexcept {}
    };

    auto initial_suspend() noexcept {
      return std::suspend_always{};
    }
    auto final_suspend() noexcept { return FinalAwaiter{}; }

    auto get_return_object() {
      return Task{
          std::coroutine_handle<promise_type>::from_promise(
              *this)};
    }
    auto return_value(T v) { finalValue_.emplace(std::move(v)); }
    auto unhandled_exception() {
      exception_ = std::current_exception();
    }
  };

  using handle_type = std::coroutine_handle<promise_type>;

  auto await_ready() { return isDone(); }
  auto await_suspend(
      std::coroutine_handle<> continuation) noexcept {
    coroutineHandle_.promise().continuation_ = continuation;
    return coroutineHandle_;
  }
  auto await_resume() { return getResult(); }

  explicit Task(handle_type h) : coroutineHandle_(h) {}
  ~Task() {
    if (coroutineHandle_) {
      coroutineHandle_.destroy();
    }
  }

  Task(Task&& other) noexcept
      : coroutineHandle_(
            std::exchange(other.coroutineHandle_, nullptr)) {}
  Task& operator=(Task&& other) noexcept {
    if (this != &other) {
      if (coroutineHandle_) {
        coroutineHandle_.destroy();
      }
      coroutineHandle_ =
          std::exchange(other.coroutineHandle_, nullptr);
    }
    return *this;
  }
  Task(const Task&) = delete;
  Task& operator=(const Task&) = delete;

  auto resume() {
    if (coroutineHandle_ and not coroutineHandle_.done()) {
      coroutineHandle_.resume();
    }
  }

  auto isDone() const {
    return not coroutineHandle_ or coroutineHandle_.done();
  }

  auto getResult() -> T {
    if (not isDone()) {
      throw std::runtime_error("Coroutine not finished yet");
    }
    auto& promise = coroutineHandle_.promise();
    if (promise.exception_) {
      std::rethrow_exception(promise.exception_);
    }
    if (not promise.finalValue_) {
      throw std::runtime_error(
          "No value was returned (co_return missing?)");
    }
    return promise.finalValue_.value();
  }

 private:
  handle_type coroutineHandle_{nullptr};
};

template <>
struct Task<void> {
  struct promise_type {
    std::exception_ptr exception_;
    std::coroutine_handle<> continuation_ = nullptr;

    auto return_void() noexcept {}

    struct FinalAwaiter {
      auto await_ready() noexcept { return false; }
      auto await_suspend(
          std::coroutine_handle<promise_type> h) noexcept {
        auto cont = h.promise().continuation_;
        return cont ? cont : std::noop_coroutine();
      }
      auto await_resume() noexcept {}
    };

    auto initial_suspend() noexcept {
      return std::suspend_always{};
    }
    auto final_suspend() noexcept { return FinalAwaiter{}; }

    auto get_return_object() {
      return Task{
          std::coroutine_handle<promise_type>::from_promise(
              *this)};
    }
    auto unhandled_exception() {
      exception_ = std::current_exception();
    }
  };

  using handle_type = std::coroutine_handle<promise_type>;

  auto await_ready() { return isDone(); }
  auto await_suspend(
      std::coroutine_handle<> continuation) noexcept {
    coroutineHandle_.promise().continuation_ = continuation;
    return coroutineHandle_;
  }
  auto await_resume() { getResult(); }

  explicit Task(handle_type h) : coroutineHandle_(h) {}
  ~Task() {
    if (coroutineHandle_) {
      coroutineHandle_.destroy();
    }
  }

  Task(Task&& other) noexcept
      : coroutineHandle_(
            std::exchange(other.coroutineHandle_, nullptr)) {}
  Task& operator=(Task&& other) noexcept {
    if (this != &other) {
      if (coroutineHandle_) {
        coroutineHandle_.destroy();
      }
      coroutineHandle_ =
          std::exchange(other.coroutineHandle_, nullptr);
    }
    return *this;
  }
  Task(const Task&) = delete;
  Task& operator=(const Task&) = delete;

  auto resume() {
    if (coroutineHandle_ and not coroutineHandle_.done()) {
      coroutineHandle_.resume();
    }
  }

  auto isDone() const -> bool {
    return not coroutineHandle_ or coroutineHandle_.done();
  }

  auto getResult() -> void {
    if (not isDone()) {
      throw std::runtime_error("Coroutine not finished yet");
    }
    if (coroutineHandle_.promise().exception_) {
      std::rethrow_exception(
          coroutineHandle_.promise().exception_);
    }
  }

 private:
  handle_type coroutineHandle_{nullptr};
};  // end of Task<void>

// Listing 8.8: Final Task<T> implementation
