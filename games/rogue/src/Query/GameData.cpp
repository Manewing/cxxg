#include <rogue/Query/GameData.h>

namespace rogue::query {

namespace {

std::filesystem::path schema(const DataPaths &Paths, const char *Name) {
  return Paths.SchemaDir / Name;
}

} // namespace

GameData::GameData(const DataPaths &Paths)
    : Paths(Paths), ItemDb([&Paths] {
        const auto Schema = schema(Paths, "item_db_schema.json");
        return ItemDatabase::load(Paths.ItemDb, &Schema);
      }()),
      EntityDb([this, &Paths] {
        const auto Schema = schema(Paths, "entity_db_schema.json");
        return EntityDatabase::load(ItemDb, Paths.EntityDb, &Schema);
      }()),
      LevelDb([&Paths] {
        const auto Schema = schema(Paths, "level_db_schema.json");
        return LevelDatabase::load(Paths.LevelDb, &Schema);
      }()),
      CraftingDb([this, &Paths] {
        const auto Schema = schema(Paths, "crafting_db_schema.json");
        return CraftingDatabase::load(ItemDb, Paths.CraftingDb, &Schema);
      }()) {}

} // namespace rogue::query
