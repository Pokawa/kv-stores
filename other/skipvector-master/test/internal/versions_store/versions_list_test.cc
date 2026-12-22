#include "internal/versions_store/versions_list.h"

#include <gtest/gtest.h>

#include "instance_options.h"

using namespace skipvector;
using namespace internal;

TEST(VersionsListTest, ShouldntCopyValueIfNoBuffer) {
  auto list =
      internal::VersionsList<OptionsConstants<>::WithValueSize<5>>("value");
  auto status = list.Get(GenerateVersion(), nullptr);
  EXPECT_TRUE(status.Ok());
  EXPECT_TRUE(status.HasValue());
}

TEST(VersionsListTest, InsertShouldAddElement) {
  char buffer[6];
  auto list =
      internal::VersionsList<OptionsConstants<>::WithValueSize<6>>("value1");
  auto status1 = list.Insert("value2", nullptr);
  auto status2 = list.Get(GenerateVersion(), buffer);
  EXPECT_TRUE(status1.Ok());
  EXPECT_TRUE(status1.HasValue());
  EXPECT_TRUE(status2.Ok());
  EXPECT_TRUE(status2.HasValue());
  EXPECT_EQ(0, strncmp("value2", buffer, 5));
}

TEST(VersionsListTest, MultipleInsertsShouldAppendElements) {
  char buffer[6];
  auto list =
      internal::VersionsList<OptionsConstants<>::WithValueSize<6>>("value1");
  list.Insert("value2", nullptr);
  list.Insert("value3", nullptr);
  list.Get(GenerateVersion(), buffer);
  EXPECT_EQ(0, strncmp("value3", buffer, 5));
}

TEST(VersionsListTest, GetShouldConsiderVersion) {
  char buffer[6];
  auto list =
      internal::VersionsList<OptionsConstants<>::WithValueSize<6>>("value1");
  auto version = GenerateVersion();
  list.Insert("value2", nullptr);
  list.Get(version, buffer);
  EXPECT_EQ(0, strncmp("value1", buffer, 6));
}

TEST(VersionsListTest, DeleteShouldPlaceTombstone) {
  auto list =
      internal::VersionsList<OptionsConstants<>::WithValueSize<6>>("value1");
  list.Delete(nullptr);
  auto status = list.Get(GenerateVersion(), nullptr);
  EXPECT_TRUE(status.Ok());
  EXPECT_FALSE(status.HasValue());
}
