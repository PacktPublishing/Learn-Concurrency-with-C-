#include <algorithm>
#include <future>
#include <print>
#include <ranges>
#include <semaphore>
#include <vector>

auto gate = std::binary_semaphore{0};

template <std::ptrdiff_t LeastMaxValue>
struct GateGuard {
  std::counting_semaphore<LeastMaxValue>& gate;
  explicit GateGuard(std::counting_semaphore<LeastMaxValue>& gate)
      : gate{gate} {
    gate.acquire();
  }
  ~GateGuard() { gate.release(); }
  GateGuard(const GateGuard&) = delete;
  GateGuard& operator=(const GateGuard&) = delete;
};

auto unblock() { gate.release(); }

auto worker(int id) {
  std::println("Worker {} arrives at checkpoint...", id);
  const auto permit = GateGuard{gate};
  std::println("Worker {} passing the gate", id);
}

int main() {
  const auto workerCount = 6u;
  auto workers = std::vector<std::future<void>>{};
  workers.reserve(workerCount);

  for (auto i : std::views::iota(1u, workerCount + 1)) {
    workers.emplace_back(
        std::async(std::launch::async, worker, i));
  }
  std::println("All workers initiated");

  auto t = std::async(std::launch::async, unblock);
  t.get();
  std::println("Gate opened");

  std::ranges::for_each(workers, [](auto& f) { f.wait(); });
  std::println("All workers finished");
  return 0;
}
// Listing 5.8: worker threads gated by a binary semaphore
// with an RAII guard
