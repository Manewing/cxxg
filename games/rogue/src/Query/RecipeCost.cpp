#include <functional>
#include <rogue/CraftingDatabase.h>
#include <rogue/Query/RecipeCost.h>
#include <stdexcept>
#include <vector>

namespace rogue::query {

namespace {

/// How much of each item one craft of a recipe uses up (positive) or makes
/// (negative); an item it gives back has 0
std::map<ItemProtoId, int> getNetUse(const CraftingRecipe &Recipe) {
  std::map<ItemProtoId, int> Net;
  for (const auto Id : Recipe.getRequiredItems()) {
    ++Net[Id];
  }
  for (const auto Id : Recipe.getResultItems()) {
    --Net[Id];
  }
  return Net;
}

/// Items given back by a recipe, needed but not used up
std::set<ItemProtoId> getKept(const CraftingRecipe &Recipe) {
  std::set<ItemProtoId> Kept;
  const auto Net = getNetUse(Recipe);
  for (const auto Id : Recipe.getRequiredItems()) {
    if (Net.at(Id) == 0) {
      Kept.insert(Id);
    }
  }
  return Kept;
}

class Expander {
public:
  Expander(const CraftingDatabase &CraftingDb, const CraftChoice &Choice)
      : CraftingDb(CraftingDb), Choice(Choice) {
    for (const auto &[Id, Recipe] : CraftingDb.getRecipes()) {
      for (const auto &[ItId, Net] : getNetUse(Recipe)) {
        if (Net < 0) {
          // The first recipe that makes the item
          MakingRecipe.emplace(ItId, Id);
        }
      }
    }
  }

  /// Crafts \p Recipe once and everything it needs, with \p Extra needed on
  /// top, e.g. kept items to craft once
  RecipeCost expand(CraftingRecipeId Recipe,
                    const std::map<ItemProtoId, unsigned> &Extra) const {
    RecipeCost Cost;
    Cost.Crafts[Recipe] = 1;
    std::map<ItemProtoId, unsigned> Needs = Extra;
    addNeeds(Recipe, 1, Needs, Cost);

    // Craft an item only when all needs of it are known: visit the items
    // after every item that needs them
    std::vector<ItemProtoId> Order;
    std::map<ItemProtoId, int> State; // 1 visiting, 2 done
    std::function<void(ItemProtoId)> Visit = [&](ItemProtoId Id) {
      if (State[Id] == 2) {
        return;
      }
      if (State[Id] == 1) {
        throw std::runtime_error("Recipes need each other");
      }
      State[Id] = 1;
      if (const auto *Making = getCrafting(Id)) {
        for (const auto &[Ingredient, Net] :
             getNetUse(CraftingDb.getRecipe(*Making))) {
          if (Net > 0) {
            Visit(Ingredient);
          }
        }
      }
      State[Id] = 2;
      Order.push_back(Id);
    };
    for (const auto &[Id, Count] : Needs) {
      Visit(Id);
    }

    for (auto It = Order.rbegin(); It != Order.rend(); ++It) {
      const auto Id = *It;
      const auto Need = Needs[Id];
      if (Need == 0) {
        continue;
      }
      if (const auto *Making = getCrafting(Id)) {
        const auto Made = static_cast<unsigned>(
            -getNetUse(CraftingDb.getRecipe(*Making)).at(Id));
        const auto Crafts = (Need + Made - 1) / Made;
        Cost.Crafts[*Making] += Crafts;
        addNeeds(*Making, Crafts, Needs, Cost);
        continue;
      }
      Cost.Materials[Id] += Need;
      if (!Choice.Dropped.count(Id)) {
        Cost.Unobtainable.insert(Id);
      } else if (const auto Recipe = MakingRecipe.find(Id);
                 Recipe != MakingRecipe.end()) {
        Cost.AlsoCraftable[Id] = Recipe->second;
      }
    }
    return Cost;
  }

  /// The recipe that crafts \p Id, null if it drops or no recipe makes it
  const CraftingRecipeId *getCrafting(ItemProtoId Id) const {
    if (Choice.Dropped.count(Id) && !Choice.CraftAll &&
        !Choice.Craft.count(Id)) {
      return nullptr;
    }
    const auto It = MakingRecipe.find(Id);
    return It == MakingRecipe.end() ? nullptr : &It->second;
  }

private:
  void addNeeds(CraftingRecipeId Recipe, unsigned Crafts,
                std::map<ItemProtoId, unsigned> &Needs,
                RecipeCost &Cost) const {
    const auto &R = CraftingDb.getRecipe(Recipe);
    for (const auto &[Id, Net] : getNetUse(R)) {
      if (Net > 0) {
        Needs[Id] += Crafts * static_cast<unsigned>(Net);
      }
    }
    const auto Kept = getKept(R);
    Cost.Kept.insert(Kept.begin(), Kept.end());
  }

  const CraftingDatabase &CraftingDb;
  const CraftChoice &Choice;
  std::map<ItemProtoId, CraftingRecipeId> MakingRecipe;
};

} // namespace

RecipeCost getRecipeCost(const CraftingDatabase &CraftingDb,
                         CraftingRecipeId Recipe, const CraftChoice &Choice) {
  const Expander Exp(CraftingDb, Choice);
  // A kept item that has to be crafted is crafted once; crafting it can
  // need further kept items, so repeat until no new one comes up
  std::map<ItemProtoId, unsigned> Extra;
  for (;;) {
    auto Cost = Exp.expand(Recipe, Extra);
    bool Added = false;
    for (const auto Id : Cost.Kept) {
      if (Exp.getCrafting(Id) && !Extra.count(Id)) {
        Extra[Id] = 1;
        Added = true;
      }
    }
    if (!Added) {
      return Cost;
    }
  }
}

} // namespace rogue::query
