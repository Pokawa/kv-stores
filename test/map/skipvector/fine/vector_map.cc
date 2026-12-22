#include <gtest/gtest.h>
#include <optional>
#include "map/skipvector/fine/vector_map.h"

namespace map::skipvector::fine::test {

    class sorted_vector_map_test : public ::testing::Test {
    protected:
        sorted_vector_map<int, std::string, 4> map;

        void SetUp() override {
            // Initialize the map with some values
            map.put(10, "value1");
            map.put(20, "value2");
            map.put(30, "value3");
        }

        void TearDown() override {
            map.clear();
        }
    };

    TEST_F(sorted_vector_map_test, size) {
        EXPECT_EQ(map.size(), 3);
    }

    TEST_F(sorted_vector_map_test, contains) {
        EXPECT_TRUE(map.contains(10));
        EXPECT_TRUE(map.contains(20));
        EXPECT_TRUE(map.contains(30));
        EXPECT_FALSE(map.contains(40));
    }

    TEST_F(sorted_vector_map_test, clear) {
        map.clear();
        EXPECT_EQ(map.size(), 0);
    }

    TEST_F(sorted_vector_map_test, get) {
        EXPECT_EQ(map.get(10).value(), "value1");
        EXPECT_EQ(map.get(20).value(), "value2");
        EXPECT_EQ(map.get(30).value(), "value3");
        EXPECT_FALSE(map.get(40).has_value());
    }

    TEST_F(sorted_vector_map_test, get_closest) {
        EXPECT_THROW(map.get_closest(5), std::out_of_range);
        EXPECT_EQ(map.get_closest(15), "value1");
        EXPECT_EQ(map.get_closest(25), "value2");
        EXPECT_EQ(map.get_closest(35), "value3");
    }

    TEST_F(sorted_vector_map_test, put) {
        EXPECT_EQ(map.put(20, "new_value").value(), "value2"); // Existing key, value replaced
        EXPECT_EQ(map.put(40, "value4"), std::nullopt); // New key, value added
        EXPECT_TRUE(map.contains(40));
        EXPECT_EQ(map.size(), 4);
        EXPECT_THROW(map.put(50, "value5"), std::overflow_error);
    }

    TEST_F(sorted_vector_map_test, remove) {
        EXPECT_EQ(map.remove(20).value(), "value2");
        EXPECT_FALSE(map.contains(20));
        EXPECT_EQ(map.size(), 2);
        EXPECT_FALSE(map.remove(40).has_value()); // Key not found
    }

    TEST_F(sorted_vector_map_test, move_to) {
        decltype(map) other_map;
        map.move_to(other_map, 20);
        EXPECT_EQ(other_map.size(), 2);
        EXPECT_EQ(other_map.get(20).value(), "value2");
        EXPECT_EQ(map.size(), 1);
    }

    TEST_F(sorted_vector_map_test, move_to_all) {
        decltype(map) other_map;
        map.move_to(other_map);
        EXPECT_EQ(other_map.size(), 3);
        EXPECT_EQ(other_map.get(10).value(), "value1");
        EXPECT_EQ(map.size(), 0);
    }

    TEST_F(sorted_vector_map_test, get_minimal) {
        map.put(5, "value1");
        EXPECT_EQ(map.get_minimal(), 5);
        map.remove(5);
        EXPECT_EQ(map.get_minimal(), 10);
        map.remove(10);
        EXPECT_EQ(map.get_minimal(), 20);
        map.remove(20);
        EXPECT_EQ(map.get_minimal(), 30);
        map.remove(30);
        EXPECT_THROW(map.get_minimal(), std::out_of_range); // Map is empty
    }

    TEST_F(sorted_vector_map_test, get_maximal) {
        map.put(40, "value1");
        EXPECT_EQ(map.get_maximal(), 40);
        map.remove(40);
        EXPECT_EQ(map.get_maximal(), 30);
        map.remove(10);
        EXPECT_EQ(map.get_maximal(), 30);
        map.remove(30);
        EXPECT_EQ(map.get_maximal(), 20);
        map.remove(20);
        EXPECT_THROW(map.get_minimal(), std::out_of_range); // Map is empty
    }

    class unsorted_vector_map_test : public ::testing::Test {
    protected:
        unsorted_vector_map<int, std::string, 4> map;

        void SetUp() override {
            // Initialize the map with some values
            map.put(10, "value1");
            map.put(30, "value3");
            map.put(20, "value2");
        }

        void TearDown() override {
            map.clear();
        }
    };

    TEST_F(unsorted_vector_map_test, size) {
        EXPECT_EQ(map.size(), 3);
    }

    TEST_F(unsorted_vector_map_test, contains) {
        EXPECT_TRUE(map.contains(10));
        EXPECT_TRUE(map.contains(20));
        EXPECT_TRUE(map.contains(30));
        EXPECT_FALSE(map.contains(40));
    }

    TEST_F(unsorted_vector_map_test, clear) {
        map.clear();
        EXPECT_EQ(map.size(), 0);
    }

    TEST_F(unsorted_vector_map_test, get) {
        EXPECT_EQ(map.get(10).value(), "value1");
        EXPECT_EQ(map.get(20).value(), "value2");
        EXPECT_EQ(map.get(30).value(), "value3");
        EXPECT_FALSE(map.get(40).has_value());
    }

    TEST_F(unsorted_vector_map_test, get_closest) {
        EXPECT_THROW(map.get_closest(5), std::out_of_range);
        EXPECT_EQ(map.get_closest(15), "value1");
        EXPECT_EQ(map.get_closest(25), "value2");
        EXPECT_EQ(map.get_closest(35), "value3");
    }

    TEST_F(unsorted_vector_map_test, put) {
        EXPECT_EQ(map.put(20, "new_value").value(), "value2"); // Existing key, value replaced
        EXPECT_EQ(map.put(40, "value4"), std::nullopt); // New key, value added
        EXPECT_TRUE(map.contains(40));
        EXPECT_EQ(map.size(), 4);
        EXPECT_THROW(map.put(50, "value5"), std::overflow_error);
    }

    TEST_F(unsorted_vector_map_test, remove) {
        EXPECT_EQ(map.remove(20).value(), "value2");
        EXPECT_FALSE(map.contains(20));
        EXPECT_EQ(map.size(), 2);
        EXPECT_FALSE(map.remove(40).has_value()); // Key not found
    }

    TEST_F(unsorted_vector_map_test, move_to) {
        decltype(map) other_map;
        map.move_to(other_map, 20);
        EXPECT_EQ(other_map.size(), 2);
        EXPECT_EQ(other_map.get(20).value(), "value2");
        EXPECT_EQ(map.size(), 1);
    }

    TEST_F(unsorted_vector_map_test, move_to_all) {
        decltype(map) other_map;
        map.move_to(other_map);
        EXPECT_EQ(other_map.size(), 3);
        EXPECT_EQ(other_map.get(10).value(), "value1");
        EXPECT_EQ(map.size(), 0);
    }

    TEST_F(unsorted_vector_map_test, get_minimal) {
        map.put(5, "value1");
        EXPECT_EQ(map.get_minimal(), 5);
        map.remove(5);
        EXPECT_EQ(map.get_minimal(), 10);
        map.remove(10);
        EXPECT_EQ(map.get_minimal(), 20);
        map.remove(20);
        EXPECT_EQ(map.get_minimal(), 30);
        map.remove(30);
        EXPECT_THROW(map.get_minimal(), std::out_of_range); // Map is empty
    }

    TEST_F(unsorted_vector_map_test, get_maximal) {
        map.put(40, "value1");
        EXPECT_EQ(map.get_maximal(), 40);
        map.remove(40);
        EXPECT_EQ(map.get_maximal(), 30);
        map.remove(10);
        EXPECT_EQ(map.get_maximal(), 30);
        map.remove(30);
        EXPECT_EQ(map.get_maximal(), 20);
        map.remove(20);
        EXPECT_THROW(map.get_minimal(), std::out_of_range); // Map is empty
    }
}