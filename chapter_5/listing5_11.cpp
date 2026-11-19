#include <algorithm>
#include <atomic>
#include <barrier>
#include <future>
#include <print>
#include <ranges>
#include <vector>

const auto workerCount = 3u;
auto phaseCompleted = std::atomic_flag{};
auto barrier = std::barrier{workerCount, [] noexcept {
                              phaseCompleted.test_and_set();
                              phaseCompleted.notify_all();
                            }};

auto worker(int id) {
  std::println("Worker {} arrives at first checkpoint", id);
  barrier.arrive_and_wait();
  std::println("Worker {} arrives at second checkpoint", id);
  barrier.arrive_and_wait();
}

int main() {
  auto workers = std::vector<std::future<void>>{};
  workers.reserve(workerCount);

  for (auto i : std::views::iota(1u, workerCount + 1)) {
    workers.emplace_back(
        std::async(std::launch::async, worker, i));
  }
  std::println("All workers initiated");

  phaseCompleted.wait(false);
  std::println("All workers unblocked");  // phase 1 only...

  std::ranges::for_each(workers, [](auto& f) { f.wait(); });
  std::println("All workers finished");
  return 0;
}
// Listing 5.11: worker threads unblocked using a barrier
