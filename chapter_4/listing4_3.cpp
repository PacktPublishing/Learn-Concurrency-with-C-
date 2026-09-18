#include <algorithm>
#include <future>
#include <mutex>
#include <print>
#include <ranges>
#include <vector>

class ShoppingList {
 public:
  auto addItem(std::string item) {
    const auto guard = std::lock_guard(m_);
    shoppingList_.emplace_back(std::move(item));
  }
  auto getSummary() const {
    const auto guard = std::lock_guard(m_);
    if (shoppingList_.empty()) {
      return std::string{"Shopping List:\n(no items)\n"};
    }
    auto result = std::string{"Shopping List:\n"};
    std::ranges::for_each(shoppingList_, [&](const auto& item) {
      result += std::format("  • {}\n", item);
    });
    return result;
  }

 private:
  mutable std::mutex m_;
  std::vector<std::string> shoppingList_;
};

int main() {
  auto futures = std::vector<std::future<void>>{};
  auto threadCount = std::thread::hardware_concurrency();
  futures.reserve(threadCount);

  auto sharedList = ShoppingList{};

  std::println("Initial list:\n{}", sharedList.getSummary());
  for (auto i : std::views::indices(threadCount)) {
    futures.emplace_back(std::async([&sharedList, i] {
      if (i % 2) {
        sharedList.addItem("Apple");
      } else {
        sharedList.addItem("Banana");
      }
    }));
  }
  std::ranges::for_each(futures, [](auto& f) { f.wait(); });
  std::println("Final list:\n{}", sharedList.getSummary());
  return 0;
}
// Listing 4.3: Thread-safe shopping list