#include <cstddef>
#include <expected>
#include <future>
#include <print>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

#include "final_implementations/thread_pool.hpp"

template <typename Servant>
class ActiveObject {
 public:
  template <typename... Args>
  explicit ActiveObject(Args&&... args)
      : servant_{std::forward<Args>(args)...} {}

  template <typename F>
  auto call(F&& f) {
    return executor_.submit(
        [this, f = std::forward<F>(f)]() mutable {
          return f(servant_);
        });
  }

 private:
  Servant servant_;
  ThreadPool executor_{1, 20};
};

class OrdersRegistry {
 public:
  using OrderType = std::string;
  using OrderId = std::size_t;

  auto add(OrderType order) -> OrderId {
    std::println("Adding order: {}", order);
    orders_.emplace_back(std::move(order));
    return OrderId{orders_.size()};
  }

 private:
  std::vector<OrderType> orders_;
};

class ActiveOrdersRegistry {
 public:
  auto add(OrdersRegistry::OrderType order) {
    return activeOrdersRegistry_.call(
        [order = std::move(order)](OrdersRegistry& r) mutable {
          return r.add(std::move(order));
        });
  }

 private:
  ActiveObject<OrdersRegistry> activeOrdersRegistry_;
};

int main() {
  auto registry = ActiveOrdersRegistry{};

  const auto ordersCount = 10;
  auto ids = std::vector<std::future<OrdersRegistry::OrderId>>{};
  ids.reserve(ordersCount);

  for (auto i : std::views::indices(ordersCount)) {
    if (auto orderId =
            registry.add("order_" + std::to_string(i))) {
      ids.push_back(std::move(orderId.value()));
    }
  }

  for (auto& id : ids) {
    std::println("Added order id: {}", id.get());
  }
}
// Listing 7.10: Active Object pattern
