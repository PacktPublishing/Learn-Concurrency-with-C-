#include <algorithm>
#include <barrier>
#include <future>
#include <print>
#include <ranges>
#include <vector>

const auto workerCount = 3u;
const auto phaseCount = 2;
auto completedPhases = 0;

const auto onCompletion = [] { ++completedPhases; };
auto barrier = std::barrier{workerCount + 1, onCompletion};

auto worker(int id) {
  for (auto phase : std::views::iota(1, phaseCount + 1)) {
    std::println("Worker {} arrives at phase {}", id, phase);
    barrier.arrive_and_wait();
  }
}

int main() {
  auto workers = std::vector<std::future<void>>{};
  workers.reserve(workerCount);

  for (auto i : std::views::iota(1u, workerCount + 1)) {
    workers.emplace_back(
        std::async(std::launch::async, worker, i));
  }
  std::println("All workers initiated");

  for (auto phase : std::views::iota(1, phaseCount + 1)) {
    std::println("Awaiting phase {}", phase);
    auto token = barrier.arrive();
    barrier.wait(std::move(token));
    std::println("Phase {} finished", phase);
  }

  std::ranges::for_each(workers, [](auto& f) { f.wait(); });
  std::println("All workers finished");
  return 0;
}
// Listing 5.12: coordinator waits on each barrier phase using
// arrival tokens
