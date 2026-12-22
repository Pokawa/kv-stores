#include "internal/sequence_lock.h"

#include <gtest/gtest.h>

using namespace skipvector;
using namespace internal;

TEST(SequenceLockTest, OrphanShouldBeOrphan) {
  SequenceLock lock(true);
  EXPECT_TRUE(lock.IsOrphan());
}

TEST(SequenceLockTest, NonOrphanShouldntBeOrphan) {
  SequenceLock lock(false);
  EXPECT_FALSE(lock.IsOrphan());
}

TEST(SequenceLockTest, InitiallyShouldntBeLockedOrFrozed) {
  SequenceLock lock;
  EXPECT_FALSE(lock.IsLocked());
  EXPECT_FALSE(lock.IsFrozen());
}

TEST(SequenceLockTest, AcquireShouldLockUnlockedLock) {
  SequenceLock lock;
  lock.Acquire();
  EXPECT_TRUE(lock.IsLocked());
}

TEST(SequenceLockTest, SubsequentAcquireAndReleaseShouldResultInUnlockedLock) {
  SequenceLock lock;
  lock.Acquire();
  lock.Release();
  EXPECT_FALSE(lock.IsLocked());
}

TEST(SequenceLockTest, VerifyShouldReturnTrueIfLockOccured) {
  SequenceLock lock;
  auto seq = lock.SequenceNumber();
  EXPECT_TRUE(lock.Verify(seq));
}

TEST(SequenceLockTest, VerifyShouldReturnFalseIfLocked) {
  SequenceLock lock;
  auto seq = lock.Acquire();
  EXPECT_FALSE(lock.Verify(seq));
}

TEST(SequenceLockTest, VerifyShouldReturnFalseIfSequenceNumberIncreased) {
  SequenceLock lock;
  auto seq = lock.Acquire();
  lock.Release();
  EXPECT_FALSE(lock.Verify(seq));
}

TEST(SequenceLockTest, TryUpgradeWithSameSequenceNumberShouldAcquireLock) {
  SequenceLock lock;
  auto seq = lock.SequenceNumber();
  auto did_upgrade = lock.TryUpgrade(seq);
  EXPECT_TRUE(did_upgrade);
  EXPECT_TRUE(lock.IsLocked());
}

TEST(SequenceLockTest, TryUpgradeOnLockedShouldFail) {
  SequenceLock lock;
  auto seq = lock.SequenceNumber();
  lock.Acquire();
  auto did_upgrade = lock.TryUpgrade(seq);
  EXPECT_FALSE(did_upgrade);
  EXPECT_TRUE(lock.IsLocked());
}

TEST(SequenceLockTest, TryUpgradeWithOutdatedSequenceNumberShouldFail) {
  SequenceLock lock;
  auto seq = lock.SequenceNumber();
  lock.Acquire();
  lock.Release();
  auto did_upgrade = lock.TryUpgrade(seq);
  EXPECT_FALSE(did_upgrade);
  EXPECT_FALSE(lock.IsLocked());
}

TEST(SequenceLockTest, TryFreezeShouldFreezeNotFrozenLock) {
  SequenceLock lock;
  auto did_freeze = lock.TryFreeze();
  EXPECT_TRUE(did_freeze);
  EXPECT_TRUE(lock.IsFrozen());
}

TEST(SequenceLockTest, TryFreezeShouldntFreezeFrozenLock) {
  SequenceLock lock;
  lock.TryFreeze();
  auto did_freeze = lock.TryFreeze();
  EXPECT_FALSE(did_freeze);
  EXPECT_TRUE(lock.IsFrozen());
}

TEST(SequenceLockTest, ThawShouldThawFrozenLock) {
  SequenceLock lock;
  lock.TryFreeze();
  lock.Thaw();
  EXPECT_FALSE(lock.IsFrozen());
}

TEST(SequenceLockTest, MakeOrphanShouldSetOrphanFlag) {
  SequenceLock lock;
  lock.MakeOrphan();
  EXPECT_TRUE(lock.IsOrphan());
}

TEST(SequenceLockTest, OrphanAfterMakeOrphanCallShouldRemainOrphan) {
  SequenceLock lock;
  lock.MakeOrphan();
  lock.MakeOrphan();
  EXPECT_TRUE(lock.IsOrphan());
}
