#ifndef SKIPVECTOR_INTERNAL_SORTED_VECTOR_MAP_H
#define SKIPVECTOR_INTERNAL_SORTED_VECTOR_MAP_H

#include <algorithm>
#include <cstddef>
#include <cstring>

#include "internal/garbage_collector.h"
#include "internal/node/node.h"

namespace skipvector::internal {

template <class Options, std::size_t kMaxSize>
class SortedVectorMap {
 public:
  struct Entry {
    const char* key;
    Node* value;
  };

  class Iterator {
   public:
    Entry operator*() const {
      return {.key = vector_map_->keys_[index_],
          .value = vector_map_->values_[index_]};
    }

    Iterator& operator++() {
      ++index_;
      return *this;
    }

    bool operator==(const Iterator& other) {
      return vector_map_ == other.vector_map_ && index_ == other.index_;
    }

    bool operator!=(const Iterator& other) {
      return vector_map_ != other.vector_map_ || index_ != other.index_;
    }

   private:
    Iterator(const SortedVectorMap<Options, kMaxSize>* vector_map = nullptr,
        std::size_t index = 0)
        : vector_map_(vector_map), index_(index) {}

    const SortedVectorMap<Options, kMaxSize>* vector_map_;
    std::size_t index_;

    friend class SortedVectorMap<Options, kMaxSize>;
  };

  SortedVectorMap(const char* key, Node* value) : size_(0) {
    InsertToSorted(key, value);
  }

  [[nodiscard]] std::size_t Size() const { return size_; }

  // only greater keys may be appended, so first is minimum
  [[nodiscard]] const char* MinimumKey() const { return keys_[0]; }

  Node* GetEqual(const char* key) const {
    auto index = IndexOfEqualKey(key);
    if (index == kNpos) {
      return nullptr;
    }
    return values_[index];
  }

  Node* GetLessThanOrEqual(const char* key) const {
    auto index = IndexOfLessThanOrEqualKey(key);
    return values_[index];
  }

  Node* SortedGetLessThanOrEqual(const char* key) const {
    auto index = SortedIndexOfLessThanOrEqualKey(key);
    return values_[index];
  }

  void DeallocateValues() const {
    for (std::size_t i = 0; i < size_; ++i) {
      delete values_[i];
    }
  }

  void InsertToSorted(const char* key, Node* value) {
    std::size_t index =
        std::upper_bound(keys_, keys_ + size_, key, CompareKeys) - keys_;
    for (std::size_t i = size_; i > index; --i) {
      std::memcpy(keys_[i], keys_[i - 1], Options::Constants::key_size);
      values_[i] = values_[i - 1];
    }
    std::memcpy(keys_[index], key, Options::Constants::key_size);
    values_[index] = value;
    ++size_;
  }

  void MoveElements(
      const char* key, SortedVectorMap<Options, kMaxSize>& other) {
    bool moved[kMaxSize] = {false};
    int moved_count = 0;
    // copy elements to other map
    for (std::size_t i = 0; i < size_; ++i) {
      if (std::memcmp(key, keys_[i], Options::Constants::key_size) < 0) {
        other.InsertToSorted(keys_[i], values_[i]);
        moved[i] = true;
        ++moved_count;
      }
    }

    // remove copied elements
    for (std::size_t i = 0, j = 0, end = size_ - moved_count; i < end; ++i) {
      while (j < size_ && moved[j]) {
        ++j;
      }
      if (i != j) {
        std::memcpy(keys_[i], keys_[j], Options::Constants::key_size);
        values_[i] = values_[j];
      }
      ++j;
    }
    size_ -= moved_count;
  }

  void MoveAllElementsTo(SortedVectorMap<Options, kMaxSize>& target) {
    for (std::size_t i = 0; i < size_; ++i) {
      target.InsertToSorted(keys_[i], values_[i]);
    }
  }

  Iterator begin() const { return Iterator(this); }

  Iterator end() const { return Iterator(this, size_); }

  Node* Remove(const char* key) {
    for (std::size_t i = 0; i < size_; ++i) {
      if (std::memcmp(key, keys_[i], Options::Constants::key_size) == 0) {
        return Remove(i);
      }
    }
    return nullptr;
  }

  void RemoveEntries(const bool* mask) {
    for (std::size_t read_index = 0, write_index = 0; write_index < size_;
         ++read_index, ++write_index) {
      if (read_index != write_index) {
        std::memcpy(keys_ + write_index, keys_ + read_index,
            Options::Constants::key_size);
        values_[write_index] = values_[read_index];
      }

      if (mask[read_index]) {
        --write_index;
        --size_;
      }
    }
  }

 private:
  Node* Remove(std::size_t index) {
    Node* value = values_[index];
    --size_;
    for (std::size_t i = index; i < size_; ++i) {
      std::memcpy(keys_ + i, keys_ + i + 1, Options::Constants::key_size);
      values_[i] = values_[i + 1];
    }
    return value;
  }

  std::size_t IndexOfEqualKey(const char* key) const {
    for (std::size_t i = 0; i < size_; ++i) {
      if (std::memcmp(key, keys_[i], Options::Constants::key_size) == 0) {
        return i;
      }
    }
    return kNpos;
  }

  std::size_t IndexOfLessThanOrEqualKey(const char* key) const {
    std::size_t index = 0;
    for (std::size_t i = 0; i < size_; ++i) {
      int cmp = std::memcmp(keys_[i], key, Options::Constants::key_size);
      if (cmp == 0) {
        index = i;
        break;
      } else if (cmp < 0) {
        if (std::memcmp(keys_[index], keys_[i], Options::Constants::key_size) <
            0) {
          index = i;
        }
      }
    }
    return index;
  }

  std::size_t SortedIndexOfLessThanOrEqualKey(const char* key) const {
    std::size_t index = 0;
    for (std::size_t i = 0; i < size_; ++i) {
      int cmp = std::memcmp(keys_[i], key, Options::Constants::key_size);
      if (cmp == 0) {
        index = i;
        break;
      } else if (cmp > 0) {
        break;
      }
    }
    return index;
  }

  static bool CompareKeys(const char* lhs, const char* rhs) {
    return std::memcmp(lhs, rhs, Options::Constants::key_size) < 0;
  }

  static constexpr std::size_t kNpos = -1;

  char keys_[kMaxSize][Options::Constants::key_size];
  Node* values_[kMaxSize];
  std::size_t size_;
};

}  // namespace skipvector::internal

#endif  // SKIPVECTOR_INTERNAL_SORTED_VECTOR_MAP_H
