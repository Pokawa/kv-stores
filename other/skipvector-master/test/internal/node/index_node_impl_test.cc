#include "internal/node/index_node_impl.h"

#include <gtest/gtest.h>

#include "instance_options.h"

using namespace skipvector;
using namespace internal;

TEST(IndexNodeImplTest, Constructor) {
  IndexNodeImpl<InstanceOptions<>::WithKeySize<1>::WithIndexMaxVectorSize<3>>
      data_node("a", nullptr, nullptr);
}

TEST(IndexNodeImplTest, DownNext) {
  auto* first_node = new IndexNodeImpl<
      InstanceOptions<>::WithKeySize<1>::WithIndexMaxVectorSize<3>>(
      "b", nullptr, nullptr);
  auto* second_node = new IndexNodeImpl<
      InstanceOptions<>::WithKeySize<1>::WithIndexMaxVectorSize<3>>(
      "a", nullptr, nullptr);
  auto* third_node = new IndexNodeImpl<
      InstanceOptions<>::WithKeySize<1>::WithIndexMaxVectorSize<3>>(
      "a", second_node, first_node);

  ASSERT_EQ(third_node->Down("a"), second_node);
  ASSERT_EQ(third_node->Next(), first_node);
  delete second_node;
  delete third_node;
}

TEST(IndexNodeImplTest, CompareMinimumKeyTo) {
  IndexNodeImpl<InstanceOptions<>::WithKeySize<1>::WithIndexMaxVectorSize<3>>
      first_node("b", nullptr, nullptr);
  ASSERT_EQ(first_node.CompareMinimumKeyTo("b"), 0);
  ASSERT_NE(first_node.CompareMinimumKeyTo("a"), 0);
}

TEST(IndexNodeImplTest, InsertToThisNode) {
  IndexNodeImpl<InstanceOptions<>::WithKeySize<1>::WithIndexMaxVectorSize<3>>
      first_node("b", nullptr, nullptr);
  first_node.InsertToThisNode("c", nullptr);
}

TEST(IndexNodeImplTest, InsertToNewNode) {
  IndexNodeImpl<InstanceOptions<>::WithKeySize<1>::WithIndexMaxVectorSize<3>>
      first_node("b", nullptr, nullptr);
  auto* second_node = first_node.InsertToNewNode("c", nullptr);
  ASSERT_EQ(first_node.Next(), second_node);
}

TEST(IndexNodeImplTest, InsertToNewNodeShouldAlwaysSplit) {
  auto* node1 = new IndexNodeImpl<
      InstanceOptions<>::WithKeySize<4>::WithIndexMaxVectorSize<4>>(
      "key1", nullptr);
  node1->InsertToThisNode("key3", nullptr);
  auto* node2 = node1->InsertToNewNode("key2", nullptr);
  EXPECT_EQ(node2, node1->Next());
  EXPECT_EQ(0, node1->CompareMinimumKeyTo("key1"));
  EXPECT_EQ(0, node2->CompareMinimumKeyTo("key2"));
}

TEST(IndexNodeImplTest, InsertToThisNodeShouldSplitIfNodeIsFull) {
  auto* node1 = new IndexNodeImpl<
      InstanceOptions<>::WithKeySize<4>::WithIndexMaxVectorSize<2>>(
      "key1", nullptr);
  node1->InsertToThisNode("key3", nullptr);
  auto* node2 = node1->InsertToThisNode("key2", nullptr);
  EXPECT_EQ(node2, node1->Next());
  EXPECT_EQ(0, node1->CompareMinimumKeyTo("key1"));
  EXPECT_EQ(0, node2->CompareMinimumKeyTo("key2"));
}

TEST(DataNodeImplSequenceLockTest, OrphanShouldBeOrphan) {
  auto* node = new IndexNodeImpl<
      InstanceOptions<>::WithKeySize<4>::WithIndexMaxVectorSize<2>>(
      "key1", nullptr, nullptr, true);
  EXPECT_TRUE(node->IsOrphan());
}

TEST(DataNodeImplSequenceLockTest, DefaultNotOrphan) {
  auto* node = new IndexNodeImpl<
      InstanceOptions<>::WithKeySize<4>::WithIndexMaxVectorSize<2>>(
      "key1", nullptr);
  EXPECT_FALSE(node->IsOrphan());
}

TEST(DataNodeImplSequenceLockTest, Acquire) {
  auto* node = new IndexNodeImpl<
      InstanceOptions<>::WithKeySize<4>::WithIndexMaxVectorSize<2>>(
      "key1", nullptr);
  node->Acquire();
  node->Release();
  ASSERT_FALSE(node->IsLocked());
}

TEST(DataNodeImplSequenceLockTest, SequenceVerify) {
  auto* node = new IndexNodeImpl<
      InstanceOptions<>::WithKeySize<4>::WithIndexMaxVectorSize<2>>(
      "key1", nullptr);
  auto sequenceNumber = node->SequenceNumber();
  ASSERT_TRUE(node->Verify(sequenceNumber));
}