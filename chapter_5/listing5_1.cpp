#include <algorithm>
#include <atomic>
#include <future>
#include <print>
#include <ranges>
#include <vector>

std::atomic<int> globalResource{0};

auto modifyResource() { ++globalResource; }

int main() {
  auto futures = std::vector<std::future<void>>{};
  auto threadsCount = std::thread::hardware_concurrency();

  std::println("Launching {} threads", threadsCount);
  for (auto i : std::views::indices(threadsCount)) {
    futures.emplace_back(
        std::async(std::launch::async, modifyResource));
  }

  std::ranges::for_each(futures, [](auto& f) { f.wait(); });
  std::println("Threads finished, global resource value: {}",
               globalResource.load());
  return 0;
}
// Listing 5.1: Modifying resource with atomic operations