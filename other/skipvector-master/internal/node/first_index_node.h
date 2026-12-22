#ifndef SKIPVECTOR_INTERNAL_NODE_FIRST_INDEX_NODE_H
#define SKIPVECTOR_INTERNAL_NODE_FIRST_INDEX_NODE_H

#include <cstddef>

#include "internal/node/index_node.h"
#include "internal/node/index_node_impl.h"

namespace skipvector::internal {

template <class Options>
class FirstIndexNode : public IndexNode {
 public:
  FirstIndexNode(Node* down) : IndexNode(), down_(down) {}

  virtual ~FirstIndexNode() {
    auto* node = next_;
    while (node != nullptr) {
      auto* next = node->Next();
      delete node;
      node = next;
    }
  }

  std::size_t Size() const override { return 0; }
  virtual int CompareMinimumKeyTo(const char*) const override { return -1; }

  virtual Node* Down(const char*) const override { return down_; }

  virtual IndexNode* InsertToNewNode(const char* key, Node* value) override {
    auto* node =
        new IndexNodeImpl<Options>(key, value, dynamic_cast<IndexNode*>(next_));
    next_ = node;
    return node;
  }

  virtual IndexNode* InsertToThisNode(const char* key, Node* value) override {
    return InsertToNewNode(key, value);
  }

  void MergeWithNext(GarbageCollector&) override {}
  bool CanMergeWithNext() override { return false; }

  virtual void Remove(const char*, GarbageCollector&) override {}

 private:
  Node* down_;
};

}  // namespace skipvector::internal

#endif  // SKIPVECTOR_INTERNAL_NODE_FIRST_INDEX_NODE_H