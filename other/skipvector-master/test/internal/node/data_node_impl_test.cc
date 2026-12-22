#include "internal/node/data_node_impl.h"

#include <gtest/gtest.h>

#include "instance_options.h"
#include "internal/random_generator.h"

using namespace skipvector;
using namespace internal;

class DataNodeImplTest : public testing::Test {
 protected:
  void SetUp() override {
    Readers::RegisterThread();
    rg_ = new RandomGenerator(1, 0.5);
  }

  void TearDown() override { delete rg_; }

  GarbageCollector gc_;
  RandomGenerator* rg_;
};

TEST_F(DataNodeImplTest, ShouldCreateInstance) {
  DataNode* node =
      new DataNodeImpl<InstanceOptions<>::WithKeySize<4>::WithValueSize<5>>(
          "key1", "value", nullptr);
  EXPECT_NE(node, nullptr);
  delete node;
}

TEST_F(DataNodeImplTest, CompareKeyShouldWork) {
  DataNode* node =
      new DataNodeImpl<InstanceOptions<>::WithKeySize<4>::WithValueSize<5>>(
          "key2", "value", nullptr);

  int result = node->CompareMinimumKeyTo("key2");
  EXPECT_EQ(0, result);

  result = node->CompareMinimumKeyTo("key1");
  EXPECT_LT(0, result);

  result = node->CompareMinimumKeyTo("key3");
  EXPECT_GT(0, result);
  delete node;
}

TEST_F(DataNodeImplTest, GetExistingKeyShouldReturnTrue) {
  DataNode* node =
      new DataNodeImpl<InstanceOptions<>::WithKeySize<4>::WithValueSize<5>>(
          "key1", "value", nullptr);
  char buffer[5];
  auto status = node->Get("key1", GenerateVersion(), buffer);
  EXPECT_TRUE(status.Ok());
  EXPECT_TRUE(status.HasValue());
  delete node;
}

TEST_F(DataNodeImplTest, GetNonExistingKeyShouldReturnFalse) {
  DataNode* node =
      new DataNodeImpl<InstanceOptions<>::WithKeySize<4>::WithValueSize<5>>(
          "key1", "value", nullptr);
  char buffer[5];
  auto status = node->Get("key2", GenerateVersion(), buffer);
  EXPECT_TRUE(status.Ok());
  EXPECT_FALSE(status.HasValue());
  delete node;
}

TEST_F(DataNodeImplTest, InsertVersionToNonExistingKeyShouldReturnFalse) {
  DataNode* node =
      new DataNodeImpl<InstanceOptions<>::WithKeySize<4>::WithValueSize<6>>(
          "key1", "value1", nullptr);
  char buffer[6];
  auto status = node->InsertAnotherVersion("key2", "value2", buffer, gc_, *rg_);
  EXPECT_FALSE(status.Ok());
  EXPECT_FALSE(status.HasValue());
  delete node;
}

TEST_F(DataNodeImplTest, InsertToNewNodeShouldCreateNextNode) {
  DataNode* node =
      new DataNodeImpl<InstanceOptions<>::WithKeySize<4>::WithValueSize<6>>(
          "key1", "value1", nullptr);
  auto newNode = node->InsertToNewNode("key2", "value2");
  EXPECT_TRUE(node->Next() == newNode);
  delete node;
}

TEST_F(DataNodeImplTest, InsertToThisNodeShouldWork) {
  DataNode* node =
      new DataNodeImpl<InstanceOptions<>::WithKeySize<4>::WithValueSize<6>>(
          "key1", "value1", nullptr);
  auto newNode = node->InsertToThisNode("key2", "value2");
  EXPECT_TRUE(node == newNode);
  delete node;
}

TEST_F(DataNodeImplTest, InsertToNewNodeShouldAlwaysSplit) {
  auto* node1 = new DataNodeImpl<InstanceOptions<>::WithKeySize<
      4>::WithValueSize<6>::WithDataMaxVectorSize<4>>("key1", "value1");
  node1->InsertToThisNode("key3", "value3");
  auto* node2 = node1->InsertToNewNode("key2", "value2");
  EXPECT_EQ(node2, node1->Next());
  EXPECT_EQ(0, node1->CompareMinimumKeyTo("key1"));
  EXPECT_EQ(0, node2->CompareMinimumKeyTo("key2"));
  EXPECT_FALSE(node1->Get("key3", GenerateVersion(), nullptr).HasValue());
  EXPECT_TRUE(node2->Get("key3", GenerateVersion(), nullptr).HasValue());
  delete node1;
}

TEST_F(DataNodeImplTest, InsertToThisNodeShouldSplitIfNodeIsFull) {
  auto* node1 = new DataNodeImpl<InstanceOptions<>::WithKeySize<
      4>::WithValueSize<6>::WithDataMaxVectorSize<2>>("key1", "value1");
  node1->InsertToThisNode("key3", "value3");
  auto* node2 = node1->InsertToThisNode("key2", "value2");
  EXPECT_EQ(node2, node1->Next());
  EXPECT_EQ(0, node1->CompareMinimumKeyTo("key1"));
  EXPECT_EQ(0, node2->CompareMinimumKeyTo("key2"));
  EXPECT_FALSE(node1->Get("key3", GenerateVersion(), nullptr).HasValue());
  EXPECT_TRUE(node2->Get("key3", GenerateVersion(), nullptr).HasValue());
  delete node1;
}

TEST_F(DataNodeImplTest, DeleteExistingKeyShouldReturnTrue) {
  auto* node = new DataNodeImpl<InstanceOptions<>::WithKeySize<
      4>::WithValueSize<6>::WithDataMaxVectorSize<4>>("key1", "value1");
  node->InsertToThisNode("key2", "value2");
  node->InsertToThisNode("key3", "value3");
  char buffer[6];
  auto status = node->Delete("key2", buffer, gc_, *rg_);
  EXPECT_TRUE(status.Ok());
  EXPECT_TRUE(status.HasValue());
  delete node;
}

TEST_F(DataNodeImplTest, DeleteNonExistingKeyShouldReturnFalse) {
  auto* node = new DataNodeImpl<InstanceOptions<>::WithKeySize<
      4>::WithValueSize<6>::WithDataMaxVectorSize<4>>("key1", "value1");
  node->InsertToThisNode("key2", "value2");
  node->InsertToThisNode("key3", "value3");
  char buffer[6];
  auto status = node->Delete("key4", buffer, gc_, *rg_);
  EXPECT_TRUE(status.Ok());
  EXPECT_FALSE(status.HasValue());
  delete node;
}

TEST_F(DataNodeImplTest, OrphanShouldBeOrphan) {
  auto* node =
      new DataNodeImpl<InstanceOptions<>::WithKeySize<4>::WithValueSize<
          6>::WithDataMaxVectorSize<4>>("key1", "value1", nullptr, true);
  EXPECT_TRUE(node->IsOrphan());
  delete node;
}

TEST_F(DataNodeImplTest, DefaultNotOrphan) {
  auto* node = new DataNodeImpl<InstanceOptions<>::WithKeySize<
      4>::WithValueSize<6>::WithDataMaxVectorSize<4>>("key1", "value1");
  EXPECT_FALSE(node->IsOrphan());
  delete node;
}

TEST_F(DataNodeImplTest, Acquire) {
  auto* node = new DataNodeImpl<InstanceOptions<>::WithKeySize<
      4>::WithValueSize<6>::WithDataMaxVectorSize<4>>("key1", "value1");
  node->Acquire();
  node->Release();
  ASSERT_FALSE(node->IsLocked());
  delete node;
}