#include <gtest/gtest.h>
#include "map/skipvector/fine/sequence_lock.h"

namespace map::skipvector::fine::test {

    class sequence_lock_test : public ::testing::Test {
    protected:;
        std::unique_ptr<sequence_lock> lock;

        void SetUp() override {
            lock = std::make_unique<sequence_lock>();
        }
    };

    TEST_F(sequence_lock_test, is_orphan) {
        EXPECT_FALSE(lock->is_orphan());
        lock->make_orphan();
        EXPECT_TRUE(lock->is_orphan());
        lock->make_orphan();
        EXPECT_TRUE(lock->is_orphan());
    }

    TEST_F(sequence_lock_test, is_locked) {
        EXPECT_FALSE(lock->is_locked());
        lock->acquire();
        EXPECT_TRUE(lock->is_locked());
        lock->release();
        EXPECT_FALSE(lock->is_locked());
    }

    TEST_F(sequence_lock_test, verify) {
        auto initial_seq = lock->sequence_number();
        EXPECT_TRUE(lock->verify(initial_seq));
        lock->try_freeze();
        EXPECT_TRUE(lock->verify(initial_seq));
        lock->acquire();
        lock->release();
        EXPECT_FALSE(lock->verify(initial_seq));
        auto later_seq = lock->sequence_number();
        EXPECT_TRUE(lock->verify(later_seq));
    }


    TEST_F(sequence_lock_test, try_upgrade) {
        auto seq = lock->sequence_number();
        EXPECT_TRUE(lock->try_upgrade(seq));
        EXPECT_TRUE(lock->is_locked());
        lock->release();

        seq = lock->sequence_number();
        lock->acquire();
        lock->release();
        EXPECT_FALSE(lock->try_upgrade(seq));
        EXPECT_FALSE(lock->is_locked());
    }


    TEST_F(sequence_lock_test, is_frozen) {
        ASSERT_FALSE(lock->is_frozen());
        lock->try_freeze();
        ASSERT_TRUE(lock->is_frozen());
    }

    TEST_F(sequence_lock_test, try_freeze) {
        EXPECT_TRUE(lock->try_freeze());
        EXPECT_FALSE(lock->try_freeze());
        EXPECT_TRUE(lock->is_frozen());
    }

    TEST_F(sequence_lock_test, thaw) {
        lock->try_freeze();
        EXPECT_TRUE(lock->is_frozen());
        lock->thaw();
        EXPECT_FALSE(lock->is_frozen());
    }

}