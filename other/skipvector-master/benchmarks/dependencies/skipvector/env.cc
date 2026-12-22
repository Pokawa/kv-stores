// Copyright (c) 2011 The LevelDB Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file. See the AUTHORS file for names of contributors.

#include "skipvector/env.h"

#include <sys/time.h>

#include <cstdint>
#include <thread>

namespace skipvector {

void Env::StartThread(void (*thread_main)(void* thread_main_arg),
                      void* thread_main_arg) {
  std::thread new_thread(thread_main, thread_main_arg);
  new_thread.detach();
}

std::uint64_t Env::NowMicros() {
  static constexpr std::uint64_t kUsecondsPerSecond = 1000000;
  struct ::timeval tv;
  ::gettimeofday(&tv, nullptr);
  return static_cast<std::uint64_t>(tv.tv_sec) * kUsecondsPerSecond +
         tv.tv_usec;
}

}  // namespace skipvector
