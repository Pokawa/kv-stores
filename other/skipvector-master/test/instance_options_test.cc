#include "instance_options.h"

#include <gtest/gtest.h>

using namespace skipvector;

TEST(InstanceOptionsTest, ShouldCompile) {
  using options = InstanceOptions<>::WithKeySize<3>::WithValueSize<4>;
  options::RandomGenerator rg(1, 0.5);

  ASSERT_EQ(options::Constants::key_size, 3);
}

TEST(InstanceOptionsTest, ShouldCreateInstanceWithVersionsList) {
  auto* skipvector = InstanceOptions<>::WithVersionsStore<
      VersionsList>::WithKeySize<3>::WithValueSize<5>::Build();

  skipvector->Put("key", "value");
  skipvector->Get("key");

  delete skipvector;
}

TEST(InstanceOptionsTest, ShouldCreateInstanceWithSingleVersion) {
  auto* skipvector = InstanceOptions<>::WithVersionsStore<
      SingleVersion>::WithKeySize<3>::WithValueSize<5>::Build();

  skipvector->Put("key", "value");
  skipvector->Get("key");

  delete skipvector;
}