#ifndef SKIPVECTOR_INTERNAL_SKIPVECTOR_IMPL_H
#define SKIPVECTOR_INTERNAL_SKIPVECTOR_IMPL_H

#include <array>
#include <atomic>
#include <cstdint>
#include <optional>

#include "internal/iterator_impl.h"
#include "internal/node/data_node_impl.h"
#include "internal/node/first_data_node.h"
#include "internal/node/first_index_node.h"
#include "internal/random_generator.h"
#include "internal/reader_guard.h"
#include "skipvector.h"

namespace skipvector::internal {

template <class Options>
class SkipVectorImpl : public SkipVector {
 public:
  SkipVectorImpl()
      : random_generator_(Options::Constants::index_layer_count,
            Options::Constants::index_max_vector_size /
                (float)(Options::Constants::index_max_vector_size + 1)) {
    heads_[0] = new FirstDataNode<Options>();
    for (std::size_t i = 0; i < Options::Constants::index_layer_count; ++i) {
      heads_[i + 1] = new FirstIndexNode<Options>(heads_[i]);
    }
  }

  virtual ~SkipVectorImpl() {
    for (auto head : heads_) {
      delete head;
    }
  }

  virtual Status Get(const char* key, char* buffer = nullptr) override {
    ReaderGuard readerGuard;
    return GetWithoutGuard(key, buffer);
  }

  virtual Status GetWithoutGuard(
      const char* key, char* buffer = nullptr) override {
    auto version = GenerateVersion();

    std::size_t max_height = GetMaxHeight();
    Node* node = heads_[max_height];
    for (std::size_t i = 0; i < max_height; ++i) {
      node = TraverseDownIndex(node, key, false);
    }

    return TraverseRightAndRead(node, key, version, buffer);
  }

  virtual Status Put(
      const char* key, const char* value, char* buffer = nullptr) override {
    ReaderGuard readerGuard;
    return PutWithoutGuard(key, value, buffer);
  }

  virtual Status PutWithoutGuard(
      const char* key, const char* value, char* buffer = nullptr) override {
    IndexNode* visited[Options::Constants::index_layer_count] = {nullptr};

    auto height = random_generator_.GenerateHeight();
    UpdateMaxHeight(height);

    std::size_t max_height = GetMaxHeight();
    Node* node = heads_[max_height];
    for (std::size_t i = 0; i < max_height; ++i) {
      node = i < max_height - height
                 ? TraverseDownIndex(node, key, true)
                 : TraverseDownAndFreeze(node, key, &visited[i]);
    }

    auto* target_node =
        dynamic_cast<DataNode*>(TraverseRightAndFreeze(node, key));

    target_node->Acquire();

    Status status = target_node->InsertAnotherVersion(
        key, value, buffer, garbage_collector_, random_generator_);
    if (status.Ok()) {
      target_node->ReleaseAndThaw();

      // Thaw all index nodes
      for (std::size_t i = 0; i < height; ++i) {
        visited[max_height - i - 1]->Thaw();
      }

      // if we inserted another version it must be DataNodeImpl
      TryRemoveFirstEntry(AsDataNodeImpl(target_node));

      return status;
    }

    // If height is 0 then none of the index nodes are frozen
    if (height == 0) {
      auto* inserted_data_node =
          AsDataNodeImpl(target_node->InsertToThisNode(key, value));
      target_node->ReleaseAndThaw();

      TryRemoveFirstEntry(inserted_data_node);

      return Status().Ok(true).HasValue(false);
    }

    Node* inserted_node = target_node->InsertToNewNode(key, value);
    target_node->ReleaseAndThaw();

    for (std::size_t i = 1; i < height; ++i) {
      visited[max_height - i]->Acquire();
      inserted_node =
          visited[max_height - i]->InsertToNewNode(key, inserted_node);
      visited[max_height - i]->ReleaseAndThaw();
    }

    visited[max_height - height]->Acquire();
    visited[max_height - height]->InsertToThisNode(key, inserted_node);
    visited[max_height - height]->ReleaseAndThaw();

    return Status().Ok(true).HasValue(false);
  }

  virtual Status Delete(const char* key, char* buffer = nullptr) override {
    ReaderGuard readerGuard;
    return DeleteWithoutGuard(key, buffer);
  }

  virtual Status DeleteWithoutGuard(
      const char* key, char* buffer = nullptr) override {
    std::size_t max_height = GetMaxHeight();
    Node* node = heads_[max_height];
    for (std::size_t i = 0; i < max_height; ++i) {
      node = TraverseDownIndex(node, key, true);
    }

    auto* target_node =
        dynamic_cast<DataNode*>(TraverseRightAndFreeze(node, key));
    target_node->Acquire();

    Status status =
        target_node->Delete(key, buffer, garbage_collector_, random_generator_);
    target_node->ReleaseAndThaw();

    if (status.HasValue()) {
      TryRemoveFirstEntry(AsDataNodeImpl(target_node));
    }

    return status;
  }

  virtual Status HardDelete(const char* key, VersionNumber version) override {
    ReaderGuard readerGuard;
    return HardDeleteWithoutGuard(key, version);
  }

  virtual Status HardDeleteWithoutGuard(
      const char* key, VersionNumber version) override {
    std::size_t max_height = GetMaxHeight();
    Node* node = heads_[max_height];
    for (std::size_t i = 0; i < max_height; ++i) {
      node = TraverseDownIndex(node, key, true);
    }

    auto* target_node =
        dynamic_cast<DataNode*>(TraverseRightAndFreeze(node, key));
    target_node->Acquire();

    Status status = target_node->HardDelete(key, version, garbage_collector_);
    target_node->ReleaseAndThaw();
    if (status.HasValue()) {
      TryRemoveFirstEntry(AsDataNodeImpl(target_node));
    }
    return status;
  }

  virtual Iterator* NewIterator() const override {
    auto version = Readers::TakeSnapshot();
    return NewIterator(version);
  }

  virtual Iterator* NewIterator(VersionNumber version) const override {
    // assumes that snapshot for specified version is already taken
    std::size_t max_height = GetMaxHeight();
    return new IteratorImpl<Options>(
        heads_[max_height], max_height, version, false);
  }

  void RegisterThread() override { Readers::RegisterThread(); }

  void UnregisterThread() override {
    if (Readers::IsThreadRegistered()) {
      Readers::UnregisterThread();
    }
  }

  void FreezeThread() override { Readers::FreezeThread(); }

  void ThawThread() override {
    if (Readers::IsThreadFrozen()) {
      Readers::ThawThread();
    }
  }

  [[nodiscard]] VersionNumber TakeSnapshot() override {
    if (!Readers::IsThreadRegistered()) {
      Readers::RegisterThread();
    }
    return Readers::TakeSnapshot();
  }

  void ReleaseSnapshot(VersionNumber snapshot) override {
    Readers::ReleaseSnapshot(snapshot);
  }

  void RefreshThread() override { Readers::RefreshThread(); }

 private:
  Node* TraverseDownAndFreeze(
      Node* node, const char* key, IndexNode** visited) {
    auto* last = dynamic_cast<IndexNode*>(TraverseRightAndFreeze(node, key));
    *visited = last;
    return last->Down(key);
  }

  Node* TraverseDownIndex(Node* node, const char* key, bool is_merging) {
    std::uint64_t seq_num = 0;
    while (true) {
      // can't assign to node due to merge
      Node* rightmost = TraverseRight(node, key, &seq_num, is_merging);
      Node* below = dynamic_cast<const IndexNode*>(rightmost)->Down(key);
      if (rightmost->Verify(seq_num)) {
        return below;
      }
    }
  }

  Status TraverseRightAndRead(
      Node* node, const char* key, VersionNumber version, char* buffer) {
    std::uint64_t seq_num = 0;
    while (true) {
      node = TraverseRight(node, key, &seq_num, false);
      Status status =
          dynamic_cast<const DataNode*>(node)->Get(key, version, buffer);
      if (node->Verify(seq_num)) {
        return status;
      }
    }
  }

  Node* TraverseRightAndFreeze(Node* node, const char* key) {
    std::uint64_t seq_num = 0;
    while (true) {
      node = TraverseRight(node, key, &seq_num, true);
      if (node->TryFreeze()) {
        if (node->Verify(seq_num)) {
          return node;
        } else {
          node->Thaw();
        }
      }
    }
  }

  Node* TraverseRight(Node* node, const char* key, std::uint64_t* out_seq_num,
      bool is_merging) {
    while (true) {
      auto seq_num = node->SequenceNumber();
      Node* next = node->Next();
      if (next != nullptr && next->Size() == 0) {
        if (node->TryUpgrade(seq_num)) {
          garbage_collector_.AddToTrash(next);
          node->Next(next->Next());
          node->Release();
        }
        continue;
      }

      if (is_merging && next != nullptr) {
        auto seq_num_next = next->SequenceNumber();
        if (node->CanMergeWithNext()) {
          TryMerge(node, next, seq_num, seq_num_next);
          continue;
        }
      }

      if (next == nullptr ||
          (next->Size() != 0 && next->CompareMinimumKeyTo(key) > 0)) {
        if (node->Verify(seq_num)) {
          *out_seq_num = seq_num;
          return node;
        }
      } else if (node->Verify(seq_num)) {
        node = next;
      }
    }
  }

  void TryMerge(Node* node, Node* next, VersionNumber node_seq_num,
      VersionNumber next_seq_num) {
    if (!node->TryUpgrade(node_seq_num)) {
      return;
    }

    if (!next->TryUpgrade(next_seq_num)) {
      node->Release();
      return;
    }

    node->MergeWithNext(garbage_collector_);
    next->Release();
    node->Release();
  }

  std::size_t GetMaxHeight() const {
    return max_height_.load(std::memory_order_relaxed);
  }

  void UpdateMaxHeight(std::size_t height) {
    std::size_t curr_height;
    do {
      curr_height = max_height_.load(std::memory_order_relaxed);
    } while (height > curr_height &&
             !max_height_.compare_exchange_strong(curr_height, height,
                 std::memory_order_release, std::memory_order_relaxed));
  }

  void TryRemoveFirstEntry(DataNodeImpl<Options>* target_node) {
    std::uint64_t seq_num;
    char key[Options::Constants::key_size];
    bool should_remove;

    do {
      seq_num = target_node->SequenceNumber();
      std::memcpy(
          key, (*target_node->Map().begin()).key, Options::Constants::key_size);
      should_remove = target_node->FirstEntryShouldBeRemoved();
    } while (should_remove && !target_node->Verify(seq_num));

    if (should_remove) {
      RemoveKeyFromSkipVector(key);
    }
  }

  void RemoveKeyFromSkipVector(const char* key) {
    // Uses ReaderGuard of Put or Delete in which it was called
    std::size_t max_height = GetMaxHeight();
    Node* node = heads_[max_height];

    for (std::size_t i = 0; i < max_height; ++i) {
      node = TraverseDownAndRemoveKey(dynamic_cast<IndexNode*>(node), key);
    }

    std::uint64_t seq_num = 0;
    Node* target_node;
    do {
      target_node = TraverseRight(node, key, &seq_num, false);
    } while (!target_node->TryUpgrade(seq_num));

    target_node->Remove(key, garbage_collector_);
    target_node->Release();
  }

  Node* TraverseDownAndRemoveKey(Node* node, const char* key) {
    std::uint64_t seq_num = 0;
    while (true) {
      // Put or Delete should have already done necessary merges
      // so we set `is_merging` flag to false
      IndexNode* rightmost =
          dynamic_cast<IndexNode*>(TraverseRight(node, key, &seq_num, false));
      if (rightmost->TryUpgrade(seq_num)) {
        Node* down = rightmost->Down(key);
        rightmost->Remove(key, garbage_collector_);
        rightmost->Release();
        return down;
      }
    }
  }

  DataNodeImpl<Options>* AsDataNodeImpl(Node* node) {
    return dynamic_cast<DataNodeImpl<Options>*>(node);
  }

  Node* heads_[Options::Constants::index_layer_count + 1];
  typename Options::RandomGenerator random_generator_;
  GarbageCollector garbage_collector_;
  std::atomic<std::size_t> max_height_{0};
};

}  // namespace skipvector::internal

#endif  // SKIPVECTOR_INTERNAL_SKIPVECTOR_IMPL_H
