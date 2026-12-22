#ifndef SKIPVECTOR_INTERNAL_VERSIONS_STORE_VERSIONS_STORE_TYPE_H
#define SKIPVECTOR_INTERNAL_VERSIONS_STORE_VERSIONS_STORE_TYPE_H

#include "internal/versions_store/single_version.h"
#include "internal/versions_store/versions_list.h"

namespace skipvector {

template <class Constants>
using VersionsList = internal::VersionsList<Constants>;

template <class Constants>
using SingleVersion = internal::SingleVersion<Constants>;

}  // namespace skipvector

#endif  // SKIPVECTOR_INTERNAL_VERSIONS_STORE_VERSIONS_STORE_TYPE_H