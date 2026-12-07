#include "DataDir.h"
#include "EventRecorder.h"
#include <gtest/gtest.h>
#include <rogue/Components/Level.h>
#include <rogue/Components/Player.h>
#include <rogue/Components/Transform.h>
#include <rogue/Components/Visual.h>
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
#include <rogue/SaveGame.h>

#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <vector>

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

/// The game's world: the hub, from which the player enters the dungeons
class HubWorldTest : public HubTest {
public:
  void SetUp() override {
    HubTest::SetUp();
    World.setEventHub(&Hub);
    World.switchLevel(0, true).createPlayer();
  }

  /// Enters \p DungeonId from its entrance and walks down every floor
  void clearDungeon(const std::string &DungeonId) {
    auto &HubLvl = World.getCurrentLevelOrFail();
    entt::entity Entrance = entt::null;
    for (const auto &[Et, WEC] :
         HubLvl.Reg.view<rogue::WorldEntryComp>().each()) {
      if (WEC.DungeonId == DungeonId) {
        Entrance = Et;
      }
    }
    ASSERT_TRUE(HubLvl.Reg.valid(Entrance)) << "No entrance to " << DungeonId;

    World.switchWorld(/*Seed=*/1, DungeonId, Entrance);
    for (std::size_t Floor = 1; World.getCurrentLevel() != &HubLvl; ++Floor) {
      ASSERT_LT(Floor, 20U) << "Did not get back to the hub";
      World.switchLevel(Floor, true);
    }
  }

  const std::set<std::string> &getClearedDungeons() {
    auto &Lvl = World.getCurrentLevelOrFail();
    return Lvl.Reg.get<rogue::PlayerComp>(Lvl.getPlayer()).ClearedDungeons;
  }

  std::shared_ptr<rogue::LevelGenerator> HubGen =
      rogue::LevelGeneratorLoader(Ctx, DataDir)
          .load(0, DataDir / "levels/default.json");
  rogue::DungeonSweeper World{LevelDb, *HubGen};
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

TEST_F(HubWorldTest, ClearingADungeonIsRecordedOnThePlayer) {
  rogue::test::MessageRecorder Rec;
  Hub.subscribe(Rec, &rogue::test::MessageRecorder::onPlayerInfoMessageEvent);

  clearDungeon("arachnoth_nest");

  EXPECT_EQ(getClearedDungeons(), (std::set<std::string>{"arachnoth_nest"}));
  EXPECT_EQ(Rec.Messages, (std::vector<std::string>{
                              "You cleared the Arachnoth Nest.",
                              "The seal on the entrance to the Fungus Caves "
                              "fades.",
                              "Something has changed in the hub.",
                          }));
}

TEST_F(HubWorldTest, EnteringADungeonRecordsNoClear) {
  auto &HubLvl = World.getCurrentLevelOrFail();
  for (const auto &[Et, WEC] :
       HubLvl.Reg.view<rogue::WorldEntryComp>().each()) {
    if (WEC.DungeonId == "arachnoth_nest") {
      World.switchWorld(/*Seed=*/1, WEC.DungeonId, Et);
      break;
    }
  }
  ASSERT_NE(World.getCurrentLevel(), &HubLvl);

  EXPECT_TRUE(getClearedDungeons().empty());
}

TEST_F(HubWorldTest, ClearedDungeonsAreKeptInTheSave) {
  clearDungeon("arachnoth_nest");
  const auto SGI =
      rogue::SaveGameInfo::fromPath("hub_cleared_save.json", /*JSON=*/true);
  World.storeSaveGame(SGI);

  rogue::DungeonSweeper Loaded{LevelDb, *HubGen};
  Loaded.loadSaveGame(SGI);
  std::filesystem::remove(SGI.Path);

  auto &Lvl = Loaded.getCurrentLevelOrFail();
  EXPECT_EQ(Lvl.Reg.get<rogue::PlayerComp>(Lvl.getPlayer()).ClearedDungeons,
            (std::set<std::string>{"arachnoth_nest"}));
}

TEST_F(HubWorldTest, FailingToLoadASaveKeepsTheGame) {
  clearDungeon("arachnoth_nest");
  auto *HubLvl = World.getCurrentLevel();

  EXPECT_THROW(World.loadSaveGame(rogue::SaveGameInfo::fromPath(
                   "no_such_save.json", /*JSON=*/true)),
               std::runtime_error);

  EXPECT_EQ(World.getCurrentLevel(), HubLvl);
  EXPECT_EQ(getClearedDungeons(), (std::set<std::string>{"arachnoth_nest"}));
}

TEST_F(HubWorldTest, TheBenchRoomOpensOnceTheArachnothNestIsCleared) {
  auto &HubLvl = World.getCurrentLevelOrFail();
  HubLvl.update(false);
  std::vector<ymir::Point2d<int>> Sealed;
  for (const auto &[Et, UC, PC] :
       HubLvl.Reg.view<rogue::UnlockComp, rogue::PositionComp>().each()) {
    if (UC.Id == "work_bench") {
      Sealed.push_back(PC.Pos);
    }
  }
  ASSERT_EQ(Sealed.size(), 1U) << "Expect the sealed door of the bench room";

  clearDungeon("arachnoth_nest");
  HubLvl.update(false);

  std::vector<std::string> AtDoor;
  for (const auto &[Et, NC, PC] :
       HubLvl.Reg.view<rogue::NameComp, rogue::PositionComp>().each()) {
    if (PC.Pos == Sealed.at(0)) {
      AtDoor.push_back(NC.Name);
    }
  }
  EXPECT_EQ(AtDoor, std::vector<std::string>{"Door"});
}

} // namespace
