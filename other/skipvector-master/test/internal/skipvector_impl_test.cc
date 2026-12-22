#include "internal/skipvector_impl.h"

#include <gtest/gtest.h>

#include "instance_options.h"

using namespace skipvector;
using namespace internal;

TEST(SkipVectorImplTest, ShouldCreanteInstance) {
  SkipVectorImpl<InstanceOptions<>> map;
}

TEST(SkipVectorImplTest, GetOnEmptyShouldntCrash) {
  SkipVectorImpl<InstanceOptions<>::WithKeySize<3>> map;
  char buffer[5];
  auto status = map.Get("key", buffer);
  EXPECT_TRUE(status.Ok());
  EXPECT_FALSE(status.HasValue());
}

TEST(SkipVectorImplTest, PutOnEmptyShouldntCrash) {
  SkipVectorImpl<InstanceOptions<>::WithKeySize<3>::WithValueSize<5>> map;
  char buffer[5];
  auto status = map.Put("key", "value", buffer);
  EXPECT_TRUE(status.Ok());
  EXPECT_FALSE(status.HasValue());
}

TEST(SkipVectorImplTest, DeleteOnEmptyShouldntCrash) {
  SkipVectorImpl<InstanceOptions<>::WithKeySize<3>> map;
  char buffer[5];
  auto status = map.Delete("key", buffer);
  EXPECT_TRUE(status.Ok());
  EXPECT_FALSE(status.HasValue());
}

TEST(SkipVectorImplTest, GetAfterSinglePutShouldReadValue) {
  auto* map = InstanceOptions<>::WithKeySize<4>::WithValueSize<6>::Build();
  char buffer[6];
  Status status;

  map->Put("key1", "value1");
  status = map->Get("key1", buffer);
  EXPECT_TRUE(status.Ok());
  EXPECT_TRUE(status.HasValue());
  EXPECT_EQ(0, std::memcmp(buffer, "value1", 6));
  delete map;
}

TEST(SkipVectorImplTest, GetAfterMultiplePutsShouldReadMostRecentValue) {
  auto* map = InstanceOptions<>::WithKeySize<4>::WithValueSize<6>::Build();
  char buffer1[6];
  char buffer2[6];
  Status status1, status2;

  map->Put("key2", "value1");
  status1 = map->Put("key2", "value2", buffer1);
  status2 = map->Get("key2", buffer2);
  EXPECT_TRUE(status1.Ok());
  EXPECT_TRUE(status1.HasValue());
  EXPECT_EQ(0, std::memcmp(buffer1, "value1", 6));
  EXPECT_TRUE(status2.Ok());
  EXPECT_TRUE(status2.HasValue());
  EXPECT_EQ(0, std::memcmp(buffer2, "value2", 6));
  delete map;
}

TEST(SkipVectorImplTest, GetAfterDeleteShouldntReadAnyValue) {
  auto* map = InstanceOptions<>::WithKeySize<4>::WithValueSize<6>::Build();
  char buffer1[6], buffer2[6];
  Status status1, status2;

  map->Put("key3", "value1");
  map->Put("key3", "value2");
  status1 = map->Delete("key3", buffer1);
  status2 = map->Get("key3", buffer2);
  EXPECT_TRUE(status1.Ok());
  EXPECT_TRUE(status1.HasValue());
  EXPECT_EQ(0, std::memcmp(buffer1, "value2", 6));
  EXPECT_TRUE(status2.Ok());
  EXPECT_FALSE(status2.HasValue());
  delete map;
}
TEST(SkipVectorImplTest, HardDeleteOnNonExisting) {
  auto* map = InstanceOptions<>::WithKeySize<4>::WithValueSize<6>::Build();
  Status status1;
  map->Put("key3", "value1");
  map->Put("key3", "value2");
  status1 = map->HardDelete("key3", 0);
  EXPECT_TRUE(status1.Ok());
  EXPECT_FALSE(status1.HasValue());
}

TEST(SkipVectorImplTest, HardDeleteOnEmptySkipvector) {
  auto* map = InstanceOptions<>::WithKeySize<4>::WithValueSize<6>::Build();
  Status status1;
  status1 = map->HardDelete("key3", 0);
  EXPECT_TRUE(status1.Ok());
  EXPECT_FALSE(status1.HasValue());
}

TEST(SkipVectorImplTest, HardDeleteOnNonDeleted) {
  auto* map = InstanceOptions<>::WithKeySize<4>::WithValueSize<6>::Build();
  Status status1;
  map->Put("key3", "value1");
  map->Delete("key3", nullptr);
  status1 = map->HardDelete("key3", 0);
  EXPECT_TRUE(status1.Ok());
  EXPECT_FALSE(status1.HasValue());
}

TEST(SkipVectorImplTest, HardDeleteOnSingleVersion) {
  auto* map = InstanceOptions<>::WithVersionsStore<
      internal::SingleVersion>::WithKeySize<4>::WithValueSize<6>::Build();
  Status status1;
  map->Put("key3", "value1");
  map->Put("key3", "value2");
  status1 = map->HardDelete("key3", 0);
  EXPECT_TRUE(status1.Ok());
  EXPECT_FALSE(status1.HasValue());
}

TEST(SkipVectorImplTest, YCSB) {
  SkipVectorImpl<InstanceOptions<>::WithKeySize<2>::WithValueSize<1>> map;
  char buffer1[1];
  map.Put("10", "a");
  map.Put("11", "a");
  map.Put("12", "a");
  map.Put("13", "a");
  map.Put("14", "a");
  map.Put("15", "a");
  map.Put("16", "a");
  map.Put("17", "a");
  map.Put("18", "a");
  map.Put("19", "a");

  map.Put("20", "a");
  map.Put("21", "a");
  map.Put("22", "a");
  map.Put("23", "a");
  map.Put("24", "a");
  map.Put("25", "a");
  map.Put("26", "a");
  map.Put("27", "a");
  map.Put("28", "a");
  map.Put("29", "a");

  map.Get("20", buffer1);
  map.Get("21", buffer1);
  map.Get("22", buffer1);
  map.Get("23", buffer1);

  map.Put("27", "a");
  map.Put("28", "a");
  map.Put("24", "a");
  map.Put("29", "a");
}

TEST(SkipVectorImplTest, ShouldBeAbleToCreateIteratorOfExistingSnapshot) {
  auto* map = InstanceOptions<>::WithKeySize<3>::WithValueSize<6>::Build();
  map->Put("key", "value1");
  auto version = map->TakeSnapshot();
  map->Put("key", "value2");

  auto* iterator = map->NewIterator(version);
  iterator->Seek("key");

  ASSERT_TRUE(iterator->Valid());
  ASSERT_EQ(0, std::memcmp(iterator->Value(), "value1", 6));

  delete iterator;
  delete map;
}
