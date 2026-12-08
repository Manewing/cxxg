#ifndef ROGUE_QUERY_DATA_PATHS_H
#define ROGUE_QUERY_DATA_PATHS_H

#include <filesystem>
#include <optional>

namespace rogue::query {

/// The data a query reads, as given on the command line: a data directory,
/// files that replace single databases, or both
struct DataPathOptions {
  /// Directory with all databases and their schemas, e.g. the build's data
  std::optional<std::filesystem::path> DataDir;
  std::optional<std::filesystem::path> ItemDb;
  std::optional<std::filesystem::path> EntityDb;
  std::optional<std::filesystem::path> LevelDb;
  std::optional<std::filesystem::path> CraftingDb;
  /// Directory with the schemas, by default "schemas" in the data directory
  std::optional<std::filesystem::path> SchemaDir;

  /// True if any database or schema directory is given on its own
  bool hasOverrides() const;
};

/// The files every query loads its data from
struct DataPaths {
  std::filesystem::path ItemDb;
  std::filesystem::path EntityDb;
  std::filesystem::path LevelDb;
  std::filesystem::path CraftingDb;
  std::filesystem::path SchemaDir;
};

/// File names of the databases in a data directory
struct DataFileNames {
  static constexpr const char *ItemDb = "item_db.json";
  static constexpr const char *EntityDb = "entity_db.json";
  static constexpr const char *LevelDb = "level_db.json";
  static constexpr const char *CraftingDb = "crafting_db.json";
  static constexpr const char *SchemaDir = "schemas";
};

/// Resolves the files to load: the data directory gives every database, a
/// database given on its own takes precedence. Throws std::invalid_argument
/// naming what is missing if, without a data directory, not every database
/// and the schema directory are given.
DataPaths resolveDataPaths(const DataPathOptions &Opts);

} // namespace rogue::query

#endif // #ifndef ROGUE_QUERY_DATA_PATHS_H
