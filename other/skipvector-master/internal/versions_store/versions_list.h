#ifndef SKIPVECTOR_INTERNAL_VERSIONS_STORE_VERSIONS_LIST_H
#define SKIPVECTOR_INTERNAL_VERSIONS_STORE_VERSIONS_LIST_H

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "internal/garbage_collector.h"
#include "internal/readers.h"
#include "internal/version_generation.h"
#include "status.h"

namespace skipvector::internal {

template <class Constants>
class VersionsList : public Deletable {
  class VersionsNode;

 public:
  explicit VersionsList(const char* value) : head_(new InsertedNode(value)) {
    head_->InitVersion();
  }

  ~VersionsList() override { delete head_; }

  Status Get(VersionNumber version, char* buffer) const {
    const auto* curr = head_;
    while (curr != nullptr &&
           (curr->Version() == 0 || curr->Version() > version)) {
      curr = curr->Next();
    }
    if (curr == nullptr || curr->Deleted()) {
      // status of get with no key found should be ok as operation itself was
      // successful - HasValue tells us that there was no value
      return Status().Ok(true).HasValue(false);
    }
    if (buffer != nullptr) {
      std::memcpy(buffer, curr->Value(), Constants::value_size);
    }
    return Status().Ok(true).HasValue(true);
  }

  Status Insert(const char* value, char* buffer) {
    VersionsNode* head = head_;
    VersionsNode* new_node = new InsertedNode(value, head);
    return Prepend(new_node, buffer);
  }

  Status Delete(char* buffer) {
    VersionsNode* head = head_;
    VersionsNode* new_node = new DeletedNode(head);
    return Prepend(new_node, buffer);
  }

  Status HardDelete(VersionNumber version, GarbageCollector& gc) {
    VersionsNode* curr = head_;
    VersionsNode* prev = nullptr;
    while (curr != nullptr && (curr->Version() != version)) {
      prev = curr;
      curr = curr->Next();
    }
    if (curr == nullptr) {
      // status of get with no key found should be ok as operation itself was
      // successful - HasValue tells us that there was no value
      return Status().Ok(true).HasValue(false);
    } else if (prev == nullptr) {
      head_ = nullptr;
    } else {
      prev->Next(nullptr);
    }
    bool has_value = !curr->Deleted();
    VersionsNode* tmp = nullptr;
    while (curr != nullptr) {
      tmp = curr->Next();
      curr->Next(nullptr);
      gc.AddToTrash(curr);
      curr = tmp;
    }

    return Status().Ok(true).HasValue(has_value);
  }

  void CollectGarbage(GarbageCollector& gc) {
    auto oldest_snapshot = Readers::GetOldestSnapshot();
    auto node = head_;
    while (
        node->Next() != nullptr && node->Next()->Version() > oldest_snapshot) {
      node = node->Next();
    }

    if (node->Next() != nullptr && !node->Next()->Deleted()) {
      node = node->Next();
    }

    if (node->Next() != nullptr) {
      VersionsNode* next = node->Next();
      node->Next(nullptr);
      gc.AddToTrash(next);
    }
  }

  [[nodiscard]] bool IsEmpty() const { return head_ == nullptr; }

 private:
  Status Prepend(VersionsNode* new_node, char* buffer) {
    VersionsNode* head = head_;
    head_ = new_node;
    new_node->InitVersion();
    bool head_is_not_null = true;
    if (head == nullptr || head->Deleted()) {
      head_is_not_null = false;
    } else if (buffer != nullptr) {
      std::memcpy(buffer, head->Value(), Constants::value_size);
    }
    return Status().Ok(true).HasValue(head_is_not_null);
  }

  class VersionsNode : public Deletable {
    VersionNumber version_;
    VersionsNode* next_;

   public:
    explicit VersionsNode(VersionsNode* next = nullptr)
        : version_(0), next_(next) {}
    ~VersionsNode() override { delete next_; }

    [[nodiscard]] VersionNumber Version() const { return version_; }
    [[nodiscard]] VersionsNode* Next() const { return next_; }
    void Next(VersionsNode* node) { next_ = node; }
    [[nodiscard]] virtual bool Deleted() const = 0;
    [[nodiscard]] virtual const char* Value() const = 0;

    void InitVersion() { version_ = GenerateVersion(); }
  };

  class InsertedNode : public VersionsNode {
    char value_[Constants::value_size];

   public:
    explicit InsertedNode(const char* value, VersionsNode* next = nullptr)
        : VersionsNode(next) {
      std::memcpy(value_, value, Constants::value_size);
    }

    [[nodiscard]] bool Deleted() const override { return false; }
    [[nodiscard]] const char* Value() const override { return value_; }
  };

  class DeletedNode : public VersionsNode {
   public:
    explicit DeletedNode(VersionsNode* next = nullptr) : VersionsNode(next) {}

    [[nodiscard]] bool Deleted() const override { return true; }
    [[nodiscard]] const char* Value() const override { return nullptr; }
  };

  VersionsNode* head_;
};

}  // namespace skipvector::internal

#endif  // SKIPVECTOR_INTERNAL_VERSIONS_STORE_VERSIONS_LIST_H
