#ifndef SKIPVECTOR_INTERNAL_NODE_INDEX_NODE_H
#define SKIPVECTOR_INTERNAL_NODE_INDEX_NODE_H

#include "internal/node/node.h"

namespace skipvector::internal {

class IndexNode : public Node {
 public:
  IndexNode(IndexNode* next = nullptr, bool isOrphan = false)
      : Node(isOrphan, next) {}

  std::size_t Size() const override = 0;
  virtual int CompareMinimumKeyTo(const char* key) const override = 0;

  virtual Node* Down(const char* key) const = 0;
  virtual IndexNode* InsertToNewNode(const char* key, Node* value) = 0;
  virtual IndexNode* InsertToThisNode(const char* key, Node* value) = 0;

  void MergeWithNext(GarbageCollector&) override = 0;
  bool CanMergeWithNext() override = 0;

  virtual void Remove(const char* key, GarbageCollector& gc) override = 0;
};

}  // namespace skipvector::internal

#endif  // SKIPVECTOR_INTERNAL_NODE_INDEX_NODE_H