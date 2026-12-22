#ifndef SKIPVECTOR_SKIPVECTOR_H
#define SKIPVECTOR_SKIPVECTOR_H

#include "iterator.h"
#include "status.h"
#include "types.h"

namespace skipvector {

class SkipVector {
 public:
  virtual ~SkipVector() {}

  /**
   * Get value with key `key`,
   * store it in buffer if it is not nullptr
   */
  virtual Status Get(const char* key, char* buffer = nullptr) = 0;

  virtual Status GetWithoutGuard(const char* key, char* buffer = nullptr) = 0;

  /**
   * Upsert entry of (`key`, `value`),
   * store previous value in buffer if it is not nullptr
   */
  virtual Status Put(
      const char* key, const char* value, char* buffer = nullptr) = 0;

  virtual Status PutWithoutGuard(
      const char* key, const char* value, char* buffer = nullptr) = 0;

  /**
   * Delete value with key `key`,
   * store previous value in buffer if it is not nullptr
   */
  virtual Status Delete(const char* key, char* buffer = nullptr) = 0;

  virtual Status DeleteWithoutGuard(
      const char* key, char* buffer = nullptr) = 0;

  /**
   * HardDelete function is used by workerthread
   * when some versions are moved from log to main index
   */
  virtual Status HardDelete(const char* key, VersionNumber version) = 0;

  virtual Status HardDeleteWithoutGuard(
      const char* key, VersionNumber version) = 0;

  virtual Iterator* NewIterator() const = 0;

  virtual Iterator* NewIterator(VersionNumber version) const = 0;

  virtual void RegisterThread() = 0;

  virtual void UnregisterThread() = 0;

  virtual void FreezeThread() = 0;

  virtual void ThawThread() = 0;

  virtual VersionNumber TakeSnapshot() = 0;

  virtual void ReleaseSnapshot(VersionNumber snapshot) = 0;

  virtual void RefreshThread() = 0;
};

}  // namespace skipvector

#endif  // SKIPVECTOR_SKIPVECTOR_H