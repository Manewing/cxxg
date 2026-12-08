#include "DataDir.h"
#include <fstream>
#include <gtest/gtest.h>
#include <rogue/Query/GameData.h>
#include <sstream>

namespace {

using rogue::query::DataPathOptions;
using rogue::query::GameData;
using rogue::query::resolveDataPaths;

TEST(QueryGameDataTest, DataDirectoryLoadsEveryDatabase) {
  DataPathOptions Opts;
  Opts.DataDir = rogue::test::getDataDir();
  const GameData Data(resolveDataPaths(Opts));
  EXPECT_NO_THROW(Data.ItemDb.getLootTable("common_chest"));
  EXPECT_TRUE(Data.EntityDb.hasEntityTemplate("common_vase"));
  EXPECT_TRUE(Data.LevelDb.hasDungeon("old_sewers"));
  EXPECT_NO_THROW(Data.CraftingDb.getRecipeId("Rune Dust"));
}

TEST(QueryGameDataTest, ReplacedItemDatabaseInAnotherFolderIsLoaded) {
  // As the loot viewer does: an edited copy of the item database in a folder
  // without schemas, the rest from the data directory
  const auto DataDir = rogue::test::getDataDir();
  std::stringstream Original;
  Original << std::ifstream(DataDir / "item_db.json").rdbuf();
  auto Edited = Original.str();
  const std::string Tables = "\"loot_tables\": {";
  const auto Pos = Edited.find(Tables);
  ASSERT_NE(Pos, std::string::npos);
  Edited.insert(Pos + Tables.size(),
                R"("query_test_table": {"rolls": 1, "slots": [)"
                R"({"type": "null", "weight": 1}]},)");

  const auto Dir =
      std::filesystem::path(::testing::TempDir()) / "rogue_query_game_data";
  std::filesystem::create_directories(Dir);
  const auto ItemDb = Dir / "edited_item_db.json";
  std::ofstream(ItemDb) << Edited;

  DataPathOptions Opts;
  Opts.DataDir = DataDir;
  Opts.ItemDb = ItemDb;
  const GameData Data(resolveDataPaths(Opts));
  EXPECT_NO_THROW(Data.ItemDb.getLootTable("query_test_table"));
  EXPECT_TRUE(Data.EntityDb.hasEntityTemplate("common_vase"));
  std::filesystem::remove_all(Dir);
}

TEST(QueryGameDataTest, ReplacedDatabaseIsCheckedAgainstTheSchema) {
  const auto Dir =
      std::filesystem::path(::testing::TempDir()) / "rogue_query_bad_db";
  std::filesystem::create_directories(Dir);
  const auto LevelDb = Dir / "level_db.json";
  std::ofstream(LevelDb) << R"({"no_dungeons": {}})";

  DataPathOptions Opts;
  Opts.DataDir = rogue::test::getDataDir();
  Opts.LevelDb = LevelDb;
  EXPECT_THROW(GameData{resolveDataPaths(Opts)}, std::runtime_error);
  std::filesystem::remove_all(Dir);
}

} // namespace
