#ifndef SKIPVECTOR_INTERNAL_NODE_FIRST_DATA_NODE_H
#define SKIPVECTOR_INTERNAL_NODE_FIRST_DATA_NODE_H

#include <cstddef>

#include "internal/node/data_node.h"
#include "internal/node/data_node_impl.h"

namespace skipvector::internal {

template <class Options>
class FirstDataNode : public DataNode {
 public:
  FirstDataNode() : DataNode() {}
  ~FirstDataNode() override {
    auto* node = next_;
    while (node != nullptr) {
      auto* next = node->Next();
      delete node;
      node = next;
    }
  }

  std::size_t Size() const override { return 0; }
  virtual int CompareMinimumKeyTo(const char*) const override { return -1; }

  virtual Status Get(const char*, VersionNumber, char*) const override {
    return Status().Ok(true).HasValue(false);
  }

  virtual Status InsertAnotherVersion(const char*, const char*, char*,
      GarbageCollector&, RandomGenerator&) override {
    return Status().Ok(false).HasValue(false);
  }

  virtual DataNode* InsertToNewNode(
      const char* key, const char* value) override {
    DataNode* node =
        new DataNodeImpl<Options>(key, value, dynamic_cast<DataNode*>(next_));
    next_ = node;
    return node;
  }

  virtual DataNode* InsertToThisNode(
      const char* key, const char* value) override {
    return InsertToNewNode(key, value);
  }

  virtual Status Delete(
      const char*, char*, GarbageCollector&, RandomGenerator&) override {
    return Status().Ok(true).HasValue(false);
  }
  virtual Status HardDelete(
      const char*, VersionNumber, GarbageCollector&) override {
    return Status().Ok(true).HasValue(false);
  }

  void MergeWithNext(GarbageCollector&) override {}
  bool CanMergeWithNext() override { return false; }

  void Remove(const char*, GarbageCollector&) override {}
};

}  // namespace skipvector::internal

#endif  // SKIPVECTOR_INTERNAL_NODE_FIRST_DATA_NODE_H
