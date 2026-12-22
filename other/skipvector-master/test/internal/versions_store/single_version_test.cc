#include "internal/versions_store/single_version.h"

#include <gtest/gtest.h>

#include "instance_options.h"

using namespace skipvector;
using namespace internal;

TEST(SingleVersionTest, ShouldntCopyValueIfNoBuffer) {
  auto list =
      internal::SingleVersion<OptionsConstants<>::WithValueSize<5>>("value");
  auto status = list.Get(GenerateVersion(), nullptr);
  EXPECT_TRUE(status.Ok());
  EXPECT_TRUE(status.HasValue());
}

TEST(SingleVersionTest, InsertShouldUpdateValue) {
  char buffer[6];
  auto list =
      internal::SingleVersion<OptionsConstants<>::WithValueSize<6>>("value1");
  auto status1 = list.Insert("value2", nullptr);
  auto status2 = list.Get(GenerateVersion(), buffer);
  EXPECT_TRUE(status1.Ok());
  EXPECT_TRUE(status1.HasValue());
  EXPECT_TRUE(status2.Ok());
  EXPECT_TRUE(status2.HasValue());
  EXPECT_EQ(0, strncmp("value2", buffer, 5));
}

TEST(SingleVersionTest, MultipleInsertsShouldKeepUpdatingValue) {
  char buffer[6];
  auto list =
      internal::SingleVersion<OptionsConstants<>::WithValueSize<6>>("value1");
  list.Insert("value2", nullptr);
  list.Insert("value3", nullptr);
  list.Get(GenerateVersion(), buffer);
  EXPECT_EQ(0, strncmp("value3", buffer, 5));
}

TEST(SingleVersionTest, GetShouldConsiderVersion) {
  char buffer[6];
  auto list =
      internal::SingleVersion<OptionsConstants<>::WithValueSize<6>>("value1");
  auto version = GenerateVersion();
  list.Insert("value2", nullptr);
  auto status = list.Get(version, buffer);
  EXPECT_TRUE(status.Ok());
  EXPECT_FALSE(status.HasValue());
}

TEST(SingleVersionTest, DeleteShouldPlaceTombstone) {
  auto list =
      internal::SingleVersion<OptionsConstants<>::WithValueSize<6>>("value1");
  list.Delete(nullptr);
  auto status = list.Get(GenerateVersion(), nullptr);
  EXPECT_TRUE(status.Ok());
  EXPECT_FALSE(status.HasValue());
}
