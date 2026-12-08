#ifndef ROGUE_CRAFTING_DATABASE_H
#define ROGUE_CRAFTING_DATABASE_H

#include <filesystem>
#include <map>
#include <rogue/Types.h>
#include <vector>

namespace rogue {
class ItemDatabase;
}

namespace rogue {

class CraftingRecipe {
public:
  CraftingRecipe(std::string Name, std::vector<ItemProtoId> RequiredItems,
                 std::vector<ItemProtoId> ResultItems)
      : Name(std::move(Name)), RequiredItems(std::move(RequiredItems)),
        ResultItems(std::move(ResultItems)) {}

  const std::string &getName() const { return Name; }
  const std::vector<ItemProtoId> &getRequiredItems() const {
    return RequiredItems;
  }
  const std::vector<ItemProtoId> &getResultItems() const { return ResultItems; }

private:
  std::string Name;
  std::vector<ItemProtoId> RequiredItems;
  std::vector<ItemProtoId> ResultItems;
};

class CraftingDatabase {
public:
  /// Loads the database, checked against \p SchemaPath or, if that is null,
  /// against the schema in "schemas" next to the file
  static CraftingDatabase
  load(const ItemDatabase &ItemDb,
       const std::filesystem::path &CraftingDbConfig,
       const std::filesystem::path *SchemaPath = nullptr);

public:
  CraftingDatabase() = default;
  explicit CraftingDatabase(std::map<CraftingRecipeId, CraftingRecipe> Recipes)
      : Recipes(std::move(Recipes)) {}

  CraftingRecipeId getRecipeId(const std::string &Name) const;
  const CraftingRecipe &getRecipe(CraftingRecipeId Id) const;

  const std::map<CraftingRecipeId, CraftingRecipe> &getRecipes() const;
  /// Adds \p Recipe with the next id, its position in crafting_db.yaml. Save
  /// games store these ids, so new recipes go at the end of the file.
  void addRecipe(const CraftingRecipe &Recipe);

private:
  std::map<std::string, CraftingRecipeId> RecipeNameToId;
  std::map<CraftingRecipeId, CraftingRecipe> Recipes;
};

} // namespace rogue

#endif // #ifndef ROGUE_CRAFTING_DATABASE_H
