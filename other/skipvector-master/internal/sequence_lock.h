#ifndef SKIPVECTOR_INTERNAL_SEQUENCE_LOCK_H
#define SKIPVECTOR_INTERNAL_SEQUENCE_LOCK_H

#include <atomic>
#include <cstdint>

namespace skipvector {

namespace internal {

class SequenceLock {
 public:
  SequenceLock(bool is_orphan = false) : value_(is_orphan ? kOrphanMask : 0) {}

  inline std::uint64_t SequenceNumber() const {
    return ToSequenceNumber(value_.load());
  }

  inline bool IsLocked() const {
    return value_.load(std::memory_order_acquire) & kLockedMask;
  }

  inline bool IsOrphan() const {
    return value_.load(std::memory_order_acquire) & kOrphanMask;
  }

  inline bool IsFrozen() const {
    return value_.load(std::memory_order_acquire) & kFrozenMask;
  }

  inline bool Verify(std::uint64_t sequence_number) const {
    return (value_.load(std::memory_order_acquire) & kSequenceAndLockedMask) ==
           (sequence_number << 1);
  }

  inline std::uint64_t Acquire() {
    std::uint64_t curr_value;
    do {
      curr_value = value_.load(std::memory_order_relaxed);
    } while (curr_value & kLockedMask ||
             !value_.compare_exchange_strong(curr_value, curr_value + 1,
                                             std::memory_order_release,
                                             std::memory_order_relaxed));
    return ToSequenceNumber(curr_value);
  }

  // assumes lock is locked, doesn't verify that
  inline void Release() { ++value_; }

  inline bool TryUpgrade(std::uint64_t sequence_number) {
    std::uint64_t curr_value = value_.load(std::memory_order_acquire);
    if (curr_value & kLockedMask ||
        ToSequenceNumber(curr_value) != sequence_number) {
      return false;
    }
    return value_.compare_exchange_strong(curr_value, curr_value + 1,
                                          std::memory_order_release,
                                          std::memory_order_relaxed);
  }

  inline bool TryFreeze() {
    std::uint64_t curr_value = value_.load(std::memory_order_relaxed);
    if (curr_value & kFrozenMask) {
      return false;
    }
    return value_.compare_exchange_strong(curr_value, curr_value | kFrozenMask,
                                          std::memory_order_release,
                                          std::memory_order_relaxed);
  }

  inline void Thaw() { value_ &= ~kFrozenMask; }

  inline void ReleaseAndThaw() {
    Release();
    Thaw();
  }

  inline void MakeOrphan() {
    std::uint64_t curr_value;
    do {
      curr_value = value_.load(std::memory_order_relaxed);
    } while (!value_.compare_exchange_strong(
        curr_value, curr_value | kOrphanMask, std::memory_order_release,
        std::memory_order_relaxed));
  }

 private:
  static inline std::uint64_t ToSequenceNumber(std::uint64_t value) {
    return (value & kSequenceNumberMask) >> 1;
  }

  static constexpr std::uint64_t kSequenceNumberMask = (1ull << 62) - 2;
  static constexpr std::uint64_t kLockedMask = 1ull;
  static constexpr std::uint64_t kOrphanMask = 1ull << 63;
  static constexpr std::uint64_t kFrozenMask = 1ull << 62;
  static constexpr std::uint64_t kSequenceAndLockedMask = (1ull << 62) - 1;

  std::atomic_uint64_t value_;
};

}  // namespace internal

}  // namespace skipvector

#endif  // SKIPVECTOR_INTERNAL_SEQUENCE_LOCK_H
