#include "internal/version_generation.h"

#ifdef _WIN32
#include <intrin.h>
skipvector::VersionNumber skipvector::internal::GenerateVersion() {
  return __rdtsc();
}
#else
#include <x86intrin.h>

skipvector::VersionNumber skipvector::internal::GenerateVersion() {
  unsigned int lo, hi;
  __asm__ __volatile__("rdtsc" : "=a"(lo), "=d"(hi));
  return ((std::uint64_t)hi << 32 | lo);
}
#endif