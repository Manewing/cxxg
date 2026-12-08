#ifndef ROGUE_LEVEL_DATABASE_H
#define ROGUE_LEVEL_DATABASE_H

#include <filesystem>
#include <map>
#include <set>
#include <string>

namespace rogue {

/// The game world and the level config a dungeon is built from
struct LevelInfo {
  std::string WorldType;
  std::filesystem::path LevelConfig;
};

/// What clearing a dungeon unlocks: the ids by kind of unlock, e.g.
/// {"entrance": {"fungus_caves"}, "hub": {"work_bench"}}
using UnlockMap = std::map<std::string, std::set<std::string>>;

/// A dungeon the player enters from the hub
struct DungeonInfo {
  /// Kind of unlock that opens the entrance of a dungeon, ids are dungeon ids
  static constexpr const char *EntranceUnlock = "entrance";
  /// Kind of unlock that reveals something in the hub, e.g. "work_bench"
  static constexpr const char *HubUnlock = "hub";

  std::string DisplayName;
  std::string Description;
  /// A boss waits at the end; the player is told so, but not which
  bool HasBoss = false;
  /// The game world and the level config it is built from
  LevelInfo Level;
  /// The entrance is open from the start of the game
  bool StartUnlocked = false;
  /// What clearing the dungeon unlocks
  UnlockMap Unlocks;
};

/// Database containing configuration for all levels
class LevelDatabase {
public:
  /// Loads the database, checked against \p SchemaPath or, if that is null,
  /// against the schema in "schemas" next to the file if there is one
  static LevelDatabase load(const std::filesystem::path &LevelDbConfig,
                            const std::filesystem::path *SchemaPath = nullptr);

public:
  /// Adds the dungeon \p Id, throws std::out_of_range if it exists already
  void addDungeon(const std::string &Id, DungeonInfo Info);

  bool hasDungeon(const std::string &Id) const;

  /// Throws std::out_of_range for an unknown dungeon
  const DungeonInfo &getDungeon(const std::string &Id) const;

  /// All dungeons by their id
  const std::map<std::string, DungeonInfo> &getDungeons() const;

  /// What is unlocked once the dungeons \p Cleared are cleared: the entrances
  /// open from the start and the unlocks of each cleared dungeon. Ids that
  /// name no dungeon are skipped, e.g. from a save of older data; check them
  /// with hasDungeon() to tell the player.
  UnlockMap getUnlocked(const std::set<std::string> &Cleared) const;

private:
  /// Throws if an entrance unlock names no dungeon
  void checkDungeonUnlocks() const;

private:
  std::map<std::string, DungeonInfo> DungeonsById;
};

} // namespace rogue

#endif // ROGUE_LEVEL_DATABASE_H
