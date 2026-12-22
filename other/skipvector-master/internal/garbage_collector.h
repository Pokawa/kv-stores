#ifndef SKIPVECTOR_INTERNAL_GARBAGE_COLLECTOR_H
#define SKIPVECTOR_INTERNAL_GARBAGE_COLLECTOR_H

#include <cstddef>
#include <mutex>
#include <set>
#include <tuple>

#include "internal/deletable.h"
#include "internal/readers.h"
#include "internal/version_generation.h"

namespace skipvector::internal {

class GarbageCollector {
 public:
  void AddToTrash(Deletable* garbage) {
    auto version_number = GenerateVersion();
    auto oldest_snapshot = Readers::GetOldestSnapshot();
    auto modulo = version_number % amount;

    mutex_[modulo].lock();

    auto& trash = trash_[modulo];
    trash.emplace(version_number, garbage);
    while (!trash.empty() && trash.begin()->first < oldest_snapshot) {
      delete trash.begin()->second;
      trash.erase(trash.begin());
    }

    mutex_[modulo].unlock();
  }

 private:
  static constexpr std::size_t amount = 2;
  std::set<std::pair<VersionNumber, Deletable*>> trash_[amount];
  std::mutex mutex_[amount];
};



} // namespace skipvector::internal
#endif  // SKIPVECTOR_INTERNAL_GARBAGE_COLLECTOR_H
