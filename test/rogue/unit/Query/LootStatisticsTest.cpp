#include <gtest/gtest.h>
#include <rogue/Query/LootStatistics.h>

namespace {

using rogue::ItemProtoId;
using rogue::LootItem;
using rogue::LootTable;
using rogue::query::simulateLoot;

std::shared_ptr<LootItem> item(int Id, unsigned Min, unsigned Max) {
  return std::make_shared<LootItem>(ItemProtoId(Id), Min, Max);
}

TEST(LootStatisticsTest, GuaranteedItemDropsInEveryOpening) {
  // Weight -1 drops in addition to the rolls, the roll itself is empty
  LootTable Table(1, {{item(7, 2, 2), -1}, {nullptr, 1}});
  const auto Stats = simulateLoot(Table, 10);
  EXPECT_EQ(Stats.Rolls, 10u);
  EXPECT_EQ(Stats.Total, 20u);
  ASSERT_EQ(Stats.Items.size(), 1u);
  EXPECT_EQ(Stats.Items[0].ItId, ItemProtoId(7));
  EXPECT_EQ(Stats.Items[0].Count, 20u);
  EXPECT_EQ(Stats.Items[0].Occurrences, 10u);
  EXPECT_DOUBLE_EQ(Stats.getChancePercent(Stats.Items[0]), 100.0);
  EXPECT_DOUBLE_EQ(Stats.getCountPerDrop(Stats.Items[0]), 2.0);
  EXPECT_DOUBLE_EQ(Stats.getCountPerRoll(Stats.Items[0]), 2.0);
}

TEST(LootStatisticsTest, ItemTwiceInOneOpeningIsOneOccurrence) {
  // Two rolls that put their slot back drop the only item twice each time
  LootTable Table(2, {{item(3, 1, 1), 1}}, /*PickAndReturn=*/true);
  const auto Stats = simulateLoot(Table, 5);
  ASSERT_EQ(Stats.Items.size(), 1u);
  EXPECT_EQ(Stats.Items[0].Count, 10u);
  EXPECT_EQ(Stats.Items[0].Occurrences, 5u);
  EXPECT_DOUBLE_EQ(Stats.getChancePercent(Stats.Items[0]), 100.0);
  EXPECT_DOUBLE_EQ(Stats.getCountPerDrop(Stats.Items[0]), 2.0);
}

TEST(LootStatisticsTest, MostDroppedItemComesFirst) {
  LootTable Table(0, {{item(1, 1, 1), -1}, {item(2, 3, 3), -1}});
  const auto Stats = simulateLoot(Table, 4);
  ASSERT_EQ(Stats.Items.size(), 2u);
  EXPECT_EQ(Stats.Items[0].ItId, ItemProtoId(2));
  EXPECT_EQ(Stats.Items[0].Count, 12u);
  EXPECT_EQ(Stats.Items[1].ItId, ItemProtoId(1));
  EXPECT_EQ(Stats.Items[1].Count, 4u);
  EXPECT_EQ(Stats.Total, 16u);
}

TEST(LootStatisticsTest, OneRollDropsOneOfTwoItemsEachTime) {
  LootTable Table(1, {{item(1, 1, 1), 1}, {item(2, 1, 1), 1}});
  const auto Stats = simulateLoot(Table, 100);
  unsigned Occurrences = 0;
  for (const auto &Item : Stats.Items) {
    Occurrences += Item.Occurrences;
  }
  EXPECT_EQ(Occurrences, 100u);
  EXPECT_EQ(Stats.Total, 100u);
}

TEST(LootStatisticsTest, NoOpeningsGiveNoItemsAndNoChances) {
  LootTable Table(1, {{item(1, 1, 1), -1}});
  const auto Stats = simulateLoot(Table, 0);
  EXPECT_EQ(Stats.Rolls, 0u);
  EXPECT_EQ(Stats.Total, 0u);
  EXPECT_TRUE(Stats.Items.empty());
  EXPECT_DOUBLE_EQ(Stats.getChancePercent({ItemProtoId(1), 0, 0}), 0.0);
  EXPECT_DOUBLE_EQ(Stats.getCountPerRoll({ItemProtoId(1), 0, 0}), 0.0);
  EXPECT_DOUBLE_EQ(Stats.getCountPerDrop({ItemProtoId(1), 0, 0}), 0.0);
}

} // namespace
