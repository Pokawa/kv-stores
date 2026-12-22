#ifndef SKIPVECTOR_INTERNAL_NODE_DATA_NODE_IMPL_H
#define SKIPVECTOR_INTERNAL_NODE_DATA_NODE_IMPL_H

#include <cstddef>

#include "internal/garbage_collector.h"
#include "internal/node/data_node.h"
#include "internal/sequence_lock.h"
#include "internal/unsorted_vector_map.h"

namespace skipvector::internal {

template <class Options>
class DataNodeImpl : public DataNode {
  using VersionsStore = typename Options::VersionsStore;

 public:
  DataNodeImpl(const char* key, const char* value, DataNode* next = nullptr,
      bool isOrphan = false)
      : DataNode(next, isOrphan), map_(key, new VersionsStore(value)) {}

  ~DataNodeImpl() override { map_.DeallocateValues(); }

  std::size_t Size() const override { return map_.Size(); }

  virtual int CompareMinimumKeyTo(const char* key) const override {
    return std::memcmp(map_.MinimumKey(), key, Options::Constants::key_size);
  }

  virtual Status Get(
      const char* key, VersionNumber version, char* buffer) const override {
    const auto* versions = map_.GetEqual(key);
    if (versions == nullptr) {
      return Status().Ok(true).HasValue(false);
    }
    return versions->Get(version, buffer);
  }

  virtual Status InsertAnotherVersion(const char* key, const char* value,
      char* buffer, GarbageCollector& gc, RandomGenerator& rg) override {
    auto* versions = map_.GetEqual(key);
    if (versions == nullptr) {
      return Status().Ok(false).HasValue(false);
    }
    auto status = versions->Insert(value, buffer);
    CollectGarbage(versions, gc, rg);
    return status;
  }

  virtual DataNode* InsertToNewNode(
      const char* key, const char* value) override {
    auto* node =
        new DataNodeImpl<Options>(key, value, dynamic_cast<DataNode*>(next_));
    this->map_.MoveElements(key, node->map_);
    next_ = node;
    return node;
  }

  virtual DataNode* InsertToThisNode(
      const char* key, const char* value) override {
    if (map_.Size() == Options::Constants::data_max_vector_size) {
      return InsertToNewNode(key, value);
    }
    map_.Insert(key, new VersionsStore(value));
    return this;
  }

  virtual Status Delete(const char* key, char* buffer, GarbageCollector& gc,
      RandomGenerator& rg) {
    auto* versions = map_.GetEqual(key);
    if (versions == nullptr) {
      return Status().Ok(true).HasValue(false);
    }
    auto status = versions->Delete(buffer);
    CollectGarbage(versions, gc, rg);
    return status;
  }

  Status HardDelete(
      const char* key, VersionNumber version, GarbageCollector& gc) {
    auto* versions = map_.GetEqual(key);
    if (versions == nullptr) {
      return Status().Ok(true).HasValue(false);
    }
    auto status = versions->HardDelete(version, gc);
    RemoveEmptyEntries(gc);
    return status;
  }

  const UnsortedVectorMap<Options, Options::Constants::data_max_vector_size>&
  Map() const {
    return map_;
  }

  void MergeWithNext(GarbageCollector& gc) override {
    auto next_node = dynamic_cast<DataNodeImpl<Options>*>(next_);
    RemoveEmptyEntries(gc);
    next_node->RemoveEmptyEntries(gc);

    next_node->map_.MoveAllElementsTo(map_);
    next_ = next_node->next_;
    gc.AddToTrash(next_node);
  }

  bool CanMergeWithNext() override {
    auto next = next_;
    if (next == nullptr || !next->IsOrphan()) {
      return false;
    }

    auto next_size =
        dynamic_cast<DataNodeImpl<Options>*>(next)->NonEmptyCount();
    return next_size == 0 || next_size + this->NonEmptyCount() <
                                 Options::Constants::data_merge_threshold;
  }

  bool FirstEntryShouldBeRemoved() const {
    return !IsOrphan() && map_.Size() > 0 && (*map_.begin()).value->IsEmpty();
  }

  void Remove(const char* key, GarbageCollector& gc) override {
    auto* versions_list = map_.Remove(key);
    gc.AddToTrash(versions_list);
  }

 private:
  void CollectGarbage(
      VersionsStore* versions, GarbageCollector& gc, RandomGenerator& rg) {
    if (ShouldCollectGarbageFromAllEntries(rg)) {
      for (auto entry : map_) {
        entry.value->CollectGarbage(gc);
      }
    } else {
      versions->CollectGarbage(gc);
    }
  }

  bool ShouldCollectGarbageFromAllEntries(RandomGenerator& rg) {
    auto generated = rg.GenerateFloat();
    return generated <=
           Options::Constants::whole_node_garbage_collection_probability;
  }

  void RemoveEmptyEntries(GarbageCollector& gc) {
    for (auto entry : map_) {
      if (!IsOrphan() && entry.index == 0) {  // skip first (minimum) key
        continue;
      }

      if (entry.value->IsEmpty()) {
        auto versions_list = map_.Remove(entry);
        gc.AddToTrash(versions_list);
      }
    }
  }

  [[nodiscard]] std::size_t NonEmptyCount() const {
    std::size_t size = 0;
    for (auto entry : map_) {
      if (!entry.value->IsEmpty()) {
        ++size;
      }
    }
    return size;
  }

  UnsortedVectorMap<Options, Options::Constants::data_max_vector_size> map_;
};

}  // namespace skipvector::internal

#endif  // SKIPVECTOR_INTERNAL_NODE_DATA_NODE_IMPL_H
