#include "DataDir.h"
#include <gtest/gtest.h>
#include <rogue/Components/Level.h>
#include <rogue/Components/Visual.h>
#include <rogue/Context.h>
#include <rogue/CraftingDatabase.h>
#include <rogue/CraftingHandler.h>
#include <rogue/EntityDatabase.h>
#include <rogue/EventHub.h>
#include <rogue/ItemDatabase.h>
#include <rogue/Level.h>
#include <rogue/LevelDatabase.h>
#include <rogue/LevelGenerator.h>
#include <rogue/Random.h>

#include <map>
#include <string>

namespace {

const std::filesystem::path DataDir = rogue::test::getDataDir();

/// The hub, the level the game starts in, from the game's own data
class HubTest : public ::testing::Test {
public:
  void SetUp() override { rogue::random::seed(42); }

  std::shared_ptr<rogue::Level> generateHub() {
    return rogue::LevelGeneratorLoader(Ctx, DataDir)
        .load(0, DataDir / "levels/default.json")
        ->generateLevel(0);
  }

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

TEST_F(HubTest, EntrancesLeadToDungeonsAndCarryTheirNames) {
  const auto Lvl = generateHub();

  std::map<std::string, std::string> NamesByDungeon;
  for (const auto &[Entity, WEC, NC] :
       Lvl->Reg.view<rogue::WorldEntryComp, rogue::NameComp>().each()) {
    EXPECT_TRUE(NamesByDungeon.emplace(WEC.DungeonId, NC.Name).second)
        << "Two entrances lead to " << WEC.DungeonId;
  }
  // Until the new hub, its three entrances lead to one dungeon each
  EXPECT_EQ(NamesByDungeon, (std::map<std::string, std::string>{
                                {"arachnoth_brood", "Arachnoth Brood"},
                                {"arachnoth_nest", "Arachnoth Nest"},
                                {"troll_dungeon", "Troll Dungeon"},
                            }));
}

} // namespace
