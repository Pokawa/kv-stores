#include "internal/readers.h"

namespace skipvector::internal {

thread_local VersionNumber Readers::default_version_ = 0;
thread_local std::vector<VersionNumber> Readers::local_versions_;
thread_local std::atomic<VersionNumber> Readers::min_version_ = 0;
std::shared_mutex Readers::mutex_;
std::vector<std::atomic<VersionNumber>*> Readers::readers_;

}  // namespace skipvector::internal
