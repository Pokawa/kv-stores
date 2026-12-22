#include "skipvector_runtime_factory.h"

#include <gtest/gtest.h>

using namespace skipvector;

TEST(SkipVectorRuntimeFactoryTest, ShouldReturnNullptrIfInstanceNotDefined) {
  auto* map = SkipVectorRuntimeFactory().Create(0, 0);

  EXPECT_EQ(nullptr, map);
  delete map;
}

TEST(SkipVectorRuntimeFactoryTest, ShouldReturnInstanceIfDefined) {
  auto* map = SkipVectorRuntimeFactory().Create(8, 16);

  EXPECT_NE(nullptr, map);
  delete map;
}

TEST(SkipVectorRuntimeFactoryTest, ShouldAllowRegistrationOfCustomInstances) {
  SkipVectorRuntimeFactory factory;
  factory.Register<13, 42>();
  auto* map = factory.Create(13, 42);

  EXPECT_NE(nullptr, map);
  delete map;
}

TEST(SkipVectorRuntimeFactoryTest, ShouldCreateMultipleInstances) {
  SkipVectorRuntimeFactory factory;
  auto* map1 = factory.Create(8, 16);
  auto* map2 = factory.Create(8, 16);

  EXPECT_NE(nullptr, map1);
  EXPECT_NE(nullptr, map2);
  EXPECT_NE(map1, map2);
  delete map1;
  delete map2;
}

TEST(SkipVectorRuntimeFactoryTest, ShouldConsiderVersionsStoreParameter) {
  SkipVectorRuntimeFactory factory;
  auto* map1 = factory.Create<VersionsList>(8, 16);
  auto* map2 = factory.Create<SingleVersion>(8, 16);
  factory.Register<8, 16, SingleVersion>();
  auto* map3 = factory.Create<SingleVersion>(8, 16);

  ASSERT_NE(map1, nullptr);
  ASSERT_EQ(map2, nullptr);
  ASSERT_NE(map3, nullptr);
}

template <class Constants>
class TestVersionsStore : public internal::Deletable {
 public:
  TestVersionsStore(const char*) {}
  Status Get(VersionNumber, char*) const { return {}; }
  Status Insert(const char*, char*) { return {}; }
  Status Delete(char*) { return {}; }
  Status HardDelete(VersionNumber, internal::GarbageCollector&) { return {}; }
  void CollectGarbage(internal::GarbageCollector&) {}
  bool IsEmpty() const { return true; }
};

TEST(SkipVectorRuntimeFactoryTest, ShouldAllowCustomVersionsStore) {
  SkipVectorRuntimeFactory factory;
  factory.Register<8, 16, TestVersionsStore>();
  auto* map = factory.Create<TestVersionsStore>(8, 16);

  ASSERT_NE(map, nullptr);
}