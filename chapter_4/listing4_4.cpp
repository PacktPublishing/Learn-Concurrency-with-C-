#include <algorithm>
#include <chrono>
#include <future>
#include <mutex>
#include <print>
#include <ranges>
#include <vector>

class SharedPrinter {
 public:
  auto printDocument(std::chrono::milliseconds waitFor,
                     unsigned attempts) -> bool {
    auto guard = std::unique_lock(m_, std::defer_lock);
    for (auto i : std::views::indices(attempts)) {
      auto lockSuccessful = guard.try_lock_for(waitFor);
      if (lockSuccessful) {
        std::println("Printing!");
        std::this_thread::sleep_for(printing_time);
        return true;
      }
    }
    return false;
  }

 private:
  mutable std::timed_mutex m_;
  std::chrono::milliseconds printing_time{400};
};

int main() {
  auto futures = std::vector<std::future<void>>{};
  auto threadCount = std::thread::hardware_concurrency();
  futures.reserve(threadCount);

  auto printer = SharedPrinter{};
  const auto timeout = std::chrono::milliseconds(200);

  for (auto i : std::views::indices(threadCount)) {
    futures.emplace_back(std::async(
        std::launch::async,
        [&printer, timeout, attempts = i + 1] {
          if (auto r = printer.printDocument(timeout, attempts);
              not r)
            std::println("Failed to print (resource busy)");
        }));
  }
  std::ranges::for_each(futures, [](auto& f) { f.wait(); });
  return 0;
}
// Listing 4.4: Locking with timeout