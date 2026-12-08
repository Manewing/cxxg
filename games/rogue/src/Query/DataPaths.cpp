#include <rogue/Query/DataPaths.h>
#include <stdexcept>
#include <string>

namespace rogue::query {

bool DataPathOptions::hasOverrides() const {
  return ItemDb || EntityDb || LevelDb || CraftingDb || SchemaDir;
}

DataPaths resolveDataPaths(const DataPathOptions &Opts) {
  std::string Missing;
  auto Resolve = [&Opts,
                  &Missing](const std::optional<std::filesystem::path> &Given,
                            const char *FileName, const char *Option) {
    if (Given) {
      return *Given;
    }
    if (Opts.DataDir) {
      return *Opts.DataDir / FileName;
    }
    Missing += std::string(Missing.empty() ? "" : ", ") + Option;
    return std::filesystem::path();
  };

  DataPaths Paths;
  Paths.ItemDb = Resolve(Opts.ItemDb, DataFileNames::ItemDb, "--item-db");
  Paths.EntityDb =
      Resolve(Opts.EntityDb, DataFileNames::EntityDb, "--entity-db");
  Paths.LevelDb = Resolve(Opts.LevelDb, DataFileNames::LevelDb, "--level-db");
  Paths.CraftingDb =
      Resolve(Opts.CraftingDb, DataFileNames::CraftingDb, "--crafting-db");
  Paths.SchemaDir =
      Resolve(Opts.SchemaDir, DataFileNames::SchemaDir, "--schemas");
  if (!Missing.empty()) {
    throw std::invalid_argument("Without --data every database is needed, "
                                "missing: " +
                                Missing);
  }
  return Paths;
}

} // namespace rogue::query
