#include "DataDir.h"
#include <gtest/gtest.h>
#include <rogue/Query/GameData.h>
#include <rogue/Query/LootSources.h>
#include <rogue/Random.h>

namespace {

using Names = std::set<std::string>;

/// The loot queries on the game's data
class QueryLootSourcesTest : public ::testing::Test {
public:
  static void SetUpTestSuite() {
    rogue::query::DataPathOptions Opts;
    Opts.DataDir = rogue::test::getDataDir();
    Data = std::make_unique<rogue::query::GameData>(
        rogue::query::resolveDataPaths(Opts));
  }
  static void TearDownTestSuite() { Data.reset(); }

  static std::unique_ptr<rogue::query::GameData> Data;
};

std::unique_ptr<rogue::query::GameData> QueryLootSourcesTest::Data;

TEST_F(QueryLootSourcesTest, FairyDustComesOnlyFromBloodFairies) {
  // Their table ltb_blood_fairy refers to ltb_fairy, which no entity uses
  const rogue::query::LootTableIndex Index(Data->ItemDb);
  const auto Tables =
      Index.getTablesDropping(Data->ItemDb.getItemId("Fairy Dust"));
  EXPECT_EQ(Tables, (Names{"ltb_fairy", "ltb_blood_fairy"}));
  EXPECT_EQ(rogue::query::getEntitiesUsing(Data->EntityDb, Tables),
            (Names{"blood_fairy", "young_blood_fairy"}));
}

TEST_F(QueryLootSourcesTest, ConstructsKeepTheirPlating) {
  // The plating comes from the golem's table but stays equipped
  rogue::random::seed(1);
  const auto Plating = Data->ItemDb.getItemId("Construct Plating");
  const auto Stats = rogue::query::simulateEntityLoot(
      Data->EntityDb, Data->EntityDb.getEntityTemplateId("forge_golem"), 20);
  for (const auto &ItemStats : Stats.Items) {
    EXPECT_NE(ItemStats.ItId, Plating);
  }
  const rogue::query::LootTableIndex Index(Data->ItemDb);
  EXPECT_EQ(Index.getTablesDropping(Plating).count("ltb_forge_golem"), 1u);
}

} // namespace
