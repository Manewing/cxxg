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
    // Before the first update replaces the stand-ins the start unlocks
    auto &HubLvl = World.getCurrentLevelOrFail();
    for (const auto &[Et, UC, PC] :
         HubLvl.Reg.view<rogue::UnlockComp, rogue::PositionComp>().each()) {
      StandInPos.emplace(UC.Id, PC.Pos);
    }
  }

  /// Enters \p DungeonId from its entrance in the hub
  void enterDungeon(const std::string &DungeonId) {
    auto &HubLvl = World.getCurrentLevelOrFail();
    // Opens the entrances the player's clears unlock
    HubLvl.update(false);
    entt::entity Entrance = entt::null;
    for (const auto &[Et, WEC] :
         HubLvl.Reg.view<rogue::WorldEntryComp>().each()) {
      if (WEC.DungeonId == DungeonId) {
        Entrance = Et;
      }
    }
    ASSERT_TRUE(HubLvl.Reg.valid(Entrance)) << "No entrance to " << DungeonId;
    World.switchWorld(/*Seed=*/1, DungeonId, Entrance);
    ASSERT_NE(World.getCurrentLevel(), &HubLvl);
  }

  /// Enters \p DungeonId from its entrance and walks down every floor
  void clearDungeon(const std::string &DungeonId) {
    auto &HubLvl = World.getCurrentLevelOrFail();
    enterDungeon(DungeonId);
    for (std::size_t Floor = 1; World.getCurrentLevel() != &HubLvl; ++Floor) {
      ASSERT_LT(Floor, 20U) << "Did not get back to the hub";
      World.switchLevel(Floor, true);
    }
    HubLvl.update(false);
  }

  /// The names of the entities where the hub started with the stand-in for
  /// \p Id
  std::vector<std::string> getNamesAtStandIn(const std::string &Id) {
    auto &HubLvl = World.getCurrentLevelOrFail();
    std::vector<std::string> Names;
    for (const auto &[Et, NC, PC] :
         HubLvl.Reg.view<rogue::NameComp, rogue::PositionComp>().each()) {
      if (PC.Pos == StandInPos.at(Id)) {
        Names.push_back(NC.Name);
      }
    }
    return Names;
  }

  const std::set<std::string> &getClearedDungeons() {
    auto &Lvl = World.getCurrentLevelOrFail();
    return Lvl.Reg.get<rogue::PlayerComp>(Lvl.getPlayer()).ClearedDungeons;
  }

  std::shared_ptr<rogue::LevelGenerator> HubGen =
      rogue::LevelGeneratorLoader(Ctx, DataDir)
          .load(0, DataDir / "levels/default.json");
  rogue::DungeonSweeper World{LevelDb, *HubGen};
  /// The positions of the stand-ins in the new hub, by the id they unlock
  std::map<std::string, ymir::Point2d<int>> StandInPos;
};

TEST_F(HubTest, HoldsASealForEveryDungeonAndASpotForEveryHubUnlock) {
  const auto Lvl = generateHub();

  std::map<std::string, std::multiset<std::string>> Unlocks;
  for (const auto &[Entity, UC] : Lvl->Reg.view<rogue::UnlockComp>().each()) {
    Unlocks[UC.Kind].insert(UC.Id);
  }
  std::multiset<std::string> Dungeons;
  for (const auto &[Id, Dungeon] : LevelDb.getDungeons()) {
    Dungeons.insert(Id);
  }
  EXPECT_EQ(Unlocks,
            (std::map<std::string, std::multiset<std::string>>{
                {"entrance", Dungeons},
                {"hub", {"final_gate", "healer", "shop", "work_bench"}},
            }));

  std::multiset<std::string> Entrances;
  for (const auto &[Entity, WEC] :
       Lvl->Reg.view<rogue::WorldEntryComp>().each()) {
    Entrances.insert(WEC.DungeonId);
  }
  EXPECT_EQ(Entrances, Dungeons);
}

/// The positions reachable from the arrival in \p Lvl. The player opens
/// doors, seals block the way unless \p ThroughSeals
std::set<std::pair<int, int>> getReachable(rogue::Level &Lvl,
                                           bool ThroughSeals) {
  std::set<std::pair<int, int>> Doors;
  for (const auto &[Entity, DC, PC] :
       Lvl.Reg.view<rogue::DoorComp, rogue::PositionComp>().each()) {
    Doors.insert({PC.Pos.X, PC.Pos.Y});
  }
  std::set<std::pair<int, int>> Seals;
  for (const auto &[Entity, UC, PC] :
       Lvl.Reg.view<rogue::UnlockComp, rogue::PositionComp>().each()) {
    if (UC.Kind == "entrance") {
      Seals.insert({PC.Pos.X, PC.Pos.Y});
    }
  }
  const auto Start = Lvl.getLevelStartPos();
  std::set<std::pair<int, int>> Seen = {{Start.X, Start.Y}};
  std::vector<ymir::Point2d<int>> Todo = {Start};
  while (!Todo.empty()) {
    const auto Pos = Todo.back();
    Todo.pop_back();
    for (const auto &Next :
         {Pos + ymir::Point2d<int>{1, 0}, Pos + ymir::Point2d<int>{-1, 0},
          Pos + ymir::Point2d<int>{0, 1}, Pos + ymir::Point2d<int>{0, -1}}) {
      const bool IsSeal = Seals.count({Next.X, Next.Y}) > 0;
      if (!Lvl.Map.contains(Next) || Seen.count({Next.X, Next.Y})) {
        continue;
      }
      if (IsSeal) {
        Seen.insert({Next.X, Next.Y});
        if (ThroughSeals) {
          Todo.push_back(Next);
        }
      } else if (!Lvl.isBodyBlocked(Next) || Doors.count({Next.X, Next.Y})) {
        Seen.insert({Next.X, Next.Y});
        Todo.push_back(Next);
      }
    }
  }
  return Seen;
}

/// Whether \p Pos or a free position next to it is in \p Reachable
bool canReach(rogue::Level &Lvl, const std::set<std::pair<int, int>> &Reachable,
              ymir::Point2d<int> Pos) {
  bool Reached = Reachable.count({Pos.X, Pos.Y}) > 0;
  for (const auto &Next : Lvl.getAllNonBodyBlockedPosNextTo(Pos)) {
    Reached |= Reachable.count({Next.X, Next.Y}) > 0;
  }
  return Reached;
}

TEST_F(HubTest, HallwaysLeadStraightFromTheArrivalToTheGalleries) {
  const auto Lvl = generateHub();
  const auto Start = Lvl->getLevelStartPos();

  // The galleries run around the hall, 11 rows above and below the arrival
  for (const int DirY : {-1, 1}) {
    for (int Step = 1; Step <= 11; ++Step) {
      const ymir::Point2d<int> Pos{Start.X, Start.Y + DirY * Step};
      EXPECT_FALSE(Lvl->isWallBlocked(Pos)) << "Wall at " << Pos;
    }
  }
}

TEST_F(HubTest, TorchesStandOnTheFloorBesideAWall) {
  const auto Lvl = generateHub();

  std::size_t Torches = 0;
  Lvl->Map.get(rogue::Level::LayerWallsDecoIdx)
      .forEach([&](ymir::Point2d<int> Pos, const rogue::Tile &T) {
        if (T == rogue::Level::EmptyTile) {
          return;
        }
        ++Torches;
        EXPECT_FALSE(Lvl->isWallBlocked(Pos)) << "In a wall at " << Pos;
        bool BesideAWall = false;
        for (const auto &Next :
             {Pos + ymir::Point2d<int>{1, 0}, Pos + ymir::Point2d<int>{-1, 0},
              Pos + ymir::Point2d<int>{0, 1},
              Pos + ymir::Point2d<int>{0, -1}}) {
          BesideAWall |= Lvl->isWallBlocked(Next);
        }
        EXPECT_TRUE(BesideAWall) << "Away from the walls at " << Pos;
      });
  EXPECT_GT(Torches, 0U);
}

TEST_F(HubTest, EveryStandInCanBeReachedFromTheArrival) {
  const auto Lvl = generateHub();
  // Fills the position cache, so entities block the way as in the game
  Lvl->update(false);
  const auto Reachable = getReachable(*Lvl, /*ThroughSeals=*/false);

  for (const auto &[Entity, UC, PC] :
       Lvl->Reg.view<rogue::UnlockComp, rogue::PositionComp>().each()) {
    EXPECT_TRUE(canReach(*Lvl, Reachable, PC.Pos)) << UC.Id << " at " << PC.Pos;
  }
}

TEST_F(HubTest, EveryEntranceIsReachedOnlyPastASeal) {
  const auto Lvl = generateHub();
  Lvl->update(false);
  const auto Sealed = getReachable(*Lvl, /*ThroughSeals=*/false);
  const auto Open = getReachable(*Lvl, /*ThroughSeals=*/true);

  for (const auto &[Entity, WEC, PC] :
       Lvl->Reg.view<rogue::WorldEntryComp, rogue::PositionComp>().each()) {
    EXPECT_FALSE(canReach(*Lvl, Sealed, PC.Pos))
        << WEC.DungeonId << " can be reached without passing a seal";
    EXPECT_TRUE(canReach(*Lvl, Open, PC.Pos))
        << WEC.DungeonId << " can not be reached at all";
  }
}

TEST_F(HubWorldTest, OnlyTheOldSewersAreOpenInANewGame) {
  World.getCurrentLevelOrFail().update(false);

  EXPECT_EQ(getNamesAtStandIn("old_sewers"), std::vector<std::string>{"Door"});

  std::set<std::string> Sealed;
  auto &HubLvl = World.getCurrentLevelOrFail();
  for (const auto &[Et, UC] : HubLvl.Reg.view<rogue::UnlockComp>().each()) {
    if (UC.Kind == "entrance") {
      Sealed.insert(UC.Id);
    }
  }
  std::set<std::string> AllButTheOldSewers;
  for (const auto &[Id, Dungeon] : LevelDb.getDungeons()) {
    AllButTheOldSewers.insert(Id);
  }
  AllButTheOldSewers.erase("old_sewers");
  EXPECT_EQ(Sealed, AllButTheOldSewers);
}

TEST_F(HubWorldTest, ClearingADungeonIsRecordedOnThePlayer) {
  rogue::test::MessageRecorder Rec;
  Hub.subscribe(Rec, &rogue::test::MessageRecorder::onPlayerInfoMessageEvent);

  clearDungeon("old_sewers");

  EXPECT_EQ(getClearedDungeons(), (std::set<std::string>{"old_sewers"}));
  EXPECT_EQ(Rec.Messages, (std::vector<std::string>{
                              "You cleared the Old Sewers.",
                              "The seal on the entrance to the Arachnoth "
                              "Nest fades.",
                          }));
}

TEST_F(HubWorldTest, ClearingTheOldSewersLeavesADoorForTheArachnothNest) {
  EXPECT_EQ(getNamesAtStandIn("arachnoth_nest"),
            std::vector<std::string>{"Sealed Arch"});

  clearDungeon("old_sewers");

  EXPECT_EQ(getNamesAtStandIn("arachnoth_nest"),
            std::vector<std::string>{"Door"});
}

TEST_F(HubWorldTest, EnteringADungeonRecordsNoClear) {
  enterDungeon("old_sewers");

  EXPECT_TRUE(getClearedDungeons().empty());
}

TEST_F(HubWorldTest, ClearedDungeonsAreKeptInTheSave) {
  clearDungeon("old_sewers");
  const auto SGI =
      rogue::SaveGameInfo::fromPath("hub_cleared_save.json", /*JSON=*/true);
  World.storeSaveGame(SGI);

  rogue::DungeonSweeper Loaded{LevelDb, *HubGen};
  Loaded.loadSaveGame(SGI);
  std::filesystem::remove(SGI.Path);

  auto &Lvl = Loaded.getCurrentLevelOrFail();
  EXPECT_EQ(Lvl.Reg.get<rogue::PlayerComp>(Lvl.getPlayer()).ClearedDungeons,
            (std::set<std::string>{"old_sewers"}));
}

TEST_F(HubWorldTest, FailingToLoadASaveKeepsTheGame) {
  clearDungeon("old_sewers");
  auto *HubLvl = World.getCurrentLevel();

  EXPECT_THROW(World.loadSaveGame(rogue::SaveGameInfo::fromPath(
                   "no_such_save.json", /*JSON=*/true)),
               std::runtime_error);

  EXPECT_EQ(World.getCurrentLevel(), HubLvl);
  EXPECT_EQ(getClearedDungeons(), (std::set<std::string>{"old_sewers"}));
}

TEST_F(HubWorldTest, TheGateOpensOnceTheTrollDungeonIsCleared) {
  auto &HubLvl = World.getCurrentLevelOrFail();
  auto &Cleared =
      HubLvl.Reg.get<rogue::PlayerComp>(HubLvl.getPlayer()).ClearedDungeons;
  // Every dungeon on the way to the Troll Dungeon, but not the Blob Cave
  Cleared = {"old_sewers",   "arachnoth_nest",  "fungus_caves",
             "mystic_grove", "rat_pit",         "sewers",
             "rune_forge",   "arachnoth_brood", "grove_heart"};
  HubLvl.update(false);
  EXPECT_EQ(getNamesAtStandIn("final_gate"),
            std::vector<std::string>{"Sealed Gate"});

  clearDungeon("troll_dungeon");

  EXPECT_EQ(getNamesAtStandIn("final_gate"),
            std::vector<std::string>{"Open Gate"});
}

TEST_F(HubWorldTest, TheWorkBenchAppearsOnceTheArachnothNestIsCleared) {
  EXPECT_EQ(getNamesAtStandIn("work_bench"),
            std::vector<std::string>{"Empty Spot"});

  clearDungeon("old_sewers");
  EXPECT_EQ(getNamesAtStandIn("work_bench"),
            std::vector<std::string>{"Empty Spot"});

  clearDungeon("arachnoth_nest");
  EXPECT_EQ(getNamesAtStandIn("work_bench"),
            std::vector<std::string>{"Work Bench"});
}

} // namespace
