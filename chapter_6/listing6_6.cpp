#include <condition_variable>
#include <cstddef>
#include <expected>
#include <mutex>
#include <queue>
#include <string_view>
#include <utility>

enum class QueueOperationStatus {
  Success = 0,
  Cancelled,
  Full,
  Empty
};

constexpr auto toString(QueueOperationStatus status)
    -> std::string_view {
  switch (status) {
    case QueueOperationStatus::Success:
      return "Success";
    case QueueOperationStatus::Cancelled:
      return "Cancelled";
    case QueueOperationStatus::Full:
      return "Full";
    case QueueOperationStatus::Empty:
      return "Empty";
  }
  return "Unknown";
}

template <typename ItemType>
class ConcurrentQueue {
 public:
  using ExpectedPopResult =
      std::expected<ItemType, QueueOperationStatus>;

  explicit ConcurrentQueue(std::size_t maxSize)
      : maxSize_{maxSize} {}

  auto push(const ItemType& value) -> QueueOperationStatus {
    return pushImpl(value);
  }
  auto push(ItemType&& value) -> QueueOperationStatus {
    return pushImpl(std::move(value));
  }

  auto try_push(const ItemType& value) -> QueueOperationStatus {
    return tryPushImpl(value);
  }
  auto try_push(ItemType&& value) -> QueueOperationStatus {
    return tryPushImpl(std::move(value));
  }

  auto pop() -> ExpectedPopResult {
    auto lock = std::unique_lock{m_};
    queueNotEmptySignal_.wait(
        lock, [this] { return not q_.empty() or isCancelled_; });
    if (q_.empty()) {
      return std::unexpected(QueueOperationStatus::Cancelled);
    }
    return takeFront();
  }

  auto try_pop() -> ExpectedPopResult {
    auto lock = std::unique_lock{m_};
    if (q_.empty()) {
      return std::unexpected(
          isCancelled_ ? QueueOperationStatus::Cancelled
                       : QueueOperationStatus::Empty);
    }
    return takeFront();
  }

  auto cancel() -> void {
    {
      const auto lock = std::lock_guard{m_};
      isCancelled_ = true;
    }
    queueNotEmptySignal_.notify_all();
    queueNotFullSignal_.notify_all();
  }

 private:
  template <typename T>
  auto pushImpl(T&& value) -> QueueOperationStatus {
    {
      auto lock = std::unique_lock{m_};
      queueNotFullSignal_.wait(lock, [this] {
        return q_.size() < maxSize_ or isCancelled_;
      });
      if (isCancelled_) {
        return QueueOperationStatus::Cancelled;
      }
      q_.push(std::forward<T>(value));
    }
    queueNotEmptySignal_.notify_one();
    return QueueOperationStatus::Success;
  }

  template <typename T>
  auto tryPushImpl(T&& value) -> QueueOperationStatus {
    {
      const auto lock = std::lock_guard{m_};
      if (isCancelled_) {
        return QueueOperationStatus::Cancelled;
      }
      if (q_.size() >= maxSize_) {
        return QueueOperationStatus::Full;
      }
      q_.push(std::forward<T>(value));
    }
    queueNotEmptySignal_.notify_one();
    return QueueOperationStatus::Success;
  }

  auto takeFront() -> ExpectedPopResult {
    auto item = std::move(q_.front());
    q_.pop();
    queueNotFullSignal_.notify_one();
    return item;
  }

  std::queue<ItemType> q_;
  std::mutex m_;
  std::condition_variable queueNotEmptySignal_;
  std::condition_variable queueNotFullSignal_;
  const std::size_t maxSize_;
  bool isCancelled_ = false;
};
// Listing 6.6: Final bounded concurrent queue implementation