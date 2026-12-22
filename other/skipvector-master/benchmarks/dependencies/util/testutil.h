// Copyright (c) 2011 The LevelDB Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file. See the AUTHORS file for names of contributors.

#ifndef SKIPVECTOR_BENCHMARKS_DEPENDENCIES_UTIL_TESTUTIL_H
#define SKIPVECTOR_BENCHMARKS_DEPENDENCIES_UTIL_TESTUTIL_H

#include <cstddef>
#include <string>

#include "skipvector/slice.h"
#include "util/random.h"

namespace skipvector::test {

// Store in *dst a random string of length "len" and return a Slice that
// references the generated data.
Slice RandomString(Random* rnd, int len, std::string* dst);

// Store in *dst a string of length "len" that will compress to
// "N*compressed_fraction" bytes and return a Slice that references
// the generated data.
Slice CompressibleString(Random* rnd, double compressed_fraction,
                         std::size_t len, std::string* dst);

}  // namespace skipvector::test

#endif  // STORAGE_KDB_UTIL_TESTUTIL_H_
