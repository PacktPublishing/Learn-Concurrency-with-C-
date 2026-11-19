#include <condition_variable>
#include <functional>
#include <mutex>
#include <print>
#include <shared_mutex>
#include <utility>

template <typename Predicate, typename Resource>
concept MonitorPredicate =
    std::invocable<Predicate, const Resource&> and
    std::same_as<
        std::invoke_result_t<Predicate, const Resource&>, bool>;

template <typename Resource>
class Monitor {
  class AccessGuard {
   public:
    AccessGuard(Monitor& monitor)
        : monitor_{monitor}, resourceLock_{monitor_.mutex_} {
      std::println("AccessGuard created");
    }
    auto operator->() -> Resource* {
      return &(monitor_.resource_);
    }
    auto operator*() -> Resource& { return monitor_.resource_; }

    ~AccessGuard() { std::println("AccessGuard destroyed"); }

   private:
    Monitor& monitor_;
    std::unique_lock<std::shared_mutex> resourceLock_;
  };

  class ConstAccessGuard {
   public:
    ConstAccessGuard(const Monitor& monitor)
        : monitor_{monitor}, resourceLock_{monitor_.mutex_} {
      std::println("ConstAccessGuard created");
    }
    auto operator->() const -> const Resource* {
      return &(monitor_.resource_);
    }
    auto operator*() const -> const Resource& {
      return monitor_.resource_;
    }

    ~ConstAccessGuard() {
      std::println("ConstAccessGuard destroyed");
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
  auto wait_unique(Predicate&& predicate) const {
    auto lock = std::shared_lock{mutex_};
    cv_.wait(lock, stopSource_.get_token(),
             [pred = std::forward<Predicate>(predicate), this] {
               return std::invoke(pred, resource_);
             });
  }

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
  // 1. Two separate locks needed for combined actions
  {
    auto monitor = Monitor{MyResource{14}};
    if (monitor->getValue() > 10) {
      monitor->setValue(0);
    }
  }

  // 2. Self-deadlock possible
  {
    auto monitor = Monitor{MyResource{14}};
    monitor->setValue(monitor->getValue() + 1);
  }

  // 3. Reference escaping for temporary access instances
  {
    auto monitor = Monitor{MyResource{14}};
    auto& resourceAccess = *monitor.getAccess();
    resourceAccess = MyResource{21};
  }
}
// Listing 7.6 Problems with Monitor interface so far