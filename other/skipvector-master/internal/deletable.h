#ifndef SKIPVECTOR_INTERNAL_DELETABLE_H
#define SKIPVECTOR_INTERNAL_DELETABLE_H

namespace skipvector::internal {

class Deletable {
 public:
  virtual ~Deletable() = default;
};

}  // namespace skipvector::internal

#endif  // SKIPVECTOR_INTERNAL_DELETABLE_H
