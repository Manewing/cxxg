#include "DataDir.h"
#include <gtest/gtest.h>
#include <rogue/Context.h>
#include <rogue/CraftingDatabase.h>
#include <rogue/CraftingHandler.h>
#include <rogue/EntityDatabase.h>
#include <rogue/EventHub.h>
#include <rogue/GameWorld.h>
#include <rogue/ItemDatabase.h>
#include <rogue/Level.h>
#include <rogue/LevelDatabase.h>
#include <rogue/LevelGenerator.h>
#include <rogue/Random.h>

namespace {

const std::filesystem::path DataDir = rogue::test::getDataDir();

/// The dungeons of the game's level database
class LevelDatabaseTest : public ::testing::Test {
public:
  void SetUp() override { rogue::random::seed(42); }

  rogue::EventHub Hub;
  rogue::ItemDatabase ItemDb =
      rogue::ItemDatabase::load(DataDir / "item_db.json");
  rogue::EntityDatabase EntityDb =
      rogue::EntityDatabase::load(ItemDb, DataDir / "entity_db.json");
  rogue::LevelDatabase LevelDb =
      rogue::LevelDatabase::load(DataDir / "level_db.json");
  rogue::CraftingDatabase CraftingDb;
  rogue::CraftingHandler Crafter{ItemDb};
  rogue::GameContext Ctx{Hub, ItemDb, EntityDb, LevelDb, CraftingDb, Crafter};
};

TEST_F(LevelDatabaseTest, EveryDungeonBuildsItsFirstLevel) {
  ASSERT_FALSE(LevelDb.getDungeons().empty());
  for (const auto &[Id, Dungeon] : LevelDb.getDungeons()) {
    EXPECT_EQ(Dungeon.Level.WorldType, rogue::MultiLevelDungeon::Type) << Id;
    EXPECT_FALSE(Dungeon.DisplayName.empty()) << Id;
    EXPECT_FALSE(Dungeon.Description.empty()) << Id;
    EXPECT_NO_THROW({
      const auto Lvl = rogue::LevelGeneratorLoader(Ctx, DataDir)
                           .load(0, Dungeon.Level.LevelConfig)
                           ->generateLevel(0);
      Lvl->getLevelStartPos();
    }) << Id;
  }
}

} // namespace
