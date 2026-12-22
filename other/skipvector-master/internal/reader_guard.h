#ifndef SKIPVECTOR_INTERNAL_READER_GUARD_H
#define SKIPVECTOR_INTERNAL_READER_GUARD_H

#include "internal/readers.h"

namespace skipvector::internal {

class ReaderGuard {
 public:
  ReaderGuard()
      : is_registered(Readers::IsThreadRegistered()),
        is_frozen(Readers::IsThreadFrozen()) {
    if (!is_registered) {
      Readers::RegisterThread();
    } else if (is_frozen) {
      Readers::ThawThread();
    }
  }

  ~ReaderGuard() {
    if (!is_registered || is_frozen) {
      Readers::FreezeThread();
    }
  }

 private:
  bool is_registered, is_frozen;
};

}  // namespace skipvector::internal

#endif  // SKIPVECTOR_INTERNAL_READER_GUARD_H
