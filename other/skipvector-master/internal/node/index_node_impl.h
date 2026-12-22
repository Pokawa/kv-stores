#ifndef SKIPVECTOR_INTERNAL_NODE_INDEX_NODE_IMPL_H
#define SKIPVECTOR_INTERNAL_NODE_INDEX_NODE_IMPL_H

#include <cstddef>

#include "internal/node/index_node.h"
#include "internal/sorted_vector_map.h"

namespace skipvector::internal {

template <class Options>
class IndexNodeImpl : public IndexNode {
 public:
  IndexNodeImpl(const char* key, Node* value, IndexNode* next = nullptr,
      bool isOrphan = false)
      : IndexNode(next, isOrphan), map_(key, value) {}

  std::size_t Size() const override { return map_.Size(); }

  virtual int CompareMinimumKeyTo(const char* key) const override {
    return std::memcmp(map_.MinimumKey(), key, Options::Constants::key_size);
  }

  virtual Node* Down(const char* key) const override {
    return map_.SortedGetLessThanOrEqual(key);
  }

  virtual IndexNode* InsertToNewNode(const char* key, Node* value) override {
    auto* node =
        new IndexNodeImpl<Options>(key, value, dynamic_cast<IndexNode*>(next_));
    this->map_.MoveElements(key, node->map_);
    next_ = node;
    return node;
  }

  virtual IndexNode* InsertToThisNode(const char* key, Node* value) override {
    if (map_.Size() == Options::Constants::index_max_vector_size) {
      return InsertToNewNode(key, value);
    }
    map_.InsertToSorted(key, value);
    return this;
  }

  void MergeWithNext(GarbageCollector& gc) override {
    auto next_node = dynamic_cast<IndexNodeImpl<Options>*>(next_);
    next_node->map_.MoveAllElementsTo(map_);
    next_ = next_node->next_;
    gc.AddToTrash(next_node);
  }

  bool CanMergeWithNext() override {
    auto* next = next_;
    if (next == nullptr || !next->IsOrphan()) {
      return false;
    }

    auto next_size = next->Size();
    return next_size == 0 || next_size + this->map_.Size() <
                                 Options::Constants::index_merge_threshold;
  }

  void Remove(const char* key, GarbageCollector&) override {
    Node* down = map_.Remove(key);
    if (down != nullptr) {
      down->MakeOrphan();
    }
  }

 private:
  SortedVectorMap<Options, Options::Constants::index_max_vector_size> map_;
};

}  // namespace skipvector::internal

#endif  // SKIPVECTOR_INTERNAL_NODE_INDEX_NODE_IMPL_H