#include <gtest/gtest.h>
#include <rogue/Query/DataPaths.h>

namespace {

using rogue::query::DataPathOptions;
using rogue::query::resolveDataPaths;

TEST(DataPathsTest, DataDirectoryGivesEveryDatabase) {
  DataPathOptions Opts;
  Opts.DataDir = "data";
  const auto Paths = resolveDataPaths(Opts);
  EXPECT_EQ(Paths.ItemDb, std::filesystem::path("data/item_db.json"));
  EXPECT_EQ(Paths.EntityDb, std::filesystem::path("data/entity_db.json"));
  EXPECT_EQ(Paths.LevelDb, std::filesystem::path("data/level_db.json"));
  EXPECT_EQ(Paths.CraftingDb, std::filesystem::path("data/crafting_db.json"));
  EXPECT_EQ(Paths.SchemaDir, std::filesystem::path("data/schemas"));
}

TEST(DataPathsTest, GivenDatabaseTakesPrecedenceOverDataDirectory) {
  // As the loot viewer uses it: the real data with an edited item database
  DataPathOptions Opts;
  Opts.DataDir = "data";
  Opts.ItemDb = "/tmp/edited_items.json";
  const auto Paths = resolveDataPaths(Opts);
  EXPECT_EQ(Paths.ItemDb, std::filesystem::path("/tmp/edited_items.json"));
  EXPECT_EQ(Paths.EntityDb, std::filesystem::path("data/entity_db.json"));
  EXPECT_EQ(Paths.LevelDb, std::filesystem::path("data/level_db.json"));
  EXPECT_EQ(Paths.CraftingDb, std::filesystem::path("data/crafting_db.json"));
  EXPECT_EQ(Paths.SchemaDir, std::filesystem::path("data/schemas"));
}

TEST(DataPathsTest, EveryDatabaseGivenNeedsNoDataDirectory) {
  DataPathOptions Opts;
  Opts.ItemDb = "a/items.json";
  Opts.EntityDb = "b/entities.json";
  Opts.LevelDb = "c/levels.json";
  Opts.CraftingDb = "d/recipes.json";
  Opts.SchemaDir = "e";
  const auto Paths = resolveDataPaths(Opts);
  EXPECT_EQ(Paths.ItemDb, std::filesystem::path("a/items.json"));
  EXPECT_EQ(Paths.EntityDb, std::filesystem::path("b/entities.json"));
  EXPECT_EQ(Paths.LevelDb, std::filesystem::path("c/levels.json"));
  EXPECT_EQ(Paths.CraftingDb, std::filesystem::path("d/recipes.json"));
  EXPECT_EQ(Paths.SchemaDir, std::filesystem::path("e"));
}

TEST(DataPathsTest, MissingDatabasesWithoutDataDirectoryAreNamed) {
  DataPathOptions Opts;
  Opts.ItemDb = "items.json";
  Opts.LevelDb = "levels.json";
  try {
    resolveDataPaths(Opts);
    FAIL() << "expected std::invalid_argument";
  } catch (const std::invalid_argument &E) {
    EXPECT_EQ(std::string(E.what()),
              "Without --data every database is needed, missing: "
              "--entity-db, --crafting-db, --schemas");
  }
}

TEST(DataPathsTest, NothingGivenIsAnError) {
  EXPECT_THROW(resolveDataPaths(DataPathOptions{}), std::invalid_argument);
}

TEST(DataPathsTest, OverridesAreAnyDatabaseOrSchemaDirectory) {
  DataPathOptions Opts;
  Opts.DataDir = "data";
  EXPECT_FALSE(Opts.hasOverrides());
  Opts.SchemaDir = "schemas";
  EXPECT_TRUE(Opts.hasOverrides());
  Opts = DataPathOptions{};
  Opts.CraftingDb = "recipes.json";
  EXPECT_TRUE(Opts.hasOverrides());
}

} // namespace
