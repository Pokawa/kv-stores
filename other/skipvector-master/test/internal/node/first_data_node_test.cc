#include "internal/node/first_data_node.h"

#include <gtest/gtest.h>

#include "instance_options.h"
#include "internal/garbage_collector.h"
#include "internal/random_generator.h"

using namespace skipvector;
using namespace internal;

GarbageCollector gc;
RandomGenerator rg{1, 0.5};

TEST(FirstDataNodeTest, ShouldCreateInstance) {
  FirstDataNode<InstanceOptions<>> node;
}

TEST(FirstDataNodeTest, GetShouldReturnFalse) {
  FirstDataNode<InstanceOptions<>::WithKeySize<4>::WithValueSize<8>> node;
  char buffer[8];
  auto status = node.Get("key1", 10, buffer);
  EXPECT_TRUE(status.Ok());
  EXPECT_FALSE(status.HasValue());
}

TEST(FirstDataNodeTest, InsertVersionShouldReturnFalse) {
  FirstDataNode<InstanceOptions<>::WithKeySize<4>::WithValueSize<5>> node;
  char buffer[5];
  auto status = node.InsertAnotherVersion("key1", "value", buffer, gc, rg);
  EXPECT_FALSE(status.Ok());
  EXPECT_FALSE(status.HasValue());
}

TEST(FirstDataNodeTest, InsertToNewNodeShouldCreateNextNode) {
  FirstDataNode<InstanceOptions<>::WithKeySize<4>::WithValueSize<5>> node;
  auto newNode = node.InsertToNewNode("key1", "value");
  EXPECT_TRUE(node.Next() == newNode);
}

TEST(FirstDataNodeTest, InsertToThisNodeShouldCreateNextNode) {
  FirstDataNode<InstanceOptions<>::WithKeySize<4>::WithValueSize<5>> node;
  auto newNode = node.InsertToThisNode("key1", "value");
  EXPECT_TRUE(node.Next() == newNode);
}

TEST(FirstDataNodeTest, DeleteShouldReturnFalse) {
  FirstDataNode<InstanceOptions<>::WithKeySize<4>::WithValueSize<5>> node;
  char buffer[5];
  auto status = node.Delete("key", buffer, gc, rg);
  EXPECT_TRUE(status.Ok());
  EXPECT_FALSE(status.HasValue());
}