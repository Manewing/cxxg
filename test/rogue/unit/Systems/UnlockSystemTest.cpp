#include <fstream>
#include <gtest/gtest.h>
#include <rogue/Components/Level.h>
#include <rogue/Components/Player.h>
#include <rogue/Components/Transform.h>
#include <rogue/Components/Visual.h>
#include <rogue/Context.h>
#include <rogue/EntityDatabase.h>
#include <rogue/ItemDatabase.h>
#include <rogue/Level.h>
#include <rogue/LevelDatabase.h>
#include <rogue/SaveGame.h>
#include <rogue/Serialization.h>

#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <utility>

namespace {

using Placed = std::multimap<std::string, std::pair<int, int>>;

/// A hub with three stand-ins: the sealed Sewers, open from the start, the
/// sealed Cave, which clearing the Sewers opens, and the empty spot of the
/// bench, which clearing the Sewers reveals
class UnlockSystemTest : public ::testing::Test {
public:
  void SetUp() override {
    rogue::DungeonInfo Sewers;
    Sewers.StartUnlocked = true;
    Sewers.Unlocks = {{"entrance", {"cave"}}, {"hub", {"work_bench"}}};
    LevelDb.addDungeon("sewers", Sewers);
    LevelDb.addDungeon("cave", {});

    std::ofstream("unlock_entity_db.json") << R"({
      "entity_templates": [
        { "name": "sewers_seal", "display_name": "sewers_seal",
          "assemblers": { "position": true, "unlock": {
            "type": "entrance", "id": "sewers",
            "replacement": "sewers_entrance" } } },
        { "name": "sewers_entrance", "display_name": "sewers_entrance",
          "assemblers": { "position": true } },
        { "name": "cave_seal", "display_name": "cave_seal",
          "assemblers": { "position": true, "unlock": {
            "type": "entrance", "id": "cave",
            "replacement": "cave_entrance" } } },
        { "name": "cave_entrance", "display_name": "cave_entrance",
          "assemblers": { "position": true } },
        { "name": "bench_spot", "display_name": "bench_spot",
          "assemblers": { "position": true, "unlock": {
            "type": "hub", "id": "work_bench",
            "replacement": "bench" } } },
        { "name": "bench", "display_name": "bench",
          "assemblers": { "position": true } }
      ]
    })";
    EntityDb = rogue::EntityDatabase::load(ItemDb, "unlock_entity_db.json");
    std::filesystem::remove("unlock_entity_db.json");
  }

  /// The hub with the stand-ins and, if \p WithPlayer, the player
  std::unique_ptr<rogue::Level> makeHub(bool WithPlayer) {
    auto Lvl = std::make_unique<rogue::Level>(0, ymir::Size2d<int>{5, 5});
    rogue::setService<const rogue::ItemDatabase>(Lvl->Reg, ItemDb);
    rogue::setService<const rogue::EntityDatabase>(Lvl->Reg, EntityDb);
    rogue::setService<const rogue::LevelDatabase>(Lvl->Reg, LevelDb);
    const auto Start = Lvl->Reg.create();
    Lvl->Reg.emplace<rogue::PositionComp>(Start, ymir::Point2d<int>{0, 0});
    Lvl->Reg.emplace<rogue::LevelStartComp>(Start);
    place(*Lvl, "sewers_seal", {1, 1});
    place(*Lvl, "cave_seal", {2, 1});
    place(*Lvl, "bench_spot", {3, 3});
    if (WithPlayer) {
      Lvl->createPlayer();
    }
    return Lvl;
  }

  void place(rogue::Level &Lvl, const std::string &Name,
             ymir::Point2d<int> Pos) {
    rogue::EntityFactory Factory(Lvl.Reg, EntityDb);
    const auto Et = Factory.createEntity(EntityDb.getEntityTemplateId(Name));
    Lvl.Reg.get<rogue::PositionComp>(Et).Pos = Pos;
  }

  static void setCleared(rogue::Level &Lvl, std::set<std::string> Cleared) {
    Lvl.Reg.get<rogue::PlayerComp>(Lvl.getPlayer()).ClearedDungeons =
        std::move(Cleared);
  }

  /// The entities from the templates and their positions, the player and the
  /// level start left out
  static Placed getPlaced(rogue::Level &Lvl) {
    Placed Result;
    for (const auto &[Et, NC, PC] :
         Lvl.Reg.view<rogue::NameComp, rogue::PositionComp>().each()) {
      if (Lvl.hasPlayer() && Et == Lvl.getPlayer()) {
        continue;
      }
      Result.emplace(NC.Name, std::make_pair(PC.Pos.X, PC.Pos.Y));
    }
    return Result;
  }

  rogue::ItemDatabase ItemDb;
  rogue::EntityDatabase EntityDb;
  rogue::LevelDatabase LevelDb;
};

TEST_F(UnlockSystemTest, WithNothingClearedOnlyTheStartEntranceOpens) {
  auto Hub = makeHub(/*WithPlayer=*/true);

  Hub->update(false);

  EXPECT_EQ(getPlaced(*Hub), (Placed{
                                 {"sewers_entrance", {1, 1}},
                                 {"cave_seal", {2, 1}},
                                 {"bench_spot", {3, 3}},
                             }));
}

TEST_F(UnlockSystemTest, AClearReplacesWhatItUnlocksInPlace) {
  auto Hub = makeHub(/*WithPlayer=*/true);
  setCleared(*Hub, {"sewers"});

  Hub->update(false);

  EXPECT_EQ(getPlaced(*Hub), (Placed{
                                 {"sewers_entrance", {1, 1}},
                                 {"cave_entrance", {2, 1}},
                                 {"bench", {3, 3}},
                             }));
}

TEST_F(UnlockSystemTest, AClearOfAnotherDungeonUnlocksNothingHere) {
  auto Hub = makeHub(/*WithPlayer=*/true);
  // The cave unlocks nothing, its own seal stays until the sewers are cleared
  setCleared(*Hub, {"cave"});

  Hub->update(true);

  EXPECT_EQ(getPlaced(*Hub), (Placed{
                                 {"sewers_entrance", {1, 1}},
                                 {"cave_seal", {2, 1}},
                                 {"bench_spot", {3, 3}},
                             }));
}

TEST_F(UnlockSystemTest, WithoutThePlayerNothingIsReplaced) {
  // The hub while the player is in a dungeon
  auto Hub = makeHub(/*WithPlayer=*/false);

  Hub->update(false);

  EXPECT_EQ(getPlaced(*Hub), (Placed{
                                 {"sewers_seal", {1, 1}},
                                 {"cave_seal", {2, 1}},
                                 {"bench_spot", {3, 3}},
                             }));
}

TEST_F(UnlockSystemTest, ClearsFromALoadedSaveReplaceStandIns) {
  auto Saved = makeHub(/*WithPlayer=*/true);
  setCleared(*Saved, {"sewers"});
  const auto SGI =
      rogue::SaveGameInfo::fromPath("unlock_save.json", /*JSON=*/true);
  rogue::serialize::SaveGameSerializer::create(*Saved).saveToFile(SGI);

  // As when loading: a new hub with the stand-ins, then the save
  auto Loaded = makeHub(/*WithPlayer=*/true);
  rogue::serialize::SaveGameSerializer::loadFromFile(SGI).apply(*Loaded);
  std::filesystem::remove(SGI.Path);
  Loaded->update(false);

  EXPECT_EQ(getPlaced(*Loaded), (Placed{
                                    {"sewers_entrance", {1, 1}},
                                    {"cave_entrance", {2, 1}},
                                    {"bench", {3, 3}},
                                }));
}

} // namespace
