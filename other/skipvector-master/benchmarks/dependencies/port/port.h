// Copyright (c) 2011 The LevelDB Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file. See the AUTHORS file for names of contributors.

#ifndef SKIPVECTOR_BENCHMARKS_DEPENDENCIES_PORT_PORT_H
#define SKIPVECTOR_BENCHMARKS_DEPENDENCIES_PORT_PORT_H

#include <cassert>
#include <condition_variable>  // NOLINT
#include <mutex>               // NOLINT
#include <shared_mutex>        // NOLINT

#include "port/thread_annotations.h"
#include "util/contention_free_shared_mutex.h"

namespace skipvector::port {

class CondVar;

// Thinly wraps std::mutex.
class LOCKABLE Mutex {
 public:
  Mutex() = default;
  ~Mutex() = default;

  Mutex(const Mutex&) = delete;
  Mutex& operator=(const Mutex&) = delete;

  void Lock() EXCLUSIVE_LOCK_FUNCTION() { mu_.lock(); }
  void Unlock() UNLOCK_FUNCTION() { mu_.unlock(); }
  void AssertHeld() ASSERT_EXCLUSIVE_LOCK() {}

 private:
  friend class CondVar;
  std::mutex mu_;
};

// Thinly wraps std::shared_mutex.
class LOCKABLE SharedMutex {
 public:
  SharedMutex() = default;
  ~SharedMutex() = default;

  SharedMutex(const SharedMutex&) = delete;
  SharedMutex& operator=(const SharedMutex&) = delete;

  void Lock() EXCLUSIVE_LOCK_FUNCTION() { mu_.lock(); }
  void Unlock() UNLOCK_FUNCTION() { mu_.unlock(); }
  void LockShared() SHARED_LOCK_FUNCTION() { mu_.lock_shared(); }
  void UnlockShared() UNLOCK_FUNCTION() { mu_.unlock_shared(); }
  void AssertHeld() ASSERT_EXCLUSIVE_LOCK() {}
  void AssertSharedHeld() ASSERT_SHARED_LOCK() {}

 private:
  sf::contention_free_shared_mutex<> mu_;
};

// Thinly wraps std::condition_variable.
class CondVar {
 public:
  explicit CondVar(Mutex* mu) : mu_(mu) { assert(mu != nullptr); }
  ~CondVar() = default;

  CondVar(const CondVar&) = delete;
  CondVar& operator=(const CondVar&) = delete;

  void Wait() {
    std::unique_lock<std::mutex> lock(mu_->mu_, std::adopt_lock);
    cv_.wait(lock);
    lock.release();
  }
  void Signal() { cv_.notify_one(); }
  void SignalAll() { cv_.notify_all(); }

 private:
  std::condition_variable cv_;
  Mutex* const mu_;
};

}  // namespace skipvector::port

#endif  // SKIPVECTOR_BENCHMARKS_DEPENDENCIES_PORT_PORT_H
