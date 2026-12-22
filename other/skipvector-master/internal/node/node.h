#ifndef SKIPVECTOR_INTERNAL_NODE_NODE_H
#define SKIPVECTOR_INTERNAL_NODE_NODE_H

#include "internal/deletable.h"
#include "internal/garbage_collector.h"
#include "internal/sequence_lock.h"

namespace skipvector::internal {

class Node : public SequenceLock, public Deletable {
 public:
  Node(bool isOrphan, Node* next) : SequenceLock(isOrphan), next_(next) {}

  [[nodiscard]] Node* Next() const { return next_; }
  void Next(Node* next) { next_ = next; }
  virtual std::size_t Size() const = 0;

  // compares minimum key of node to key (cmp(minimum_key, key))
  virtual int CompareMinimumKeyTo(const char* key) const = 0;

  virtual void MergeWithNext(GarbageCollector&) = 0;
  virtual bool CanMergeWithNext() = 0;

  virtual void Remove(const char* key, GarbageCollector& gc) = 0;

 protected:
  Node* next_;
};

}  // namespace skipvector::internal

#endif  // SKIPVECTOR_INTERNAL_NODE_NODE_H