#include <algorithm>
#include <future>
#include <latch>
#include <print>
#include <ranges>
#include <vector>

const auto workerCount = 3u;
auto latch = std::latch{workerCount};

auto worker(int id) {
  std::println("Worker {} arrives at checkpoint...", id);
  latch.arrive_and_wait();
}

int main() {
  auto workers = std::vector<std::future<void>>{};
  workers.reserve(workerCount);
  for (auto i : std::views::iota(1u, workerCount + 1)) {
    workers.emplace_back(
        std::async(std::launch::async, worker, i));
  }
  std::println("All workers initiated");

  latch.wait();
  std::println("All workers unblocked");

  std::ranges::for_each(workers, [](auto& f) { f.wait(); });
  std::println("All workers finished");
  return 0;
}
// Listing 5.10: worker threads unblocked using a latch
