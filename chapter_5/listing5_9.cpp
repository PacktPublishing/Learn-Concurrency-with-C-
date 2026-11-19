#include <algorithm>
#include <atomic>
#include <future>
#include <print>
#include <ranges>
#include <vector>

std::atomic<int> remaining{3};
std::atomic_bool ready{false};

auto worker(int id) {
  std::println("Worker {} arrives at checkpoint...", id);
  if (remaining.fetch_sub(1) == 1) {
    ready.store(true);
    ready.notify_all();
    std::println("All workers unblocked");
  }
  ready.wait(false);
}

int main() {
  const auto workerCount = 3u;
  auto workers = std::vector<std::future<void>>{};
  workers.reserve(workerCount);

  for (auto i : std::views::iota(1u, workerCount + 1)) {
    workers.emplace_back(
        std::async(std::launch::async, worker, i));
  }
  std::println("All workers initiated");

  std::ranges::for_each(workers, [](auto& f) { f.wait(); });
  std::println("All workers finished");
  return 0;
}
// Listing 5.9: worker threads proceeding when all arrived at
// checkpoint using atomic counter and flag
