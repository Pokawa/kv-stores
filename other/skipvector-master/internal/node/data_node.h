#ifndef SKIPVECTOR_INTERNAL_NODE_DATA_NODE_H
#define SKIPVECTOR_INTERNAL_NODE_DATA_NODE_H

#include <internal/garbage_collector.h>
#include <internal/version_generation.h>

#include <cstdint>

#include "internal/node/node.h"
#include "internal/random_generator.h"
#include "status.h"

namespace skipvector::internal {

class DataNode : public Node {
 public:
  DataNode(DataNode* next = nullptr, bool isOrphan = false)
      : Node(isOrphan, next) {}

  std::size_t Size() const override = 0;
  virtual int CompareMinimumKeyTo(const char* key) const override = 0;
  virtual Status Get(
      const char* key, VersionNumber version, char* buffer) const = 0;
  virtual Status InsertAnotherVersion(const char* key, const char* value,
      char* buffer, GarbageCollector& gc, RandomGenerator& rg) = 0;
  virtual DataNode* InsertToNewNode(const char* key, const char* value) = 0;
  virtual DataNode* InsertToThisNode(const char* key, const char* value) = 0;
  virtual Status Delete(
      const char* key, char* buffer, GarbageCollector&, RandomGenerator&) = 0;
  virtual Status HardDelete(const char* key, VersionNumber version,
      GarbageCollector& gc) = 0;
  void MergeWithNext(GarbageCollector&) override = 0;
  bool CanMergeWithNext() override = 0;
  virtual void Remove(const char*, GarbageCollector&) override = 0;
};

}  // namespace skipvector::internal

#endif  // SKIPVECTOR_INTERNAL_NODE_DATA_NODE_H
