#ifndef SKIPVECTOR_INTERNAL_READERS_H
#define SKIPVECTOR_INTERNAL_READERS_H

#include <algorithm>
#include <atomic>
#include <mutex>
#include <shared_mutex>
#include <vector>

#include "internal/version_generation.h"

namespace skipvector::internal {

class Readers {
 private:
  // Static variables are shared between different DB instances.
  static std::shared_mutex mutex_;
  static std::vector<std::atomic<VersionNumber>*> readers_;
  static thread_local std::vector<VersionNumber> local_versions_;
  static thread_local std::atomic<VersionNumber> min_version_;
  static thread_local VersionNumber default_version_;

  struct ThreadRegistrationControl {
    ThreadRegistrationControl() {
      std::unique_lock lock(mutex_);
      readers_.push_back(&min_version_);
    }

    ~ThreadRegistrationControl() { UnregisterThread(); }
  };

  static void SetGlobalVersion(std::memory_order order) {
    auto version = local_versions_.empty()
                       ? default_version_
                       : std::min(default_version_, local_versions_.front());
    min_version_.store(version, order);
  }

  static inline void UpdateDefault() { default_version_ = GenerateVersion(); }

 public:
  static VersionNumber TakeSnapshot() {
    auto snapshot_number = GenerateVersion();
    if (min_version_.load(std::memory_order_relaxed) == kMaxVersionNumber) {
      min_version_.store(snapshot_number, std::memory_order_seq_cst);
      snapshot_number = GenerateVersion();
    }
    local_versions_.push_back(snapshot_number);
    UpdateDefault();
    SetGlobalVersion(std::memory_order_release);
    AddToGlobalListIfNotPresent();
    return snapshot_number;
  }

  static void ReleaseSnapshot(VersionNumber version_number) {
    local_versions_.erase(std::find(std::begin(local_versions_),
        std::end(local_versions_), version_number));

    SetGlobalVersion(std::memory_order_release);
  }

  static void RegisterThread() {
    UpdateDefault();
    SetGlobalVersion(std::memory_order_release);

    AddToGlobalListIfNotPresent();

    UpdateDefault();
    SetGlobalVersion(std::memory_order_release);
  }

  static void UnregisterThread() {
    std::unique_lock lock(mutex_);
    default_version_ = 0;
    readers_.erase(
        std::find(std::begin(readers_), std::end(readers_), &min_version_));
  }

  static bool IsThreadRegistered() { return default_version_ != 0; }

  static bool IsThreadFrozen() { return default_version_ == kMaxVersionNumber; }

  static void FreezeThread() {
    default_version_ = kMaxVersionNumber;
    SetGlobalVersion(std::memory_order_release);
  }

  static void ThawThread() {
    UpdateDefault();
    SetGlobalVersion(std::memory_order_seq_cst);
    UpdateDefault();
    SetGlobalVersion(std::memory_order_release);
  }

  static void RefreshThread() {
    UpdateDefault();
    SetGlobalVersion(std::memory_order_release);
  }

  static VersionNumber GetOldestSnapshot() {
    VersionNumber oldest_snapshot = kMaxVersionNumber;
    std::shared_lock lock(mutex_);
    for (auto reader : readers_) {
      auto seq = reader->load(std::memory_order_seq_cst);
      oldest_snapshot = std::min(oldest_snapshot, seq);
    }
    return oldest_snapshot;
  }

 private:
  static void AddToGlobalListIfNotPresent() {
    static thread_local ThreadRegistrationControl control;
  }
};

}  // namespace skipvector::internal

#endif  // SKIPVECTOR_INTERNAL_READERS_H
