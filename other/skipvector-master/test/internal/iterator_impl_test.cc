#include "internal/iterator_impl.h"

#include <gtest/gtest.h>

#include "instance_options.h"

using namespace skipvector;
using namespace internal;


class MockZeroHeightGenerator : public RandomGenerator {
 public:
  MockZeroHeightGenerator(std::size_t max_height, float p_param)
      : RandomGenerator(max_height, p_param) {}

  std::size_t GenerateHeight() override { return 0; }
  float GenerateFloat() override { return 1.0; }
};

class MockPositiveHeightGenerator : public RandomGenerator {
 public:
  MockPositiveHeightGenerator(std::size_t max_height, float p_param)
      : RandomGenerator(max_height, p_param) {}

  std::size_t GenerateHeight() override { return 1; }
  float GenerateFloat() override { return 1.0; }
};

class MockZeroOrOneHeightGenerator : public RandomGenerator {
 public:
  MockZeroOrOneHeightGenerator(std::size_t max_height, float p_param)
      : RandomGenerator(max_height, p_param), counter_(0) {}

  std::size_t GenerateHeight() override {
    return ++counter_ % 2;
    ;
  }
  float GenerateFloat() override { return 1.0; }

 private:
  std::size_t counter_;
};

TEST(IteratorImplTest, ShouldCreateInstance) {
  SkipVector* skipvector = InstanceOptions<>::Build();
  Iterator* iterator = skipvector->NewIterator();

  EXPECT_NE(nullptr, iterator);

  delete iterator;
  delete skipvector;
}

TEST(IteratorImplTest, InitiallyShouldBeInvalid) {
  SkipVector* skipvector = InstanceOptions<>::Build();
  Iterator* iterator = skipvector->NewIterator();

  EXPECT_FALSE(iterator->Valid());

  delete iterator;
  delete skipvector;
}

TEST(IteratorImplTest, SeekToFirstOnEmptySkipVectorShouldMakeIteratorInvalid) {
  SkipVector* skipvector = InstanceOptions<>::Build();
  Iterator* iterator = skipvector->NewIterator();
  iterator->SeekToFirst();

  EXPECT_FALSE(iterator->Valid());

  delete iterator;
  delete skipvector;
}

TEST(IteratorImplTest,
    SeekToFirstShouldMakeIteratorInvalidIfEntriesHaveOnlyFutureVersions) {
  SkipVector* skipvector =
      InstanceOptions<>::WithKeySize<3>::WithValueSize<5>::Build();
  Iterator* iterator = skipvector->NewIterator();
  skipvector->Put("key", "value");
  iterator->SeekToFirst();

  EXPECT_FALSE(iterator->Valid());

  delete iterator;
  delete skipvector;
}

TEST(IteratorImplTest, SeekToFirstShouldMoveIteratorToFirstEntry) {
  SkipVector* skipvector =
      InstanceOptions<>::WithKeySize<3>::WithValueSize<5>::Build();
  skipvector->Put("key", "value");
  Iterator* iterator = skipvector->NewIterator();
  iterator->SeekToFirst();

  EXPECT_TRUE(iterator->Valid());
  EXPECT_EQ(0, std::memcmp("key", iterator->Key(), 3));
  EXPECT_EQ(0, std::memcmp("value", iterator->Value(), 5));

  delete iterator;
  delete skipvector;
}

TEST(IteratorImplTest, SeekOnEmptySkipVectorShouldMakeIteratorInvalid) {
  SkipVector* skipvector = InstanceOptions<>::WithKeySize<3>::Build();
  Iterator* iterator = skipvector->NewIterator();
  iterator->Seek("key");

  EXPECT_FALSE(iterator->Valid());

  delete iterator;
  delete skipvector;
}

TEST(IteratorImplTest,
    SeekShouldMakeIteratorInvalidIfEntriesHaveOnlyFutureVersions) {
  SkipVector* skipvector =
      InstanceOptions<>::WithKeySize<3>::WithValueSize<5>::Build();
  Iterator* iterator = skipvector->NewIterator();
  skipvector->Put("key", "value");
  iterator->Seek("key");

  EXPECT_FALSE(iterator->Valid());

  delete iterator;
  delete skipvector;
}

TEST(IteratorImplTest, SeekShouldMoveIteratorToDesiredEntry) {
  SkipVector* skipvector =
      InstanceOptions<>::WithKeySize<3>::WithValueSize<5>::Build();
  skipvector->Put("key", "value");
  Iterator* iterator = skipvector->NewIterator();
  iterator->Seek("key");

  EXPECT_TRUE(iterator->Valid());
  EXPECT_EQ(0, std::memcmp("key", iterator->Key(), 3));
  EXPECT_EQ(0, std::memcmp("value", iterator->Value(), 5));

  delete iterator;
  delete skipvector;
}

TEST(IteratorImplTest, NextShouldMakeIteratorInvalidIfNoNextEntry) {
  SkipVector* skipvector =
      InstanceOptions<>::WithKeySize<3>::WithValueSize<5>::Build();
  skipvector->Put("key", "value");
  Iterator* iterator = skipvector->NewIterator();
  iterator->SeekToFirst();
  iterator->Next();

  EXPECT_FALSE(iterator->Valid());

  delete iterator;
  delete skipvector;
}

TEST(IteratorImplTest,
    NextShouldMoveIteratorToNextEntryIfItExistsWithZeroHeight) {
  SkipVector* skipvector = InstanceOptions<>::WithKeySize<4>::WithValueSize<
      6>::WithRandomGenerator<MockZeroHeightGenerator>::Build();
  skipvector->Put("key0", "value0");
  skipvector->Put("key1", "value1");
  Iterator* iterator = skipvector->NewIterator();
  iterator->SeekToFirst();
  iterator->Next();

  EXPECT_TRUE(iterator->Valid());
  EXPECT_EQ(0, std::memcmp("key1", iterator->Key(), 4));
  EXPECT_EQ(0, std::memcmp("value1", iterator->Value(), 6));

  delete iterator;
  delete skipvector;
}

TEST(IteratorImplTest,
    NextShouldMoveIteratorToNextEntryIfItExistsWithPositiveHeight) {
  SkipVector* skipvector = InstanceOptions<>::WithKeySize<4>::WithValueSize<
      6>::WithRandomGenerator<MockPositiveHeightGenerator>::Build();
  skipvector->Put("key0", "value0");
  skipvector->Put("key1", "value1");
  Iterator* iterator = skipvector->NewIterator();
  iterator->SeekToFirst();
  iterator->Next();

  EXPECT_TRUE(iterator->Valid());
  EXPECT_EQ(0, std::memcmp("key1", iterator->Key(), 4));
  EXPECT_EQ(0, std::memcmp("value1", iterator->Value(), 6));

  delete iterator;
  delete skipvector;
}

TEST(IteratorImplTest, IteratorShouldProvideSortedViewOfEntriesInSingleNode) {
  SkipVector* skipvector = InstanceOptions<>::WithKeySize<4>::WithValueSize<6>::
      WithDataMaxVectorSize<8>::WithRandomGenerator<
          MockZeroHeightGenerator>::Build();
  const char* entries[][2] = {{"key0", "value0"}, {"key1", "value1"},
      {"key2", "value2"}, {"key3", "value3"}, {"key4", "value4"}};
  std::size_t order[] = {0, 2, 1, 4, 3};
  for (std::size_t i = 0; i < 5; ++i) {
    skipvector->Put(entries[order[i]][0], entries[order[i]][1]);
  };
  Iterator* iterator = skipvector->NewIterator();
  iterator->Seek("key0");

  EXPECT_TRUE(iterator->Valid());
  int index = 0;
  while (iterator->Valid()) {
    EXPECT_EQ(0, std::memcmp(entries[index][0], iterator->Key(), 4));
    EXPECT_EQ(0, std::memcmp(entries[index][1], iterator->Value(), 6));
    iterator->Next();
    ++index;
  }
  EXPECT_EQ(5, index);

  delete iterator;
  delete skipvector;
}

TEST(
    IteratorImplTest, IteratorShouldProvideSortedViewOfEntriesInMultipleNodes) {
  SkipVector* skipvector = InstanceOptions<>::WithKeySize<4>::WithValueSize<6>::
      WithDataMaxVectorSize<2>::WithRandomGenerator<
          MockZeroHeightGenerator>::Build();
  const char* entries[][2] = {{"key0", "value0"}, {"key1", "value1"},
      {"key2", "value2"}, {"key3", "value3"}, {"key4", "value4"}};
  std::size_t order[] = {0, 2, 1, 4, 3};
  for (std::size_t i = 0; i < 5; ++i) {
    skipvector->Put(entries[order[i]][0], entries[order[i]][1]);
  }
  Iterator* iterator = skipvector->NewIterator();
  iterator->Seek("key0");

  EXPECT_TRUE(iterator->Valid());
  int index = 0;
  while (iterator->Valid()) {
    EXPECT_EQ(0, std::memcmp(entries[index][0], iterator->Key(), 4));
    EXPECT_EQ(0, std::memcmp(entries[index][1], iterator->Value(), 6));
    iterator->Next();
    ++index;
  }
  EXPECT_EQ(5, index);

  delete iterator;
  delete skipvector;
}

TEST(IteratorImplTest, IteratorShouldIgnoreSplits) {
  SkipVector* skipvector = InstanceOptions<>::WithKeySize<4>::WithValueSize<6>::
      WithDataMaxVectorSize<2>::WithRandomGenerator<
          MockZeroHeightGenerator>::Build();

  skipvector->Put("key0", "value0");
  skipvector->Put("key2", "value2");
  skipvector->Put("key3", "value3");

  Iterator* iterator = skipvector->NewIterator();
  iterator->Seek("key0");
  iterator->Next();

  skipvector->Put("key1", "value1");

  iterator->Next();

  ASSERT_TRUE(iterator->Valid());
  EXPECT_EQ(0, std::memcmp("key3", iterator->Key(), 4));
  EXPECT_EQ(0, std::memcmp("value3", iterator->Value(), 6));

  delete iterator;
  delete skipvector;
}

TEST(IteratorImplTest, IteratorShouldIgnoreUpdates) {
  SkipVector* skipvector = InstanceOptions<>::WithKeySize<4>::WithValueSize<6>::
      WithDataMaxVectorSize<2>::WithRandomGenerator<
          MockZeroHeightGenerator>::Build();

  skipvector->Put("key0", "value0");
  skipvector->Put("key1", "value1");
  skipvector->Put("key2", "value2");

  Iterator* iterator = skipvector->NewIterator();

  skipvector->Put("key1", "value3");

  iterator->Seek("key0");
  iterator->Next();

  ASSERT_TRUE(iterator->Valid());
  EXPECT_EQ(0, std::memcmp("key1", iterator->Key(), 4));
  EXPECT_EQ(0, std::memcmp("value1", iterator->Value(), 6));

  delete iterator;
  delete skipvector;
}

TEST(IteratorImplTest, IteratorShouldProperlySeekMultpileNodes) {
  SkipVector* skipvector = InstanceOptions<>::WithKeySize<4>::WithValueSize<6>::
      WithDataMaxVectorSize<2>::WithRandomGenerator<
          MockZeroOrOneHeightGenerator>::Build();
  const char* entries[][2] = {{"key0", "value0"}, {"key1", "value1"},
      {"key2", "value2"}, {"key3", "value3"}, {"key4", "value4"}};

  for (std::size_t i = 0; i < 5; ++i) {
    skipvector->Put(entries[i][0], entries[i][1]);
  }
  Iterator* iterator = skipvector->NewIterator();

  for (std::size_t i = 0; i < 5; ++i) {
    iterator->Seek(entries[i][0]);
    EXPECT_TRUE(iterator->Valid());
    EXPECT_EQ(0, std::memcmp(entries[i][0], iterator->Key(), 4));
    EXPECT_EQ(0, std::memcmp(entries[i][1], iterator->Value(), 6));
  }

  delete iterator;
  delete skipvector;
}