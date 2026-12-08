#include "DataDir.h"
#include <gtest/gtest.h>
#include <rogue/Query/GameData.h>
#include <rogue/Query/LootSources.h>
#include <rogue/Query/RecipeCost.h>

namespace {

TEST(QueryRecipeCostTest, OrbOfVitalityDownToItsMaterials) {
  rogue::query::DataPathOptions Opts;
  Opts.DataDir = rogue::test::getDataDir();
  const rogue::query::GameData Data(rogue::query::resolveDataPaths(Opts));
  auto Id = [&Data](const char *Name) { return Data.ItemDb.getItemId(Name); };

  // Nature Brew and Rune Stone drop too; crafting them is what the recipes
  // ask of a player who lacks them
  rogue::query::CraftChoice Choice;
  Choice.Dropped = rogue::query::getDroppedItems(Data.ItemDb, Data.EntityDb);
  Choice.Craft = {Id("Nature Brew"), Id("Rune Stone")};
  const auto Cost = rogue::query::getRecipeCost(
      Data.CraftingDb, Data.CraftingDb.getRecipeId("Orb of Vitality"), Choice);

  // The orb takes 5 Nature Brew, 3 Rune Stone, a Glass Vial and a Fire Stone
  // it gives back. A brew takes a vial, Arcane Liquid and four fruits; a
  // Rune Stone 4 Rune Dust and a Stone; the Fire Stone Rune Dust, Iron Scrap
  // and Stone.
  std::map<std::string, unsigned> Crafts;
  for (const auto &[Recipe, Count] : Cost.Crafts) {
    Crafts[Data.CraftingDb.getRecipe(Recipe).getName()] = Count;
  }
  EXPECT_EQ(Crafts, (std::map<std::string, unsigned>{{"Orb of Vitality", 1},
                                                     {"Nature Brew", 5},
                                                     {"Rune Stone", 3},
                                                     {"Fire Stone", 1}}));
  std::map<std::string, unsigned> Materials;
  for (const auto &[Item, Count] : Cost.Materials) {
    Materials[Data.ItemDb.getItemProto(Item).Name] = Count;
  }
  EXPECT_EQ(Materials, (std::map<std::string, unsigned>{{"Glass Vial", 6},
                                                        {"Arcane Liquid", 5},
                                                        {"Blueberry", 5},
                                                        {"Poison Berry", 5},
                                                        {"Dragon Fruit", 5},
                                                        {"Elder Flower", 5},
                                                        {"Rune Dust", 13},
                                                        {"Stone", 4},
                                                        {"Iron Scrap", 1}}));
  EXPECT_EQ(Cost.Kept, std::set<rogue::ItemProtoId>{Id("Fire Stone")});
  EXPECT_TRUE(Cost.Unobtainable.empty());
}

} // namespace
