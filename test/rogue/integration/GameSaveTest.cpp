#include "DataDir.h"
#include <cxxg/Screen.h>
#include <gtest/gtest.h>
#include <rogue/CraftingDatabase.h>
#include <rogue/Game.h>
#include <rogue/GameConfig.h>
#include <rogue/ItemDatabase.h>
#include <rogue/SaveGame.h>
#include <rogue/Serialization.h>

#include <filesystem>
#include <set>
#include <sstream>
#include <string>

namespace {

const std::filesystem::path DataDir = rogue::test::getDataDir();

/// Runs whole games with the real data, saving and loading through the
/// game's own functions
class GameSaveTest : public ::testing::Test {
public:
  void SetUp() override {
    SaveDir = std::filesystem::path(::testing::TempDir()) / "rogue_game_save";
    std::filesystem::remove_all(SaveDir);
    std::filesystem::create_directories(SaveDir);
  }

  void TearDown() override { std::filesystem::remove_all(SaveDir); }

  rogue::SaveGameInfo getSave(const std::string &Name) const {
    return rogue::SaveGameInfo::fromPath(SaveDir / (Name + ".json"),
                                         /*JSON=*/true);
  }

  /// The names of the recipes the player knows in the save
  std::set<std::string>
  getKnownRecipeNames(const rogue::SaveGameInfo &SGI) const {
    const auto Save = rogue::serialize::SaveGameSerializer::loadFromFile(SGI);
    EXPECT_EQ(Save.getPlayerInfos().size(), 1U);
    std::set<std::string> Names;
    for (const auto &[Id, PI] : Save.getPlayerInfos()) {
      for (const auto RecipeId : PI.KnownRecipes) {
        Names.insert(CraftingDb.getRecipe(RecipeId).getName());
      }
    }
    return Names;
  }

  std::filesystem::path SaveDir;
  rogue::GameConfig Cfg = rogue::GameConfig::load(DataDir / "game_config.json");
  rogue::ItemDatabase ItemDb =
      rogue::ItemDatabase::load(DataDir / "item_db.json");
  rogue::CraftingDatabase CraftingDb =
      rogue::CraftingDatabase::load(ItemDb, DataDir / "crafting_db.json");
  std::stringstream Out;
  cxxg::Screen Scr{cxxg::types::Size{80, 24}, Out, false};
};

TEST_F(GameSaveTest, LoadedSaveLearnsTheStartingRecipesItLacks) {
  // A save from a game that started with other recipes than today's config
  auto OldCfg = Cfg;
  OldCfg.InitialRecipes = {"Leather", "Wooden Bow"};
  {
    rogue::Game OldGame(Scr, OldCfg);
    OldGame.initialize(/*BufferedInput=*/true);
    OldGame.storeSaveGame(getSave("old"));
  }
  ASSERT_EQ(getKnownRecipeNames(getSave("old")),
            (std::set<std::string>{"Leather", "Wooden Bow"}));

  rogue::Game NewGame(Scr, Cfg);
  NewGame.initialize(/*BufferedInput=*/true);
  NewGame.loadSaveGame(getSave("old"));
  NewGame.storeSaveGame(getSave("loaded"));

  // Today's starting recipes are added, the save's own recipes are kept
  EXPECT_EQ(getKnownRecipeNames(getSave("loaded")),
            (std::set<std::string>{"Leather", "Iron Ingot",
                                   "Minor Health Potion", "Fire Stone",
                                   "Nature Brew", "Rune Dust", "Wooden Bow"}));
}

} // namespace
