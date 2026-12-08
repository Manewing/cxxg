#include "DataDir.h"
#include <gtest/gtest.h>
#include <rogue/Components/Items.h>
#include <rogue/Components/Player.h>
#include <rogue/CraftingDatabase.h>
#include <rogue/CraftingHandler.h>
#include <rogue/GameConfig.h>
#include <rogue/ItemDatabase.h>
#include <rogue/NewPlayer.h>
#include <set>
#include <string>
#include <vector>

namespace {

const std::filesystem::path DataDir = rogue::test::getDataDir();

class NewPlayerTest : public ::testing::Test {
public:
  void SetUp() override {
    ItemDb = rogue::ItemDatabase::load(DataDir / "item_db.json");
    CraftingDb =
        rogue::CraftingDatabase::load(ItemDb, DataDir / "crafting_db.json");
    Crafter = rogue::CraftingHandler(ItemDb);
    // The player as the game creates it: an item that raises stats can
    // only be equipped by an entity that has stats
    Player = rogue::PlayerComp::createPlayer(Reg, "Player");
  }

  void setup() {
    rogue::setupNewPlayer(Reg, Player, Cfg, ItemDb, CraftingDb, Crafter);
  }

  std::set<std::string> getKnownRecipeNames() const {
    std::set<std::string> Names;
    for (const auto Id : Reg.get<rogue::PlayerComp>(Player).KnownRecipes) {
      Names.insert(CraftingDb.getRecipe(Id).getName());
    }
    return Names;
  }

protected:
  rogue::ItemDatabase ItemDb;
  rogue::CraftingDatabase CraftingDb;
  rogue::CraftingHandler Crafter;
  rogue::GameConfig Cfg;
  entt::registry Reg;
  entt::entity Player = entt::null;
};

TEST_F(NewPlayerTest, KnowsExactlyTheInitialRecipes) {
  Cfg.InitialRecipes = {"Leather", "Iron Ingot"};
  setup();
  EXPECT_EQ(getKnownRecipeNames(),
            (std::set<std::string>{"Iron Ingot", "Leather"}));
}

TEST_F(NewPlayerTest, KnowsNoRecipesWithoutInitialRecipes) {
  setup();
  EXPECT_EQ(getKnownRecipeNames(), std::set<std::string>{});
}

TEST_F(NewPlayerTest, UnknownInitialRecipeThrows) {
  Cfg.InitialRecipes = {"Leather", "No Such Recipe"};
  EXPECT_THROW(setup(), std::runtime_error);
}

TEST_F(NewPlayerTest, GetsTheInitialItemsAndEquipsWhatItCan) {
  Cfg.InitialItems = {{"Blueberry", 5}, {"Small Sword", 1}};
  setup();
  const auto &Inv = Reg.get<rogue::InventoryComp>(Player).Inv;
  EXPECT_EQ(Inv.getItemCount(ItemDb.getItemId("Blueberry")), 5u);
  EXPECT_EQ(Inv.getItemCount(ItemDb.getItemId("Small Sword")), 0u);
  const auto *Weapon = Reg.get<rogue::EquipmentComp>(Player).Equip.getEquipped(
      rogue::ItemType::Weapon);
  ASSERT_NE(Weapon, nullptr);
  EXPECT_EQ(Weapon->getName(), "Small Sword");
}

TEST_F(NewPlayerTest, LearningInitialRecipesKeepsTheRecipesItKnew) {
  // A loaded save knows recipes of its own; the starting ones are added
  auto &KnownRecipes = Reg.get<rogue::PlayerComp>(Player).KnownRecipes;
  KnownRecipes.insert(CraftingDb.getRecipeId("Wooden Bow"));
  KnownRecipes.insert(CraftingDb.getRecipeId("Leather"));
  Cfg.InitialRecipes = {"Leather", "Fire Stone"};

  rogue::learnInitialRecipes(Reg, Player, Cfg, CraftingDb);

  EXPECT_EQ(getKnownRecipeNames(),
            (std::set<std::string>{"Leather", "Fire Stone", "Wooden Bow"}));
}

TEST(GameConfigTest, InitialRecipesOfTheGameConfig) {
  const auto Cfg = rogue::GameConfig::load(DataDir / "game_config.json");
  EXPECT_EQ(
      Cfg.InitialRecipes,
      (std::vector<std::string>{"Leather", "Iron Ingot", "Minor Health Potion",
                                "Fire Stone", "Nature Brew", "Rune Dust"}));
}

TEST(GameConfigTest, InitialRecipesAreOptional) {
  const auto Cfg = rogue::GameConfig::load(DataDir / "test_game_config.json");
  EXPECT_EQ(Cfg.InitialRecipes, std::vector<std::string>{});
}

} // namespace
