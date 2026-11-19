#include <algorithm>
#include <future>
#include <print>
#include <ranges>
#include <semaphore>
#include <thread>
#include <vector>

using std::chrono_literals::operator""ms;

const auto workerCount = 6u;
const auto slotCount = 2u;
auto slots = std::counting_semaphore<>{slotCount};

auto worker(int id) {
  std::println("Worker {} requesting a resource slot...", id);
  if (not slots.try_acquire_for(500ms)) {
    std::println("Worker {} was not let in", id);
    return;
  }
  std::println("Worker {} acquired a resource slot", id);
  std::this_thread::sleep_for(200ms * id);
  slots.release();
}

int main() {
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
// Listing 5.7: worker threads limited by a counting semaphore
