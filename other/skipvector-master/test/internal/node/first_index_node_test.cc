#include "internal/node/first_index_node.h"

#include <gtest/gtest.h>

#include "instance_options.h"

using namespace skipvector;
using namespace internal;
TEST(FirstIndexNodeTest, Constructor) {
  FirstIndexNode<InstanceOptions<>::WithKeySize<3>::WithIndexMaxVectorSize<3>>
      first_node(nullptr);
}

TEST(FirstIndexNodeTest, DownTest) {
  FirstIndexNode<InstanceOptions<>::WithKeySize<1>::WithIndexMaxVectorSize<3>>
      first_node(nullptr);
  ASSERT_EQ(first_node.Down("A"), nullptr);
}

TEST(FirstIndexNodeTest, Next) {
  auto first_node = new FirstIndexNode<
      InstanceOptions<>::WithKeySize<3>::WithIndexMaxVectorSize<3>>(nullptr);
  auto second_node = new FirstIndexNode<
      InstanceOptions<>::WithKeySize<3>::WithIndexMaxVectorSize<3>>(nullptr);

  first_node->Next(second_node);
  ASSERT_EQ(first_node->Next(), second_node);
  ASSERT_EQ(first_node->Next()->Next(), nullptr);

  delete first_node;
}

TEST(FirstIndexNodeTest, InsertToNewNode) {
  FirstIndexNode<InstanceOptions<>::WithKeySize<1>::WithIndexMaxVectorSize<3>>
      first_node(nullptr);
  first_node.InsertToNewNode("a", nullptr);
}

TEST(FirstIndexNodeTest, InsertToThisNode) {
  FirstIndexNode<InstanceOptions<>::WithKeySize<1>::WithIndexMaxVectorSize<3>>
      first_node(nullptr);
  first_node.InsertToThisNode("a", nullptr);
}