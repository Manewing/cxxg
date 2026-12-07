#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <rogue/Components/Level.h>
#include <rogue/Components/Player.h>
#include <rogue/Components/Transform.h>
#include <rogue/Context.h>
#include <rogue/ItemDatabase.h>
#include <rogue/Level.h>
#include <rogue/LevelDatabase.h>
#include <rogue/SaveGame.h>
#include <rogue/Serialization.h>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace {

/// A level with a start and the services a save is applied with
class SerializationTest : public ::testing::Test {
public:
  void SetUp() override {
    LevelDb.addDungeon("sewers", {});
    LevelDb.addDungeon("cave", {});
  }

  std::unique_ptr<rogue::Level> makeLevelWithPlayer() {
    auto Lvl = std::make_unique<rogue::Level>(0, ymir::Size2d<int>{3, 3});
    const auto Start = Lvl->Reg.create();
    Lvl->Reg.emplace<rogue::PositionComp>(Start, ymir::Point2d<int>{1, 1});
    Lvl->Reg.emplace<rogue::LevelStartComp>(Start);
    rogue::setService<const rogue::ItemDatabase>(Lvl->Reg, ItemDb);
    rogue::setService<const rogue::LevelDatabase>(Lvl->Reg, LevelDb);
    Lvl->createPlayer();
    return Lvl;
  }

  /// Saves \p From to a JSON file, loads it and applies it to \p To
  std::vector<std::string> saveAndLoad(rogue::Level &From, rogue::Level &To,
                                       const std::string &Name) {
    const auto SGI =
        rogue::SaveGameInfo::fromPath(Name + ".json", /*JSON=*/true);
    rogue::serialize::SaveGameSerializer::create(From).saveToFile(SGI);
    auto Loaded = rogue::serialize::SaveGameSerializer::loadFromFile(SGI);
    std::filesystem::remove(SGI.Path);
    return Loaded.apply(To);
  }

  static rogue::PlayerComp &getPlayer(rogue::Level &Lvl) {
    return Lvl.Reg.get<rogue::PlayerComp>(Lvl.getPlayer());
  }

  rogue::ItemDatabase ItemDb;
  rogue::LevelDatabase LevelDb;
};

TEST_F(SerializationTest, ClearedDungeonsAreSavedAndRestored) {
  auto Saved = makeLevelWithPlayer();
  getPlayer(*Saved).ClearedDungeons = {"sewers", "cave"};
  auto Loaded = makeLevelWithPlayer();

  const auto Warnings = saveAndLoad(*Saved, *Loaded, "cleared_dungeons");

  EXPECT_EQ(getPlayer(*Loaded).ClearedDungeons,
            (std::set<std::string>{"cave", "sewers"}));
  EXPECT_TRUE(Warnings.empty());
}

TEST_F(SerializationTest, UnknownClearedDungeonIsLeftOutWithAWarning) {
  auto Saved = makeLevelWithPlayer();
  getPlayer(*Saved).ClearedDungeons = {"sewers", "removed_dungeon"};
  auto Loaded = makeLevelWithPlayer();
  // A clear of the game before the load is not kept
  getPlayer(*Loaded).ClearedDungeons = {"cave"};

  const auto Warnings = saveAndLoad(*Saved, *Loaded, "unknown_dungeon");

  EXPECT_EQ(getPlayer(*Loaded).ClearedDungeons,
            (std::set<std::string>{"sewers"}));
  EXPECT_EQ(Warnings, (std::vector<std::string>{
                          "SaveGame: Ignoring unknown cleared dungeon: "
                          "removed_dungeon",
                      }));
}

TEST_F(SerializationTest, SaveOfAnOlderVersionFailsToLoadWithAClearMessage) {
  auto Saved = makeLevelWithPlayer();
  const auto SGI =
      rogue::SaveGameInfo::fromPath("older_version.bin", /*JSON=*/false);
  rogue::serialize::SaveGameSerializer::create(*Saved).saveToFile(SGI);
  // The cleared dungeons are written last, an empty set as its size in 8
  // bytes. Without them the file is a save from before they were added.
  std::filesystem::resize_file(SGI.Path, std::filesystem::file_size(SGI.Path) -
                                             sizeof(std::uint64_t));

  try {
    rogue::serialize::SaveGameSerializer::loadFromFile(SGI);
    ADD_FAILURE() << "Expected the older save to fail to load";
  } catch (const std::runtime_error &E) {
    EXPECT_THAT(E.what(),
                ::testing::HasSubstr("The save is from an older version of the "
                                     "game or damaged"));
  }
  std::filesystem::remove(SGI.Path);
}

} // namespace
