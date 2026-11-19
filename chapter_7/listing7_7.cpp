#include <condition_variable>
#include <expected>
#include <functional>
#include <mutex>
#include <print>
#include <shared_mutex>
#include <thread>
#include <utility>

template <typename Predicate, typename Resource>
concept MonitorPredicate =
    std::invocable<Predicate, const Resource&> and
    std::same_as<
        std::invoke_result_t<Predicate, const Resource&>, bool>;

enum class WaitStatus { Cancelled };

template <typename Resource>
class Monitor {
  class AccessGuard {
   public:
    explicit AccessGuard(Monitor& monitor)
        : monitor_{monitor}, resourceLock_{monitor_.mutex_} {}

    AccessGuard(Monitor& monitor,
                std::unique_lock<std::shared_mutex> uniqueLock)
        : monitor_{monitor},
          resourceLock_{std::move(uniqueLock)} {}

    AccessGuard(AccessGuard&&) = default;

    auto operator->() -> Resource* {
      return &(monitor_.resource_);
    }
    auto operator*() -> Resource& { return monitor_.resource_; }

    ~AccessGuard() {
      if (resourceLock_.owns_lock()) {
        resourceLock_.unlock();
        monitor_.cv_.notify_all();
      }
    }

   private:
    Monitor& monitor_;
    std::unique_lock<std::shared_mutex> resourceLock_;
  };

  class ConstAccessGuard {
   public:
    explicit ConstAccessGuard(const Monitor& monitor)
        : monitor_{monitor}, resourceLock_{monitor_.mutex_} {}

    ConstAccessGuard(
        const Monitor& monitor,
        std::shared_lock<std::shared_mutex> sharedLock)
        : monitor_{monitor},
          resourceLock_{std::move(sharedLock)} {}

    ConstAccessGuard(ConstAccessGuard&&) = default;

    auto operator->() const -> const Resource* {
      return &(monitor_.resource_);
    }
    auto operator*() const -> const Resource& {
      return monitor_.resource_;
    }

   private:
    const Monitor& monitor_;
    std::shared_lock<std::shared_mutex> resourceLock_;
  };

 public:
  explicit Monitor(Resource resource)
      : resource_(std::move(resource)) {}

  auto getAccess() -> AccessGuard { return AccessGuard{*this}; }
  auto getAccess() const -> ConstAccessGuard {
    return ConstAccessGuard{*this};
  }

  auto operator->() -> AccessGuard { return AccessGuard{*this}; }
  auto operator->() const -> ConstAccessGuard {
    return ConstAccessGuard{*this};
  }

  template <MonitorPredicate<Resource> Predicate>
  auto wait_unique(Predicate&& predicate)
      -> std::expected<AccessGuard, WaitStatus> {
    auto uniqueLock = std::unique_lock{mutex_};
    const auto ready =
        cv_.wait(uniqueLock, stopSource_.get_token(), [&] {
          return std::invoke(predicate,
                             std::as_const(resource_));
        });
    if (not ready) {
      return std::unexpected(WaitStatus::Cancelled);
    }
    return AccessGuard{*this, std::move(uniqueLock)};
  }

  template <MonitorPredicate<Resource> Predicate>
  auto wait_shared(Predicate&& predicate) const
      -> std::expected<ConstAccessGuard, WaitStatus> {
    auto sharedLock = std::shared_lock{mutex_};
    const auto ready = cv_.wait(
        sharedLock, stopSource_.get_token(),
        [&] { return std::invoke(predicate, resource_); });
    if (not ready) {
      return std::unexpected(WaitStatus::Cancelled);
    }
    return ConstAccessGuard{*this, std::move(sharedLock)};
  }

  template <std::invocable<Resource&> F>
  auto with(F&& f) {
    auto access = getAccess();
    return std::invoke(std::forward<F>(f), *access);
  }

  template <std::invocable<const Resource&> F>
  auto with(F&& f) const {
    auto access = getAccess();
    return std::invoke(std::forward<F>(f), *access);
  }

  auto copy() const -> Resource { return *getAccess(); }

  auto notify_all() const { cv_.notify_all(); }

  auto cancel_wait() { stopSource_.request_stop(); }

 private:
  mutable std::shared_mutex mutex_;
  mutable std::condition_variable_any cv_;
  std::stop_source stopSource_;
  Resource resource_;
};

class MyResource {
 public:
  explicit MyResource(int value) : value_{value} {}
  auto getValue() const -> int { return value_; }
  auto setValue(int value) -> void { value_ = value; }

 private:
  int value_;
};

int main() {
  auto monitor = Monitor{MyResource{14}};

  auto reader =
      std::jthread{[&constMonitor = std::as_const(monitor)] {
        auto access =
            constMonitor.wait_shared([](const MyResource& r) {
              return r.getValue() > 21;
            });
        if (access) {
          std::println("Reader woke up, resource value: {}",
                       (*access)->getValue());
        }
      }};

  auto writer = std::jthread{[&monitor] {
    auto access = monitor.wait_unique(
        [](const MyResource& r) { return r.getValue() > 42; });
    if (not access) {
      std::println("Waiter cancelled");
    }
  }};

  monitor.with([](MyResource& r) {
    if (r.getValue() > 10) {
      r.setValue(22);
    }
  });

  std::println("Value from resource copy: {}",
               monitor.copy().getValue());
  monitor.cancel_wait();
}
// Listing 7.7 Problems with Monitor interface addressed
