#ifndef SKIPVECTOR_BENCHMARKS_DEPENDENCIES_UTIL_TIMER_H
#define SKIPVECTOR_BENCHMARKS_DEPENDENCIES_UTIL_TIMER_H

#include <atomic>
#include <chrono>
#include <cstdint>

namespace skipvector {

class Timer {
  static inline std::int64_t base_time_ = 0;

 public:
  static void SetBaseTime(std::int64_t baseTime) { base_time_ = baseTime; }

  static std::int64_t GetTime() {
    std::atomic_thread_fence(std::memory_order_relaxed);
    auto elapsed_time = std::chrono::duration_cast<std::chrono::nanoseconds>(
                            std::chrono::steady_clock::now().time_since_epoch())
                            .count();
    std::atomic_thread_fence(std::memory_order_relaxed);
    return base_time_ + elapsed_time;
  }
};

}  // namespace skipvector

#endif  // SKIPVECTOR_BENCHMARKS_DEPENDENCIES_UTIL_TIMER_H
