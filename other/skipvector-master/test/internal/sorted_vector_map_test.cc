#include "internal/sorted_vector_map.h"

#include <gtest/gtest.h>

#include "instance_options.h"
#include "internal/node/index_node_impl.h"

using namespace skipvector;
using namespace internal;

TEST(SortedVectorMapTest, Instance) {
  auto* node = new IndexNodeImpl<
      InstanceOptions<>::WithKeySize<3>::WithIndexMaxVectorSize<3>>(
      "abc", nullptr, nullptr);
  auto map = SortedVectorMap<InstanceOptions<>::WithKeySize<3>, 5>("key", node);
  EXPECT_NE(&map, nullptr);
}

TEST(SortedVectorMapTest, SizeCheck) {
  auto* first_node = new IndexNodeImpl<
      InstanceOptions<>::WithKeySize<4>::WithIndexMaxVectorSize<3>>(
      "abc1", nullptr, nullptr);
  auto* second_node = new IndexNodeImpl<
      InstanceOptions<>::WithKeySize<4>::WithIndexMaxVectorSize<3>>(
      "abc2", nullptr, nullptr);
  auto map =
      SortedVectorMap<InstanceOptions<>::WithKeySize<4>, 5>("key1", first_node);
  ASSERT_EQ(1, map.Size());
  map.InsertToSorted("key2", second_node);
  ASSERT_EQ(2, map.Size());
}

TEST(SortedVectorMapTest, MinKeyTest) {
  auto* node = new IndexNodeImpl<
      InstanceOptions<>::WithKeySize<3>::WithIndexMaxVectorSize<3>>(
      "abc", nullptr, nullptr);
  const std::size_t kKeySize = 3;
  char key[kKeySize] = {0};
  key[0] = 'a';
  auto map =
      SortedVectorMap<InstanceOptions<>::WithKeySize<kKeySize>, 5>(key, node);
  ASSERT_EQ(memcmp(map.MinimumKey(), key, kKeySize), 0);
}

TEST(SortedVectorMapTest, GetEqualTest) {
  auto* node = new IndexNodeImpl<
      InstanceOptions<>::WithKeySize<3>::WithIndexMaxVectorSize<3>>(
      "abc", nullptr, nullptr);
  Node* p;
  Node* p1 = node;
  auto map = SortedVectorMap<InstanceOptions<>::WithKeySize<1>, 5>("a", node);
  p = map.GetEqual("b");
  ASSERT_FALSE(p != nullptr);
  p = map.GetEqual("a");
  ASSERT_EQ(p, p1);
}

TEST(SortedVectorMapTest, GetEqualTest_2) {
  auto* first_node = new IndexNodeImpl<
      InstanceOptions<>::WithKeySize<3>::WithIndexMaxVectorSize<3>>(
      "abc", nullptr, nullptr);
  auto* second_node = new IndexNodeImpl<
      InstanceOptions<>::WithKeySize<3>::WithIndexMaxVectorSize<3>>(
      "bcd", nullptr, nullptr);
  auto* third_node = new IndexNodeImpl<
      InstanceOptions<>::WithKeySize<3>::WithIndexMaxVectorSize<3>>(
      "cde", nullptr, nullptr);
  Node* p = second_node;
  const std::size_t kKeySize = 3;
  char key[kKeySize] = {0};
  key[0] = 'a';
  char key2[kKeySize] = {0};
  key2[0] = 'b';
  char key3[kKeySize] = {0};
  key3[0] = 'c';
  auto map = SortedVectorMap<InstanceOptions<>::WithKeySize<kKeySize>, 5>(
      key, first_node);
  map.InsertToSorted(key2, second_node);
  map.InsertToSorted(key3, third_node);
  // OK if we keep versions in another structure
  ASSERT_EQ(map.GetEqual(key2), p);
}

TEST(SortedVectorMapTest, MoveElementsSizeCheck) {
  auto* node = new IndexNodeImpl<
      InstanceOptions<>::WithKeySize<3>::WithIndexMaxVectorSize<3>>(
      "abc", nullptr, nullptr);
  const std::size_t kKeySize = 3;
  auto map =
      SortedVectorMap<InstanceOptions<>::WithKeySize<kKeySize>, 5>("a__", node);
  map.InsertToSorted("b__", node);
  map.InsertToSorted("c__", node);
  auto map_1 =
      SortedVectorMap<InstanceOptions<>::WithKeySize<kKeySize>, 5>("a1_", node);
  ASSERT_EQ(map_1.Size(), 1);
  ASSERT_EQ(map.Size(), 3);
  map.MoveElements("a__", map_1);
  ASSERT_EQ(map_1.Size(), 3);
  ASSERT_EQ(map.Size(), 1);
}

TEST(SortedVectorMapTest, MoveElementsMinimumCheck) {
  auto* node = new IndexNodeImpl<
      InstanceOptions<>::WithKeySize<3>::WithIndexMaxVectorSize<3>>(
      "abc", nullptr, nullptr);
  const std::size_t kKeySize = 1;
  char key[kKeySize];
  key[0] = 'a';
  auto map = SortedVectorMap<InstanceOptions<>::WithKeySize<1>, 5>(key, node);
  map.InsertToSorted("c", node);
  map.InsertToSorted("d", node);
  auto map_1 = SortedVectorMap<InstanceOptions<>::WithKeySize<1>, 5>("b", node);
  ASSERT_EQ(map_1.Size(), 1);
  ASSERT_EQ(map.Size(), 3);
  map.MoveElements(key, map_1);
  ASSERT_EQ(map_1.Size(), 3);
  ASSERT_EQ(map.Size(), 1);
  ASSERT_EQ(memcmp(map.MinimumKey(), key, kKeySize), 0);
}

TEST(SortedVectorMapTest, IteratorShouldIterate) {
  auto* node = new IndexNodeImpl<
      InstanceOptions<>::WithKeySize<3>::WithIndexMaxVectorSize<3>>(
      "abc", nullptr, nullptr);
  constexpr std::size_t kKeySize = 1;
  constexpr std::size_t kMaxSize = 8;
  const char* keys[] = {"a", "b", "c", "d"};
  Node* values[] = {node, node, node, node};
  auto map =
      SortedVectorMap<InstanceOptions<>::WithKeySize<kKeySize>, kMaxSize>(
          keys[0], values[0]);
  for (std::size_t i = 1; i < 4; ++i) {
    map.InsertToSorted(keys[i], values[i]);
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

TEST(SortedVectorMapTest, MoveElementsShouldMoveElementsGreaterThanKey) {
  auto* node = new IndexNodeImpl<
      InstanceOptions<>::WithKeySize<3>::WithIndexMaxVectorSize<3>>(
      "abc", nullptr, nullptr);
  const char* entries_keys[] = {"key8", "key1", "key5", "key3", "key7", "key2"};
  const char* lhs_entries_keys[] = {"key0", "key1", "key2", "key3"};
  const char* rhs_entries_keys[] = {"key4", "key5", "key7", "key8"};

  auto* map1 =
      new SortedVectorMap<InstanceOptions<>::WithKeySize<4>, 10>("key0", node);

  for (int i = 0; i < 6; ++i) {
    map1->InsertToSorted(entries_keys[i], node);
  }
  auto* map2 =
      new SortedVectorMap<InstanceOptions<>::WithKeySize<4>, 10>("key4", node);
  map1->MoveElements("key4", *map2);

  int index = 0;
  for (auto entry : *map1) {
    EXPECT_EQ(0, std::memcmp(lhs_entries_keys[index], entry.key, 4));
    EXPECT_EQ(node, entry.value);
    ++index;
  }
  EXPECT_EQ(index, 4);

  index = 0;
  for (auto entry : *map2) {
    EXPECT_EQ(0, std::memcmp(rhs_entries_keys[index], entry.key, 4));
    EXPECT_EQ(node, entry.value);
    ++index;
  }
  EXPECT_EQ(index, 4);

  delete map1;
  delete map2;
  delete node;
}

TEST(SortedVectorMapTest, ShouldRemoveEntriesWithEmptyVersionsList) {
  auto* node = new IndexNodeImpl<
      InstanceOptions<>::WithKeySize<3>::WithIndexMaxVectorSize<3>>(
      "abc", nullptr, nullptr);
  const char* entries[] = {
      "key1", "key2", "key3", "key4", "key5", "key6", "key7"};
  bool remove_mask[] = {false, true, true, true, false, false, true};
  int indices[] = {0, 4, 5};
  SortedVectorMap<InstanceOptions<>::WithKeySize<4>, 10> map(entries[0], node);
  for (int i = 1; i < 7; ++i) {
    map.InsertToSorted(entries[i], node);
  }
  map.RemoveEntries(remove_mask);

  int i = 0;
  for (auto entry : map) {
    EXPECT_EQ(0, std::memcmp(entry.key, entries[indices[i]], 4));
    EXPECT_EQ(entry.value, node);
    ++i;
  }
  EXPECT_EQ(i, 3);
}

TEST(SortedVectorMapTest, InsertToSortedShouldKeepNodeSorted) {
  auto* node = new IndexNodeImpl<
      InstanceOptions<>::WithKeySize<3>::WithIndexMaxVectorSize<3>>(
      "abc", nullptr, nullptr);
  const char* entries[] = {"key1", "key2", "key3", "key4", "key5", "key6"};
  int insert_index = 3;
  SortedVectorMap<InstanceOptions<>::WithKeySize<4>, 10> map(entries[0], node);
  for (int i = 1; i < 6; ++i) {
    if (i == insert_index) {
      continue;
    }
    map.InsertToSorted(entries[i], node);
  }

  map.InsertToSorted(entries[insert_index], node);

  int i = 0;
  for (auto entry : map) {
    EXPECT_EQ(0, std::memcmp(entry.key, entries[i], 4)) << "Key " << i;
    EXPECT_EQ(entry.value, node) << "Value " << i;
    ++i;
  }
  EXPECT_EQ(i, 6);
}
