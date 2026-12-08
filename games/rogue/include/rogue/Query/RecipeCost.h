#ifndef ROGUE_QUERY_RECIPE_COST_H
#define ROGUE_QUERY_RECIPE_COST_H

#include <map>
#include <rogue/Types.h>
#include <set>

namespace rogue {
class CraftingDatabase;
} // namespace rogue

namespace rogue::query {

/// What crafting a recipe once takes, down to the materials found in the
/// dungeons
struct RecipeCost {
  /// How often each recipe is crafted, the recipe itself included
  std::map<CraftingRecipeId, unsigned> Crafts;
  /// Materials used up, by item
  std::map<ItemProtoId, unsigned> Materials;
  /// Items a recipe gives back, e.g. a Fire Stone: one is needed on hand.
  /// A kept item that no loot drops is crafted once.
  std::set<ItemProtoId> Kept;
  /// Materials that neither drop nor are made by a recipe
  std::set<ItemProtoId> Unobtainable;
  /// Materials that drop but that a recipe could also make, with the recipe
  std::map<ItemProtoId, CraftingRecipeId> AlsoCraftable;
};

/// Which ingredients are crafted instead of found
struct CraftChoice {
  /// Items found in the dungeons; they are materials unless crafted
  std::set<ItemProtoId> Dropped;
  /// Dropped items to craft all the same
  std::set<ItemProtoId> Craft;
  /// Craft every item a recipe makes, dropped or not
  bool CraftAll = false;
};

/// Expands \p Recipe down to materials. An ingredient is crafted by the
/// first recipe that makes more of it than it takes, unless it is dropped and
/// \p Choice does not ask to craft it; else it is a material. Needs of an
/// item are added up before its crafts are rounded up. Throws
/// std::runtime_error for recipes that need each other.
RecipeCost getRecipeCost(const CraftingDatabase &CraftingDb,
                         CraftingRecipeId Recipe, const CraftChoice &Choice);

} // namespace rogue::query

#endif // #ifndef ROGUE_QUERY_RECIPE_COST_H
