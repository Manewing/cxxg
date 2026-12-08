#include "DataDir.h"
#include <gtest/gtest.h>
#include <rogue/CraftingDatabase.h>
#include <rogue/Query/GameData.h>
#include <rogue/Query/LootSources.h>

namespace {

/// Rules the game data has to follow, checked with the queries of
/// rogue_query on the real data
class DataRulesTest : public ::testing::Test {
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

std::unique_ptr<rogue::query::GameData> DataRulesTest::Data;

TEST_F(DataRulesTest, EveryLootTableIsUsed) {
  // By an entity, another table or an item's enhancements; a table nothing
  // uses is a forgotten one
  const rogue::query::LootTableIndex Index(Data->ItemDb);
  const auto EntityTables = rogue::query::getEntityLootTables(Data->EntityDb);
  std::set<std::string> Unused;
  for (const auto &[Name, Table] : Data->ItemDb.getLootTables()) {
    if (Index.getTablesUsing(Name).empty() &&
        rogue::query::getEntitiesUsing(Data->EntityDb, {Name}).empty() &&
        Index.getItemsEnhancedBy(Name).empty()) {
      Unused.insert(Name);
    }
  }
  EXPECT_EQ(Unused, std::set<std::string>{});
}

TEST_F(DataRulesTest, IngredientsNoRecipeMakesDrop) {
  // Else the player cannot craft the recipes that need them
  const auto Dropped =
      rogue::query::getDroppedItems(Data->ItemDb, Data->EntityDb);
  std::set<rogue::ItemProtoId> Made;
  for (const auto &[Id, Recipe] : Data->CraftingDb.getRecipes()) {
    std::map<rogue::ItemProtoId, int> Net;
    for (const auto It : Recipe.getRequiredItems()) {
      ++Net[It];
    }
    for (const auto It : Recipe.getResultItems()) {
      --Net[It];
    }
    for (const auto &[It, Count] : Net) {
      if (Count < 0) {
        Made.insert(It);
      }
    }
  }
  std::set<std::string> Missing;
  for (const auto &[Id, Recipe] : Data->CraftingDb.getRecipes()) {
    for (const auto It : Recipe.getRequiredItems()) {
      if (!Made.count(It) && !Dropped.count(It)) {
        Missing.insert(Data->ItemDb.getItemProto(It).Name + " (" +
                       Recipe.getName() + ")");
      }
    }
  }
  EXPECT_EQ(Missing, std::set<std::string>{});
}

} // namespace
