#include <algorithm>
#include <atomic>
#include <future>
#include <print>
#include <ranges>
#include <vector>

int globalResource{0};

auto modifyResource() {
  auto safeAccess = std::atomic_ref{globalResource};
  ++safeAccess;
}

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
               std::atomic_ref{globalResource}.load());
  return 0;
}
// Listing 5.4: Modifying resource with atomic_ref wrapper