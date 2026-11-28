#include <functional>
#include <future>
#include <print>

auto longRunningNetworkTask(int pId, int stepId) {
  std::println(
      "Long-running network task called, procedure: #{}, step: "
      "#{}",
      pId, stepId);
  return pId != 1;
}

using SuccessCallback = std::function<void(int)>;
using ErrorCallback = std::function<void()>;

auto connect(int pId, SuccessCallback onSuccess,
             ErrorCallback onError) {
  const auto stepId = 1;
  if (not longRunningNetworkTask(pId, stepId)) {
    onError();
    return;
  };
  onSuccess(pId + 20);
}

auto authenticate(int pId, int input, SuccessCallback onSuccess,
                  ErrorCallback onError) {
  const auto stepId = 2;
  if (not longRunningNetworkTask(pId, stepId)) {
    onError();
    return;
  };
  onSuccess(input + 21);
}

auto processData(int pId, int input, SuccessCallback onSuccess,
                 ErrorCallback onError) {
  const auto stepId = 3;
  if (not longRunningNetworkTask(pId, stepId)) {
    onError();
    return;
  };
  onSuccess(input + 22);
}

auto processDataAfterAuthorization(int pId) {
  connect(
      pId,
      [=](int r1) {
        authenticate(
            pId, r1,
            [=](int r2) {
              processData(
                  pId, r2,
                  [=](int r3) {
                    std::println("Final result : {}", r3);
                  },
                  [=] {
                    std::println(
                        "Error in procedure #{} after "
                        "processing attempt",
                        pId);
                  });
            },
            [=] {
              std::println(
                  "Error in procedure #{} after auth attempt",
                  pId);
            });
      },
      [=] {
        std::println(
            "Error in procedure #{} after connection attempt",
            pId);
      });
}

int main() {
  auto finalAction = [](int res) { return true; };
  std::println("Starting asynchronous execution");
  auto nrOfTasks = 3;
  auto futures = std::vector<std::future<void>>{};
  futures.reserve(nrOfTasks);
  for (auto i = 0; i < nrOfTasks; ++i) {
    futures.emplace_back(std::async(std::launch::async, [=] {
      processDataAfterAuthorization(i);
    }));
  }
  std::println("Waiting for actions fo finish");
  for (auto& f : futures) {
    f.get();
  }
}
// Listing 8.2 Multi-stage procedure with callbacks and errors