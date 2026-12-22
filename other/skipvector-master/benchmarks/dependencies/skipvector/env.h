// Copyright (c) 2011 The LevelDB Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file. See the AUTHORS file for names of contributors.
//
// An Env is an interface used by the kdb implementation to access
// operating system functionality like the filesystem etc. Callers
// may wish to provide a custom Env object when opening a database to
// get fine gain control; e.g., to rate limit file system operations.
//
// All Env implementations are safe for concurrent access from
// multiple threads without any external synchronization.

#ifndef SKIPVECTOR_BENCHMARKS_DEPENDENCIES_SKIPVECTOR_ENV_H
#define SKIPVECTOR_BENCHMARKS_DEPENDENCIES_SKIPVECTOR_ENV_H

#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace skipvector {

class Env {
 public:
  Env() = default;

  Env(const Env&) = delete;
  Env& operator=(const Env&) = delete;

  ~Env() = default;

  // Return a default environment suitable for the current operating
  // system. Sophisticated users may wish to provide their own Env
  // implementation instead of relying on this default environment.
  //
  // The result of Default() belongs to kdb and must never be deleted.
  static Env* Default() {
    static Env env;
    return &env;
  }

  // Start a new thread, invoking "function(arg)" within the new thread.
  // When "function(arg)" returns, the thread will be destroyed.
  void StartThread(void (*function)(void* arg), void* arg);

  // Returns the number of micro-seconds since some fixed point in time. Only
  // useful for computing deltas of time.
  std::uint64_t NowMicros();
};

}  // namespace skipvector

#endif  // SKIPVECTOR_BENCHMARKS_DEPENDENCIES_SKIPVECTOR_ENV_H
