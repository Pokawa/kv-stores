#ifndef SKIPVECTOR_INTERNAL_UNSORTED_VECTOR_MAP_H
#define SKIPVECTOR_INTERNAL_UNSORTED_VECTOR_MAP_H

#include <algorithm>
#include <bitset>
#include <cstddef>
#include <cstring>

#include "internal/garbage_collector.h"

namespace skipvector::internal {

template <class Options, std::size_t kMaxSize>
class UnsortedVectorMap {
 private:
  class InternalIterator {
   public:
    InternalIterator(
        const UnsortedVectorMap<Options, kMaxSize>* vector_map, bool bit_value)
        : vector_map_(vector_map),
          index_(FindNextSlot(vector_map, 0, bit_value)),
          bit_value_(bit_value) {}

    InternalIterator(const UnsortedVectorMap<Options, kMaxSize>* vector_map,
        std::size_t index, bool bit_value)
        : vector_map_(vector_map), index_(index), bit_value_(bit_value) {}

    std::size_t operator*() const { return index_; }

    InternalIterator& operator++() {
      index_ = FindNextSlot(vector_map_, index_ + 1, bit_value_);
      return *this;
    }

    bool operator==(const InternalIterator& other) {
      return vector_map_ == other.vector_map_ && index_ == other.index_ &&
             bit_value_ == other.bit_value_;
    }

    bool operator!=(const InternalIterator& other) {
      return !operator==(other);
    }

   private:
    static std::size_t FindNextSlot(
        const UnsortedVectorMap<Options, kMaxSize>* vector_map,
        std::size_t index, bool bit_value) {
      while (index < kMaxSize &&
             vector_map->slots_mask_.test(index) != bit_value) {
        ++index;
      }
      return index;
    }

    const UnsortedVectorMap<Options, kMaxSize>* vector_map_;
    std::size_t index_;
    bool bit_value_;
  };

 public:
  using VersionsStore = typename Options::VersionsStore;
  struct Entry {
    const char* key;
    VersionsStore* value;
    std::size_t index;
  };

  class Iterator {
   public:
    Entry operator*() const {
      std::size_t index = *iterator_;
      return {.key = vector_map_->keys_[index],
          .value = vector_map_->values_[index],
          .index = index};
    }

    Iterator& operator++() {
      ++iterator_;
      return *this;
    }

    bool operator==(const Iterator& other) {
      return iterator_ == other.iterator_;
    }

    bool operator!=(const Iterator& other) {
      return iterator_ != other.iterator_;
    }

   private:
    Iterator(const UnsortedVectorMap<Options, kMaxSize>* vector_map)
        : vector_map_(vector_map), iterator_(vector_map_, true) {}

    Iterator(const UnsortedVectorMap<Options, kMaxSize>* vector_map,
        std::size_t index)
        : vector_map_(vector_map), iterator_(vector_map_, index, true) {}

    const UnsortedVectorMap<Options, kMaxSize>* vector_map_;
    InternalIterator iterator_;

    friend class UnsortedVectorMap<Options, kMaxSize>;
  };

  UnsortedVectorMap(const char* key, VersionsStore* value) {
    slots_mask_.reset();
    Insert(key, value, 0);
  }

  [[nodiscard]] std::size_t Size() const { return slots_mask_.count(); }

  // only greater keys may be appended, so first is minimum
  [[nodiscard]] const char* MinimumKey() const { return keys_[0]; }

  VersionsStore* GetEqual(const char* key) const {
    auto index = IndexOfEqualKey(key);
    if (index == kNpos) {
      return nullptr;
    }
    return values_[index];
  }

  VersionsStore* GetLessThanOrEqual(const char* key) const {
    auto index = IndexOfLessThanOrEqualKey(key);
    return values_[index];
  }

  void DeallocateValues() const {
    for (auto it = InternalBegin(true), end = InternalEnd(true); it != end;
         ++it) {
      delete values_[*it];
    }
  }

  void Insert(const char* key, VersionsStore* value) {
    std::size_t i = *InternalBegin(false);
    Insert(key, value, i);
  }

  void MoveElements(
      const char* key, UnsortedVectorMap<Options, kMaxSize>& other) {
    // copy elements to other map
    for (auto it = InternalBegin(true), end = InternalEnd(true); it != end;
         ++it) {
      auto index = *it;
      if (std::memcmp(key, keys_[index], Options::Constants::key_size) < 0) {
        other.Insert(keys_[index], values_[index]);
        slots_mask_.reset(index);
      }
    }
  }

  void MoveAllElementsTo(UnsortedVectorMap<Options, kMaxSize>& target) {
    for (auto it = InternalBegin(true), end = InternalEnd(true); it != end;
         ++it) {
      auto index = *it;
      target.Insert(keys_[index], values_[index]);
    }
  }

  Iterator begin() const { return Iterator(this); }

  Iterator end() const { return Iterator(this, kMaxSize); }

  VersionsStore* Remove(const Entry& entry) { return Remove(entry.index); }

  VersionsStore* Remove(const char* key) {
    for (auto it = InternalBegin(true), end = InternalEnd(true); it != end;
         ++it) {
      auto index = *it;
      if (std::memcmp(key, keys_[index], Options::Constants::key_size) == 0) {
        return Remove(index);
      }
    }
    return nullptr;
  }

 private:
  InternalIterator InternalBegin(bool bit_value) const {
    return InternalIterator(this, bit_value);
  }

  InternalIterator InternalEnd(bool bit_value) const {
    return InternalIterator(this, kMaxSize, bit_value);
  }

  void Insert(const char* key, VersionsStore* value, std::size_t index) {
    std::memcpy(keys_[index], key, Options::Constants::key_size);
    values_[index] = value;
    slots_mask_.set(index);
  }

  VersionsStore* Remove(std::size_t index) {
    VersionsStore* value = values_[index];
    slots_mask_.reset(index);
    return value;
  }

  std::size_t IndexOfEqualKey(const char* key) const {
    for (auto it = InternalBegin(true), end = InternalEnd(true); it != end;
         ++it) {
      auto i = *it;
      if (std::memcmp(key, keys_[i], Options::Constants::key_size) == 0) {
        return i;
      }
    }
    return kNpos;
  }

  std::size_t IndexOfLessThanOrEqualKey(const char* key) const {
    std::size_t index = 0;
    for (auto it = InternalBegin(true), end = InternalEnd(true); it != end;
         ++it) {
      auto i = *it;
      int cmp = std::memcmp(keys_[i], key, Options::key_size);
      if (cmp == 0) {
        index = i;
        break;
      } else if (cmp < 0) {
        if (std::memcmp(keys_[index], keys_[i], Options::key_size) < 0) {
          index = i;
        }
      }
    }
    return index;
  }

  static bool CompareKeys(const char* lhs, const char* rhs) {
    return std::memcmp(lhs, rhs, Options::key_size) < 0;
  }

  static constexpr std::size_t kNpos = -1;

  char keys_[kMaxSize][Options::Constants::key_size];
  VersionsStore* values_[kMaxSize];
  std::bitset<kMaxSize> slots_mask_;
  std::size_t max_index_;
};

}  // namespace skipvector::internal

#endif  // SKIPVECTOR_INTERNAL_UNSORTED_VECTOR_MAP_H
