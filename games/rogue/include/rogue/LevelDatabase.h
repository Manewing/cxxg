#ifndef ROGUE_LEVEL_DATABASE_H
#define ROGUE_LEVEL_DATABASE_H

#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace rogue {

/// Base container for holding level information
class LevelContainer {
public:
  struct LevelInfo {
    std::string WorldType;
    std::filesystem::path LevelConfig;
  };

public:
  virtual ~LevelContainer() = default;
  virtual const LevelInfo &getLevelInfo() const = 0;
};

/// Container holding information on a single level
class LevelInstance : public LevelContainer {
public:
  LevelInstance() = delete;
  LevelInstance(std::string WorldType, std::filesystem::path LevelConfig);
  const LevelInfo &getLevelInfo() const final;

private:
  LevelInfo Info;
};

/// Container holding information on a level table, allowing random selection of
/// levels
class LevelTable : public LevelContainer {
public:
  struct LevelSlot {
    /// Level container for the slot
    std::shared_ptr<LevelContainer> LC = nullptr;

    /// Weight for the slot
    int Weight = 0;
  };

public:
  static std::size_t getSlotForRoll(int Roll,
                                    const std::vector<LevelSlot> &Slots);
  static std::size_t rollForSlot(const std::vector<LevelSlot> &Slots);

public:
  LevelTable();
  explicit LevelTable(const std::vector<LevelSlot> &Slots);
  void reset(const std::vector<LevelSlot> &Slots);

  /// Return all slots in the table
  const std::vector<LevelSlot> &getSlots() const;

  /// Roll for a level and return the information
  const LevelInfo &getLevelInfo() const final;

private:
  std::vector<LevelSlot> Slots;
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
  LevelContainer::LevelInfo Level;
  /// The entrance is open from the start of the game
  bool StartUnlocked = false;
  /// What clearing the dungeon unlocks
  UnlockMap Unlocks;
};

/// Database containing configuration for all levels
class LevelDatabase {
public:
  static LevelDatabase load(const std::filesystem::path &LevelDbConfig);

public:
  const std::shared_ptr<LevelTable> &
  getLevelTable(const std::string &LevelName) const;

  const LevelContainer::LevelInfo &
  getLevelInfo(const std::string &LevelName) const;

  void addLevelTable(const std::string &LevelName,
                     std::shared_ptr<LevelTable> LC);

  /// Adds the dungeon \p Id, throws std::out_of_range if it exists already
  void addDungeon(const std::string &Id, DungeonInfo Info);

  bool hasDungeon(const std::string &Id) const;

  /// Throws std::out_of_range for an unknown dungeon
  const DungeonInfo &getDungeon(const std::string &Id) const;

  /// What is unlocked once the dungeons \p Cleared are cleared: the entrances
  /// open from the start and the unlocks of each cleared dungeon. Ids that
  /// name no dungeon are skipped, e.g. from a save of older data; check them
  /// with hasDungeon() to tell the player.
  UnlockMap getUnlocked(const std::set<std::string> &Cleared) const;

private:
  /// Throws if an entrance unlock names no dungeon
  void checkDungeonUnlocks() const;

private:
  std::map<std::string, std::shared_ptr<LevelTable>> LevelsByName;
  std::map<std::string, DungeonInfo> DungeonsById;
};

} // namespace rogue

#endif // ROGUE_LEVEL_DATABASE_H
