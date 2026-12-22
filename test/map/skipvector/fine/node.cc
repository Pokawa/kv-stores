#include <gtest/gtest.h>
#include <optional>
#include "map/skipvector/fine/node.h"
#include "map/skipvector/fine/vector_map.h"

namespace map::skipvector::fine::test {

    class node_test : public ::testing::Test {
    protected:
        typedef node<int, std::string, 10, unsorted_vector_map> node_t;
        std::unique_ptr<node_t> curr_node;

        void populate() {
            curr_node->insert_here(10, "One");
            curr_node->insert_here(20, "Two");
            curr_node->insert_here(30, "Three");
            curr_node->insert_here(40, "Four");
            curr_node->insert_here(50, "Five");
        }

        void fill() {
            curr_node->insert_here(10, "One");
            curr_node->insert_here(20, "Two");
            curr_node->insert_here(30, "Three");
            curr_node->insert_here(40, "Four");
            curr_node->insert_here(50, "Five");
            curr_node->insert_here(60, "Six");
            curr_node->insert_here(70, "Seven");
            curr_node->insert_here(80, "Eight");
            curr_node->insert_here(90, "Nine");
            curr_node->insert_here(100, "Ten");
        }

        void SetUp() override {
            curr_node = std::make_unique<node_t>();
        }
    };

    TEST_F(node_test, is_empty) {
        EXPECT_TRUE(curr_node->is_empty());
    }

    TEST_F(node_test, contains) {
        EXPECT_FALSE(curr_node->contains(10));
        EXPECT_EQ(curr_node->insert_here(10, "One"), std::nullopt);
        EXPECT_TRUE(curr_node->contains(10));
    }

    TEST_F(node_test, can_insert) {
        EXPECT_TRUE(curr_node->can_insert(10));
        fill();
        EXPECT_TRUE(curr_node->can_insert(10));
        EXPECT_FALSE(curr_node->can_insert(110));
    }

    TEST_F(node_test, minimal_is_equal) {
        populate();
        EXPECT_TRUE(curr_node->minimal_is_equal(10));
        curr_node->remove(10);
        EXPECT_TRUE(curr_node->minimal_is_equal(20));
        curr_node->insert_here(5, "Five");
        EXPECT_TRUE(curr_node->minimal_is_equal(5));
    }

    TEST_F(node_test, minimal_is_bigger) {
        populate();
        EXPECT_FALSE(curr_node->minimal_is_bigger(10));
        curr_node->remove(10);
        EXPECT_TRUE(curr_node->minimal_is_bigger(10));
    }

    TEST_F(node_test, maximal_is_smaller) {
        populate();
        EXPECT_FALSE(curr_node->maximal_is_smaller(45));
        curr_node->remove(50);
        EXPECT_TRUE(curr_node->maximal_is_smaller(45));
    }

    TEST_F(node_test, insert) {
        EXPECT_TRUE(curr_node->is_empty());
        EXPECT_EQ(curr_node->insert_here(10, "One"), std::nullopt);
        EXPECT_FALSE(curr_node->is_empty());
        EXPECT_EQ(curr_node->read(10).value(), "One");
    }

    TEST_F(node_test, update) {
        EXPECT_EQ(curr_node->insert_here(10, "One"), std::nullopt);
        EXPECT_EQ(curr_node->update(10, "New One").value(), "One");
        EXPECT_EQ(curr_node->read(10).value(), "New One");
    }

    TEST_F(node_test, remove) {
        EXPECT_EQ(curr_node->insert_here(10, "One"), std::nullopt);
        EXPECT_EQ(curr_node->remove(10).value(), "One");
        EXPECT_TRUE(curr_node->is_empty());
        EXPECT_FALSE(curr_node->contains(10));
    }

    TEST_F(node_test, read) {
        populate();
        EXPECT_FALSE(curr_node->is_empty());
        EXPECT_EQ(curr_node->read(10).value(), "One");
        EXPECT_EQ(curr_node->read(20).value(), "Two");
        EXPECT_EQ(curr_node->read(30).value(), "Three");
        EXPECT_EQ(curr_node->read(40).value(), "Four");
        EXPECT_EQ(curr_node->read(50).value(), "Five");
    }

    TEST_F(node_test, insert_overflow) {
        fill();
        EXPECT_EQ(curr_node->insert_here(85, "Value"), std::nullopt);
        auto next = curr_node->get_next();
        EXPECT_NE(next, nullptr);
        EXPECT_TRUE(next->is_orphan());
        EXPECT_TRUE(next->contains(85));
        EXPECT_TRUE(next->contains(90));
        EXPECT_TRUE(next->contains(100));
    }

    TEST_F(node_test, get_closest) {
        EXPECT_THROW(curr_node->get_closest(10), std::out_of_range);
        populate();
        EXPECT_THROW(curr_node->get_closest(0), std::out_of_range);
        EXPECT_EQ(curr_node->get_closest(20), "Two");
        EXPECT_EQ(curr_node->get_closest(30), "Three");
        EXPECT_EQ(curr_node->get_closest(60), "Five");
    }

    TEST_F(node_test, can_merge) {
        populate();
        node_t other_node{false};

        // under 66% together
        other_node.insert_here(60, "Six");
        EXPECT_TRUE(curr_node->can_merge(&other_node));

        // over 66%
        other_node.insert_here(70, "Seven");
        EXPECT_FALSE(curr_node->can_merge(&other_node));
    }

    TEST_F(node_test, merge) {
        populate();

        // Create a new curr_node and insert values
        node_t other_node{true};
        other_node.insert_here(60, "Six");
        other_node.insert_here(70, "Seven");

        curr_node->merge(&other_node);

        EXPECT_TRUE(curr_node->contains(60));
        EXPECT_TRUE(curr_node->contains(70));
        EXPECT_EQ(curr_node->get_next(), other_node.get_next());
    }
}
