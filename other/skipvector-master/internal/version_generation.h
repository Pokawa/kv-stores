#ifndef SKIPVECTOR_INTERNAL_VERSION_GENERATION_H
#define SKIPVECTOR_INTERNAL_VERSION_GENERATION_H

#include <limits>

#include "types.h"

namespace skipvector {

namespace internal {

constexpr VersionNumber kMaxVersionNumber =
    std::numeric_limits<VersionNumber>::max();
VersionNumber GenerateVersion();

}  // namespace internal

}  // namespace skipvector

#endif  // SKIPVECTOR_INTERNAL_VERSION_GENERATION_H
