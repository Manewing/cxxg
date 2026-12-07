#include <gtest/gtest.h>
#include <rogue/Random.h>
#include <vector>

namespace {

std::vector<int> drawNumbers(unsigned Seed, std::size_t Count) {
  rogue::random::seed(Seed);
  std::vector<int> Numbers;
  for (std::size_t Idx = 0; Idx < Count; ++Idx) {
    Numbers.push_back(rogue::random::uniformInt(0, 1000000));
  }
  return Numbers;
}

TEST(RandomTest, SameSeedSameSequence) {
  EXPECT_EQ(drawNumbers(42, 32), drawNumbers(42, 32));
}

TEST(RandomTest, DifferentSeedDifferentSequence) {
  EXPECT_NE(drawNumbers(42, 32), drawNumbers(43, 32));
}

TEST(RandomTest, UniformIntStaysInRange) {
  rogue::random::seed(0);
  for (int Idx = 0; Idx < 1000; ++Idx) {
    const auto Value = rogue::random::uniformInt(3, 5);
    EXPECT_GE(Value, 3);
    EXPECT_LE(Value, 5);
  }
  EXPECT_EQ(rogue::random::uniformInt(7, 7), 7);
}

} // namespace
