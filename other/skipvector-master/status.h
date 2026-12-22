#ifndef SKIPVECTOR_STATUS_H
#define SKIPVECTOR_STATUS_H

#include <cstdint>

namespace skipvector {

class Status {
 public:
  Status() = default;
  Status(const Status& other) : data_(other.data_) {}

  Status& operator=(const Status& other) {
    data_ = other.data_;
    return *this;
  }

  // Operation successfull
  bool Ok() const { return data_ & kOk; }
  // Had previous value (if buffer provided it was copied there)
  bool HasValue() const { return data_ & kHasValue; }

  bool IsDeleted() const { return data_ & kIsDeleted; }

  Status& Ok(bool ok) {
    ApplyMask(ok, kOk);
    return *this;
  }

  Status& HasValue(bool has_value) {
    ApplyMask(has_value, kHasValue);
    return *this;
  }

  Status& IsDeleted(bool value) {
    ApplyMask(value, kIsDeleted);
    return *this;
  }

 private:
  void ApplyMask(bool value, std::uint8_t mask) {
    data_ = value ? (data_ | mask) : (data_ & ~mask);
  }

  static constexpr std::uint8_t kOk = 1;
  static constexpr std::uint8_t kHasValue = 2;
  static constexpr std::uint8_t kIsDeleted = 4;

  std::uint8_t data_;
};

}  // namespace skipvector

#endif  // SKIPVECTOR_STATUS_H