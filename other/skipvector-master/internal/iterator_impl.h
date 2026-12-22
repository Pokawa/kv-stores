#ifndef SKIPVECTOR_INTERNAL_ITERATOR_IMPL_H
#define SKIPVECTOR_INTERNAL_ITERATOR_IMPL_H

#include <cstdint>
#include <cstdio>
#include <cstring>

#include "internal/node/data_node.h"
#include "internal/node/data_node_impl.h"
#include "internal/node/index_node.h"
#include "iterator.h"
#include "readers.h"

namespace skipvector {

namespace internal {

template <class Options>
class IteratorImpl : public Iterator {
 public:
  IteratorImpl(const Node* head, std::size_t max_height, VersionNumber version,
      bool snapshot_owner = true)
      : head_(head),
        max_height_(max_height),
        data_node_(nullptr),
        version_(version),
        snapshot_owner_(snapshot_owner) {}

  virtual ~IteratorImpl() {
    if (snapshot_owner_) {
      Readers::ReleaseSnapshot(version_);
    }
  }

  virtual bool Valid() const override { return data_node_ != nullptr; }

  virtual void SeekToFirst() override {
    const Node* node = head_;
    for (std::size_t i = 0; i < max_height_; ++i) {
      // no need to check seq number,
      // first node's down pointer will never change
      node = dynamic_cast<const IndexNode*>(node)->Down(nullptr);
    }
    data_node_ = dynamic_cast<const DataNode*>(node);
    FindFirstNonEmpty();
    node_index_ = 0;
  }

  virtual void Seek(const char* key) override {
    const Node* node = head_;
    for (std::size_t i = 0; i < max_height_; ++i) {
      node = TraverseDown(node, key);
    }
    TraverseRightAndCache(node, key);
  }

  virtual void Next() override {
    if (node_index_ + 1 == node_size_) {
      char last_key[Options::Constants::key_size];
      std::memcpy(last_key, Key(), Options::Constants::key_size);
      FindNextNonEmpty(last_key);
    } else {
      ++node_index_;
    }
  }

  virtual const char* Key() const override { return KeyAt(node_index_); }

  virtual const char* Value() const override { return ValueAt(node_index_); }

 private:
  void CacheNode(const DataNode* data_node) {
    const auto* node = dynamic_cast<const DataNodeImpl<Options>*>(data_node);
    if (node == nullptr) {
      node_size_ = 0;
      return;
    }

    char tmp_keys_buffer[Options::Constants::data_max_vector_size *
                         Options::Constants::key_size];
    char tmp_values_buffer[Options::Constants::data_max_vector_size *
                           Options::Constants::value_size];
    CopyDataNodeImpl(node, tmp_keys_buffer, tmp_values_buffer);
    SortCachedNode(tmp_keys_buffer, tmp_values_buffer);
  }

  void CopyDataNodeImpl(const DataNodeImpl<Options>* node, char* keys_buffer,
      char* values_buffer) {
    node_size_ = 0;
    for (auto entry : node->Map()) {
      auto* versions_list = entry.value;
      if (versions_list == nullptr) {
        continue;
      }
      Status status = versions_list->Get(version_, values_buffer);
      if (!status.Ok() || !status.HasValue()) {
        continue;
      }
      ++node_size_;
      values_buffer += Options::Constants::value_size;
      std::memcpy(keys_buffer, entry.key, Options::Constants::key_size);
      keys_buffer += Options::Constants::key_size;
    }
  }

  void SortCachedNode(const char* keys_buffer, const char* values_buffer) {
    auto node_size = node_size_;
    std::size_t order[Options::Constants::data_max_vector_size];
    for (std::size_t i = 0; i < node_size; ++i) {
      order[i] = i;
    }

    for (std::size_t i = 0; i < node_size; ++i) {
      for (std::size_t j = i + 1; j < node_size; ++j) {
        const char* lhs = keys_buffer + order[i] * Options::Constants::key_size;
        const char* rhs = keys_buffer + order[j] * Options::Constants::key_size;
        if (std::memcmp(lhs, rhs, Options::Constants::key_size) > 0) {
          std::swap(order[i], order[j]);
        }
      }
      std::memcpy(keys_buffer_ + i * Options::Constants::key_size,
          keys_buffer + order[i] * Options::Constants::key_size,
          Options::Constants::key_size);
      std::memcpy(values_buffer_ + i * Options::Constants::value_size,
          values_buffer + order[i] * Options::Constants::value_size,
          Options::Constants::value_size);
    }
  }

  void SeekKeyInCachedNode(const char* key) {
    // data_node_ == nullptr if not found
    for (std::size_t i = 0; i < node_size_; ++i) {
      if (std::memcmp(key, KeyAt(i), Options::Constants::key_size) == 0) {
        node_index_ = i;
        return;
      }
    }
    data_node_ = nullptr;
  }

  void SeekNextKeyInCachedNode(const char* key) {
    for (std::size_t i = 0; i < node_size_; ++i) {
      auto cmp = std::memcmp(key, KeyAt(i), Options::Constants::key_size);
      if (cmp == 0) {
        node_index_ = i + 1;
        return;
      } else if (cmp < 0) {
        node_index_ = i;
        return;
      }
    }
    node_index_ = node_size_;
  }

  const char* KeyAt(std::size_t index) const {
    return keys_buffer_ + index * Options::Constants::key_size;
  }

  const char* ValueAt(std::size_t index) const {
    return values_buffer_ + index * Options::Constants::value_size;
  }

  void TraverseRightAndCache(const Node* node, const char* key) {
    bool go_right = true;
    while (go_right) {
      auto seq_num = node->SequenceNumber();
      const Node* next = node->Next();
      while (next != nullptr && next->Size() == 0) {
        next = next->Next();
      }
      if (next == nullptr || next->CompareMinimumKeyTo(key) > 0) {
        data_node_ = dynamic_cast<const DataNode*>(node);
        CacheNode(data_node_);
        SeekKeyInCachedNode(key);
        go_right = false;
      }
      if (node->Verify(seq_num)) {
        node = next;
      } else {
        go_right = true;
      }
    }
  }

  const Node* TraverseDown(const Node* node, const char* key) const {
    bool go_right = true;
    while (go_right) {
      auto seq_num = node->SequenceNumber();
      const Node* next = node->Next();
      if (next == nullptr || next->CompareMinimumKeyTo(key) > 0) {
        next = dynamic_cast<const IndexNode*>(node)->Down(key);
        go_right = false;
      }
      if (node->Verify(seq_num)) {
        node = next;
      } else {
        go_right = true;
      }
    }
    return node;
  }

  void FindFirstNonEmpty() {
    do {
      auto seq_num = data_node_->SequenceNumber();
      const auto* next = dynamic_cast<const DataNode*>(data_node_->Next());
      CacheNode(next);
      if (data_node_->Verify(seq_num)) {
        data_node_ = next;
      } else {
        node_size_ = 0;
      }
    } while (data_node_ != nullptr && node_size_ == 0);
  }

  void FindNextNonEmpty(const char* key) {
    bool less;
    do {
      auto seq_num = data_node_->SequenceNumber();
      const auto* next = dynamic_cast<const DataNode*>(data_node_->Next());
      if (next != nullptr && next->CompareMinimumKeyTo(key) >= 0) {
        CacheNode(next);
        SeekNextKeyInCachedNode(key);
        less = node_index_ == node_size_;
      } else {
        less = true;
      }
      if (data_node_->Verify(seq_num)) {
        data_node_ = next;
      } else {
        node_size_ = 0;
      }
    } while (data_node_ != nullptr && (node_size_ == 0 || less));
  }

  const Node* head_;
  const std::size_t max_height_;
  const DataNode* data_node_;
  const VersionNumber version_;
  const bool snapshot_owner_;
  std::size_t node_size_, node_index_;
  char keys_buffer_[Options::Constants::data_max_vector_size *
                    Options::Constants::key_size];
  char values_buffer_[Options::Constants::data_max_vector_size *
                      Options::Constants::value_size];
};

}  // namespace internal

}  // namespace skipvector

#endif  // SKIPVECTOR_INTERNAL_ITERATOR_IMPL_H
