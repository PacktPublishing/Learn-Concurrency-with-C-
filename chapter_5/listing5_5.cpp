#include <condition_variable>
#include <future>
#include <mutex>
#include <print>
#include <queue>

std::queue<int> queue;
std::mutex m;
std::condition_variable cv;
bool data_ready = false;

auto producer() {
  {
    const auto lock = std::lock_guard(m);
    auto value = 21;
    std::println("Pushing value: {}", value);
    queue.push(value);
    data_ready = true;
  }
  std::println("Producer notifying...");
  cv.notify_one();
}

auto consumer() {
  auto lock = std::unique_lock(m);
  std::println("Consumer waiting...");
  cv.wait(lock, [] { return data_ready; });
  std::println("Consumer unblocked...");
  int value = queue.front();
  queue.pop();
  lock.unlock();
  std::println("Consumed value: {}", value);
}

int main() {
  auto f1 = std::async(std::launch::async, consumer);
  auto f2 = std::async(std::launch::async, producer);
  f1.get();
  f2.get();
  return 0;
}
// Listing 5.5: Producer-Consumer threads with notification
// mechanism