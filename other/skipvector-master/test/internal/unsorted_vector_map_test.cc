#include "internal/unsorted_vector_map.h"

#include <gtest/gtest.h>

#include "instance_options.h"
#include "internal/versions_store/versions_list.h"

using namespace skipvector;
using namespace internal;

TEST(UnsortedVectorMapTest, Instance) {
  using options = InstanceOptions<>::WithKeySize<3>::WithValueSize<5>;
  auto list = internal::VersionsList<options::Constants>("value");
  auto map = UnsortedVectorMap<options, 5>("key", &list);
  EXPECT_NE(&map, nullptr);
}

TEST(UnsortedVectorMapTest, SizeCheck) {
  using options = InstanceOptions<>::WithKeySize<4>::WithValueSize<5>;
  auto list = internal::VersionsList<options::Constants>("value");
  auto map = UnsortedVectorMap<options, 5>("key1", &list);
  ASSERT_EQ(1, map.Size());
  map.Insert("key2", &list);
  ASSERT_EQ(2, map.Size());
  map.Insert("key3", &list);
  map.Remove("key3");
  ASSERT_EQ(2, map.Size());
}

TEST(UnsortedVectorMapTest, MinKeyTest) {
  constexpr std::size_t kKeySize = 3;
  using options = InstanceOptions<>::WithKeySize<kKeySize>::WithValueSize<5>;
  auto list = internal::VersionsList<options::Constants>("value");
  char key[kKeySize] = {0};
  key[0] = 'a';
  auto map = UnsortedVectorMap<options, 5>(key, &list);
  ASSERT_EQ(memcmp(map.MinimumKey(), key, kKeySize), 0);
}

TEST(UnsortedVectorMapTest, GetEqualTest) {
  using options = InstanceOptions<>::WithKeySize<1>::WithValueSize<5>;
  auto list = internal::VersionsList<options::Constants>("value");
  internal::VersionsList<options::Constants>* versions;
  internal::VersionsList<options::Constants>* versions1 = &list;
  auto map = UnsortedVectorMap<options, 5>("a", &list);
  versions = map.GetEqual("b");
  ASSERT_FALSE(versions != nullptr);
  versions = map.GetEqual("a");
  ASSERT_EQ(versions, versions1);
}

TEST(UnsortedVectorMapTest, GetEqualTest_2) {
  constexpr std::size_t kKeySize = 3;
  using options = InstanceOptions<>::WithKeySize<kKeySize>::WithValueSize<6>;
  auto list1 = internal::VersionsList<options::Constants>("value1");
  auto list2 = internal::VersionsList<options::Constants>("value2");
  auto list3 = internal::VersionsList<options::Constants>("value3");
  auto* p = &list2;
  char key[kKeySize] = {0};
  key[0] = 'a';
  char key2[kKeySize] = {0};
  key2[0] = 'b';
  char key3[kKeySize] = {0};
  key3[0] = 'c';
  auto map = UnsortedVectorMap<options, 5>(key, &list1);
  map.Insert(key2, &list2);
  map.Insert(key3, &list3);
  // OK if we keep versions in another structure
  ASSERT_EQ(map.GetEqual(key2), p);
}

TEST(UnsortedVectorMapTest, MoveElementsSizeCheck) {
  constexpr std::size_t kKeySize = 3;
  using options = InstanceOptions<>::WithKeySize<kKeySize>::WithValueSize<6>;
  auto list = internal::VersionsList<options::Constants>("value1");
  auto map = UnsortedVectorMap<options, 5>("a__", &list);
  map.Insert("b__", &list);
  map.Insert("c__", &list);
  auto map_1 = UnsortedVectorMap<options, 5>("a1_", &list);
  ASSERT_EQ(map_1.Size(), 1);
  ASSERT_EQ(map.Size(), 3);
  map.MoveElements("a__", map_1);
  ASSERT_EQ(map_1.Size(), 3);
  ASSERT_EQ(map.Size(), 1);
}

TEST(UnsortedVectorMapTest, MoveElementsMinimumCheck) {
  constexpr std::size_t kKeySize = 1;
  using options = InstanceOptions<>::WithKeySize<kKeySize>::WithValueSize<6>;
  auto list = internal::VersionsList<options::Constants>("value1");
  char key[kKeySize];
  key[0] = 'a';
  auto map = UnsortedVectorMap<options, 5>(key, &list);
  map.Insert("c", &list);
  map.Insert("d", &list);
  auto map_1 = UnsortedVectorMap<options, 5>("b", &list);
  ASSERT_EQ(map_1.Size(), 1);
  ASSERT_EQ(map.Size(), 3);
  map.MoveElements(key, map_1);
  ASSERT_EQ(map_1.Size(), 3);
  ASSERT_EQ(map.Size(), 1);
  ASSERT_EQ(memcmp(map.MinimumKey(), key, kKeySize), 0);
}

TEST(UnsortedVectorMapTest, IteratorShouldIterate) {
  constexpr std::size_t kKeySize = 1;
  using options = InstanceOptions<>::WithKeySize<kKeySize>::WithValueSize<6>;
  auto list1 = internal::VersionsList<options::Constants>("value1");
  auto list2 = internal::VersionsList<options::Constants>("value2");
  constexpr std::size_t kMaxSize = 8;
  const char* keys[] = {"a", "b", "c", "d"};
  internal::VersionsList<options::Constants>* values[] = {
      &list1, &list2, &list1, &list2};
  auto map = UnsortedVectorMap<options, kMaxSize>(keys[0], values[0]);
  for (std::size_t i = 1; i < 4; ++i) {
    map.Insert(keys[i], values[i]);
  }
  std::size_t index = 0;
  for (auto entry : map) {
    EXPECT_LT(index, 4);
    EXPECT_EQ(0, std::memcmp(entry.key, keys[index], kKeySize));
    EXPECT_EQ(entry.value, values[index]);
    ++index;
  }
  EXPECT_EQ(index, 4);
}

TEST(UnsortedVectorMapTest, IteratorShouldIterateOverEmptySlots) {
  constexpr std::size_t kKeySize = 1;
  using options = InstanceOptions<>::WithKeySize<kKeySize>::WithValueSize<6>;
  auto list1 = internal::VersionsList<options::Constants>("value1");
  auto list2 = internal::VersionsList<options::Constants>("value2");
  constexpr std::size_t kMaxSize = 8;
  const char* keys[] = {"a", "b", "c", "d"};
  internal::VersionsList<options::Constants>* values[] = {
      &list1, &list2, &list1, &list2};
  auto map = UnsortedVectorMap<options, kMaxSize>(keys[0], values[0]);
  for (std::size_t i = 1; i < 4; ++i) {
    map.Insert(keys[i], values[i]);
  }
  map.Remove(keys[1]);
  map.Remove(keys[2]);
  int indices_left[] = {0, 3};
  std::size_t index = 0;
  for (auto entry : map) {
    EXPECT_LT(index, 2);
    EXPECT_EQ(0, std::memcmp(entry.key, keys[indices_left[index]], kKeySize));
    EXPECT_EQ(entry.value, values[index]);
    ++index;
  }
  EXPECT_EQ(index, 2);
}

TEST(UnsortedVectorMapTest, MoveElementsShouldMoveElementsGreaterThanKey) {
  using options = InstanceOptions<>::WithKeySize<4>::WithValueSize<6>;
  auto list1 = internal::VersionsList<options::Constants>("value1");
  const char* entries_keys[] = {"key8", "key1", "key5", "key3", "key7", "key2"};
  const char* lhs_entries_keys[] = {"key0", "key1", "key3", "key2"};
  const char* rhs_entries_keys[] = {"key4", "key8", "key5", "key7"};

  auto* map1 = new UnsortedVectorMap<options, 10>("key0", &list1);

  for (int i = 0; i < 6; ++i) {
    map1->Insert(entries_keys[i], &list1);
  }
  auto* map2 = new UnsortedVectorMap<options, 10>("key4", &list1);
  map1->MoveElements("key4", *map2);

  int index = 0;
  for (auto entry : *map1) {
    EXPECT_EQ(0, std::memcmp(lhs_entries_keys[index], entry.key, 4));
    EXPECT_EQ(&list1, entry.value);
    ++index;
  }
  EXPECT_EQ(index, 4);

  index = 0;
  for (auto entry : *map2) {
    EXPECT_EQ(0, std::memcmp(rhs_entries_keys[index], entry.key, 4));
    EXPECT_EQ(&list1, entry.value);
    ++index;
  }
  EXPECT_EQ(index, 4);

  delete map1;
  delete map2;
}

TEST(UnsortedVectorMapTest, ShouldRemoveEntriesWithEmptyVersionsList) {
  using options = InstanceOptions<>::WithKeySize<4>::WithValueSize<6>;
  auto list1 = internal::VersionsList<options::Constants>("value1");
  const char* entries[] = {
      "key1", "key2", "key3", "key4", "key5", "key6", "key7"};
  int indices[] = {0, 4, 5};
  UnsortedVectorMap<options, 10> map(entries[0], &list1);
  for (int i = 1; i < 7; ++i) {
    map.Insert(entries[i], &list1);
  }
  map.Remove(entries[1]);
  map.Remove(entries[2]);
  map.Remove(entries[3]);
  map.Remove(entries[6]);
  int i = 0;
  for (auto entry : map) {
    EXPECT_EQ(0, std::memcmp(entry.key, entries[indices[i]], 4));
    EXPECT_EQ(entry.value, &list1);
    ++i;
  }
  EXPECT_EQ(i, 3);
}
