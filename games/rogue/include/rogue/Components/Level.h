#ifndef ROGUE_COMPONENTS_LEVEL_H
#define ROGUE_COMPONENTS_LEVEL_H

#include <optional>
#include <rogue/Components/Visual.h>
#include <string>

namespace rogue {

struct LevelStartComp {
  static std::string getName() { return "LevelStart"; }
  int NextLevelId = -1;
};

struct LevelEndComp {
  static std::string getName() { return "LevelEnd"; }
  int NextLevelId = -1;
};

/// An entrance in the hub that leads into a dungeon of the level database
struct WorldEntryComp {
  std::string DungeonId;
};

/// A stand-in in the hub, e.g. a sealed arch or an empty spot, that the
/// UnlockSystem replaces once clearing dungeons unlocks it
struct UnlockComp {
  /// Kind of unlock as in the level database, e.g. "entrance" or "hub"
  std::string Kind;
  /// What is unlocked: a dungeon id for an entrance, e.g. "work_bench" else
  std::string Id;
  /// Name of the entity template that takes the place of this entity
  std::string Replacement;
};

struct DoorComp {
  static bool unlockDoor(entt::registry &Reg, const entt::entity &DoorEt,
                         const entt::entity &ActEt);
  static void openDoor(entt::registry &Reg, const entt::entity &Entity);
  static void closeDoor(entt::registry &Reg, const entt::entity &Entity);

  bool IsOpen = false;
  Tile OpenTile;
  Tile ClosedTile;
  std::optional<int> KeyId;
  std::size_t ActionIdx = -1UL;

  bool hasLock() const { return KeyId.has_value(); }
  bool isLocked() const { return hasLock() && !IsOpen; }

  template <class Archive> void serialize(Archive &Ar) {
    Ar(IsOpen, OpenTile, ClosedTile, KeyId, ActionIdx);
  }
};

} // namespace rogue

#endif // #ifndef ROGUE_COMPONENTS_LEVEL_H
