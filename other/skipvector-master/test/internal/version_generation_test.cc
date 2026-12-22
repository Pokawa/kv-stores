#include "internal/version_generation.h"

#include <gtest/gtest.h>

using namespace skipvector;
using namespace internal;

TEST(VersionGenerationTest, ValueShouldntDecrease) {
  auto a = GenerateVersion();
  auto b = GenerateVersion();
  EXPECT_GE(b, a);
}