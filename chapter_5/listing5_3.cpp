#include <algorithm>
#include <future>
#include <memory>
#include <print>
#include <ranges>
#include <vector>

class SharedResource {
 public:
  SharedResource() : value{0} {}
  SharedResource(int value) : value{value} {}

  auto increment() { ++value; }

  auto get() const { return value; }

 private:
  int value{0};
};

std::atomic<std::shared_ptr<SharedResource>> sharedResource =
    std::make_shared<SharedResource>(0);

auto modifyResource_bad() { sharedResource.load()->increment(); }

int main() {
  auto futures = std::vector<std::future<void>>{};
  auto threadsCount = std::thread::hardware_concurrency();

  std::println("Launching {} threads", threadsCount);
  for (auto i : std::views::iota(1u, threadsCount + 1)) {
    futures.emplace_back(
        std::async(std::launch::async, modifyResource_bad));
  }

  std::ranges::for_each(futures, [](auto& f) { f.wait(); });
  std::println("Threads finished, global resource value: {}",
               sharedResource.load()->get());
  return 0;
}
// Listing 5.3: Modifying shared pointer resource unsafely