#include "status.h"

#include <gtest/gtest.h>

using namespace skipvector;

TEST(StatusTest, OkIsOk) { EXPECT_TRUE(Status().Ok(true).Ok()); }

TEST(StatusTest, NotOkIsNotOk) { EXPECT_FALSE(Status().Ok(false).Ok()); }

TEST(StatusTest, CopiedIsStillOk) {
  Status status = Status().Ok(true);
  EXPECT_TRUE(status.Ok());
}

TEST(StatusTest, CopiedIsStillNotOk) {
  Status status = Status().Ok(false);
  EXPECT_FALSE(status.Ok());
}

TEST(StatusTest, OkAndNotOkAreNotEqual) {
  EXPECT_NE(Status().Ok(true).Ok(), Status().Ok(false).Ok());
}