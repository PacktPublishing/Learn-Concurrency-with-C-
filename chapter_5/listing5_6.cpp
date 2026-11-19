#include <algorithm>
#include <atomic>
#include <future>
#include <print>
#include <ranges>
#include <vector>

std::atomic_bool ready{false};

auto unblock() {
  ready.store(true);
  ready.notify_all();
}

auto worker(int id) {
  std::println("Worker {} arrives at checkpoint...", id);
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

  auto t = std::async(std::launch::async, unblock);
  t.get();
  std::println("All workers unblocked");

  std::ranges::for_each(workers, [](auto& f) { f.wait(); });
  std::println("All workers finished");
  return 0;
}
// Listing 5.6: worker threads triggered using atomic wait and
// notify