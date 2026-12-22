#ifndef SKIPVECTOR_INTERNAL_VERSIONS_STORE_SINGLE_VERSION_H
#define SKIPVECTOR_INTERNAL_VERSIONS_STORE_SINGLE_VERSION_H

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "internal/garbage_collector.h"
#include "internal/readers.h"
#include "internal/version_generation.h"
#include "status.h"

namespace skipvector::internal {

template <class Constants>
class SingleVersion : public Deletable {
 public:
  SingleVersion(const char* value) { Set(value); }

  virtual ~SingleVersion() {}

  Status Get(VersionNumber version, char* buffer) const {
    if (version < version_) {
      return Status().Ok(true).HasValue(false);
    }
    bool has_value = CopyPrevious(buffer);
    return Status().Ok(true).HasValue(has_value);
  }

  Status Insert(const char* value, char* buffer) {
    bool had_previous = CopyPrevious(buffer);
    Set(value);
    return Status().Ok(true).HasValue(had_previous);
  }

  Status Delete(char* buffer) {
    bool had_previous = CopyPrevious(buffer);
    is_tombstone_ = true;
    is_empty_ = false;
    return Status().Ok(true).HasValue(had_previous);
  }

  Status HardDelete(VersionNumber versionNumber, GarbageCollector&) {
    if (is_empty_ || version_ != versionNumber) {
      return Status().Ok(true).HasValue(false);
    }
    is_empty_ = true;
    if (is_tombstone_) {
      return Status().Ok(true).HasValue(false);
    }
    return Status().Ok(true).HasValue(true);
  }

  void CollectGarbage(GarbageCollector&) {
    if (!is_tombstone_) {
      return;
    }
    auto oldest_snapshot = Readers::GetOldestSnapshot();
    if (version_ < oldest_snapshot) {
      is_empty_ = true;
    }
  }

  bool IsEmpty() const { return is_empty_; }

 private:
  void Set(const char* value) {
    std::memcpy(value_, value, Constants::value_size);
    is_tombstone_ = false;
    is_empty_ = false;
    SetVersion();
  }

  bool CopyPrevious(char* buffer) const {
    if (!is_empty_ && !is_tombstone_) {
      if (buffer != nullptr) {
        std::memcpy(buffer, value_, Constants::value_size);
      }
      return true;
    }
    return false;
  }

  void SetVersion() { version_ = GenerateVersion(); }

  char value_[Constants::value_size];
  VersionNumber version_;
  bool is_empty_, is_tombstone_;
};

}  // namespace skipvector::internal

#endif  // SKIPVECTOR_INTERNAL_VERSIONS_STORE_SINGLE_VERSION_H