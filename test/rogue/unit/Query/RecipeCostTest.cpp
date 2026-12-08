#include <gtest/gtest.h>
#include <rogue/CraftingDatabase.h>
#include <rogue/Query/RecipeCost.h>

namespace {

using rogue::CraftingRecipe;
using rogue::CraftingRecipeId;
using rogue::ItemProtoId;
using Items = std::map<ItemProtoId, unsigned>;
using Crafts = std::map<CraftingRecipeId, unsigned>;

// Items of the tests
const ItemProtoId Stone(1), Dust(2), Log(3), Brick(4), Wall(5), Kiln(6), Gem(7),
    Tower(8), Dye(9);

std::vector<ItemProtoId> list(std::initializer_list<ItemProtoId> Ids) {
  return Ids;
}

/// Crafts what the recipes make, unless it is in \p Dropped
rogue::query::CraftChoice dropped(std::set<ItemProtoId> Dropped) {
  rogue::query::CraftChoice Choice;
  Choice.Dropped = std::move(Dropped);
  return Choice;
}

/// Recipes in the order given, with ids from 0
rogue::CraftingDatabase recipes(const std::vector<CraftingRecipe> &List) {
  rogue::CraftingDatabase Db;
  for (const auto &Recipe : List) {
    Db.addRecipe(Recipe);
  }
  return Db;
}

TEST(RecipeCostTest, DroppedIngredientsAreMaterials) {
  const auto Db = recipes({{"Brick", list({Stone, Stone, Dust}), {Brick}}});
  const auto Cost = rogue::query::getRecipeCost(Db, CraftingRecipeId(0),
                                                dropped({Stone, Dust}));
  EXPECT_EQ(Cost.Crafts, (Crafts{{CraftingRecipeId(0), 1}}));
  EXPECT_EQ(Cost.Materials, (Items{{Stone, 2}, {Dust, 1}}));
  EXPECT_TRUE(Cost.Kept.empty());
  EXPECT_TRUE(Cost.Unobtainable.empty());
  EXPECT_TRUE(Cost.AlsoCraftable.empty());
}

TEST(RecipeCostTest, NeedsAreAddedUpBeforeCraftsAreRoundedUp) {
  // One craft gives two bricks; the wall needs one brick and the tower one
  // brick and a wall: two bricks, one craft
  const auto Db =
      recipes({{"Brick", list({Stone, Stone}), list({Brick, Brick})},
               {"Wall", list({Brick, Log}), {Wall}},
               {"Tower", list({Wall, Brick}), {Tower}}});
  const auto Cost = rogue::query::getRecipeCost(Db, CraftingRecipeId(2),
                                                dropped({Stone, Log}));
  EXPECT_EQ(Cost.Crafts, (Crafts{{CraftingRecipeId(0), 1},
                                 {CraftingRecipeId(1), 1},
                                 {CraftingRecipeId(2), 1}}));
  EXPECT_EQ(Cost.Materials, (Items{{Stone, 2}, {Log, 1}}));
}

TEST(RecipeCostTest, KeptItemThatDoesNotDropIsCraftedOnce) {
  // The kiln is given back by each brick; it is needed once, not per brick
  const auto Db = recipes({{"Kiln", list({Stone, Stone}), {Kiln}},
                           {"Brick", list({Kiln, Dust}), list({Kiln, Brick})},
                           {"Wall", list({Brick, Brick, Brick}), {Wall}}});
  const auto Cost = rogue::query::getRecipeCost(Db, CraftingRecipeId(2),
                                                dropped({Stone, Dust}));
  EXPECT_EQ(Cost.Crafts, (Crafts{{CraftingRecipeId(0), 1},
                                 {CraftingRecipeId(1), 3},
                                 {CraftingRecipeId(2), 1}}));
  EXPECT_EQ(Cost.Materials, (Items{{Stone, 2}, {Dust, 3}}));
  EXPECT_EQ(Cost.Kept, std::set<ItemProtoId>{Kiln});
}

TEST(RecipeCostTest, KeptItemThatDropsIsNotCrafted) {
  const auto Db = recipes({{"Kiln", list({Stone, Stone}), {Kiln}},
                           {"Brick", list({Kiln, Dust}), list({Kiln, Brick})}});
  const auto Cost = rogue::query::getRecipeCost(Db, CraftingRecipeId(1),
                                                dropped({Stone, Dust, Kiln}));
  EXPECT_EQ(Cost.Crafts, (Crafts{{CraftingRecipeId(1), 1}}));
  EXPECT_EQ(Cost.Materials, (Items{{Dust, 1}}));
  EXPECT_EQ(Cost.Kept, std::set<ItemProtoId>{Kiln});
}

TEST(RecipeCostTest, DroppedItemIsAMaterialThoughARecipeMakesIt) {
  const auto Db = recipes({{"Dust", list({Gem, Gem}), list({Dust, Dust})},
                           {"Brick", list({Dust, Stone}), {Brick}}});
  const auto Cost = rogue::query::getRecipeCost(Db, CraftingRecipeId(1),
                                                dropped({Dust, Stone, Gem}));
  EXPECT_EQ(Cost.Crafts, (Crafts{{CraftingRecipeId(1), 1}}));
  EXPECT_EQ(Cost.Materials, (Items{{Dust, 1}, {Stone, 1}}));
  EXPECT_EQ(Cost.AlsoCraftable, (std::map<ItemProtoId, CraftingRecipeId>{
                                    {Dust, CraftingRecipeId(0)}}));
}

TEST(RecipeCostTest, IngredientNeitherDroppedNorMadeIsUnobtainable) {
  const auto Db = recipes({{"Brick", list({Stone, Dye}), {Brick}}});
  const auto Cost =
      rogue::query::getRecipeCost(Db, CraftingRecipeId(0), dropped({Stone}));
  EXPECT_EQ(Cost.Materials, (Items{{Stone, 1}, {Dye, 1}}));
  EXPECT_EQ(Cost.Unobtainable, std::set<ItemProtoId>{Dye});
}

TEST(RecipeCostTest, RecipesThatNeedEachOtherThrow) {
  const auto Db = recipes({{"Brick", list({Wall, Stone}), {Brick}},
                           {"Wall", list({Brick, Stone}), {Wall}},
                           {"Tower", list({Wall, Stone}), {Tower}}});
  EXPECT_THROW(
      rogue::query::getRecipeCost(Db, CraftingRecipeId(2), dropped({Stone})),
      std::runtime_error);
}

TEST(RecipeCostTest, DroppedItemIsCraftedWhenAskedFor) {
  const auto Db = recipes({{"Dust", list({Gem, Gem}), list({Dust, Dust})},
                           {"Brick", list({Dust, Stone}), {Brick}}});
  rogue::query::CraftChoice Choice;
  Choice.Dropped = {Dust, Stone, Gem};
  Choice.Craft = {Dust};
  const auto Cost =
      rogue::query::getRecipeCost(Db, CraftingRecipeId(1), Choice);
  EXPECT_EQ(Cost.Crafts,
            (Crafts{{CraftingRecipeId(0), 1}, {CraftingRecipeId(1), 1}}));
  EXPECT_EQ(Cost.Materials, (Items{{Gem, 2}, {Stone, 1}}));
  EXPECT_TRUE(Cost.AlsoCraftable.empty());
}

TEST(RecipeCostTest, CraftAllCraftsEveryItemARecipeMakes) {
  const auto Db = recipes({{"Dust", list({Gem, Gem}), list({Dust, Dust})},
                           {"Brick", list({Dust, Stone}), {Brick}},
                           {"Wall", list({Brick, Dust, Dust}), {Wall}}});
  rogue::query::CraftChoice Choice;
  Choice.Dropped = {Dust, Stone, Gem, Brick};
  Choice.CraftAll = true;
  const auto Cost =
      rogue::query::getRecipeCost(Db, CraftingRecipeId(2), Choice);
  // Three dust in all, two crafts of two
  EXPECT_EQ(Cost.Crafts, (Crafts{{CraftingRecipeId(0), 2},
                                 {CraftingRecipeId(1), 1},
                                 {CraftingRecipeId(2), 1}}));
  EXPECT_EQ(Cost.Materials, (Items{{Gem, 4}, {Stone, 1}}));
}

} // namespace
