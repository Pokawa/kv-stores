#include <gtest/gtest.h>

#include "internal/random_generator.h"

using namespace skipvector;
using namespace internal;

TEST(HeightGeneratorTest, ShouldReturnValuesCappedAtMax) {
  RandomGenerator uut(1, 0.5);
  for (int i = 0; i < 10; ++i) {
    EXPECT_LE(uut.GenerateHeight(), 1);
  }
}