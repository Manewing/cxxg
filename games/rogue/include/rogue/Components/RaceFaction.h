#ifndef ROGUE_COMPONENTS_RACE_FACTION_H
#define ROGUE_COMPONENTS_RACE_FACTION_H

#include <entt/entt.hpp>
#include <optional>
#include <string_view>
#include <ymir/Enum.hpp>

namespace rogue {

enum class FactionKind { None = 0x0, Nature = 0x1, Enemy = 0x2, Player = 0x4 };

FactionKind getFaction(std::string_view Name);

struct FactionComp {
  FactionKind Faction = FactionKind::Nature;
};

/// Whom an effect reaches, seen from the entity that uses it, so the same
/// skill works for the player and for enemies. The groups are bits; a mask
/// holds any combination of them.
enum class TargetGroup : unsigned {
  None = 0x0,
  /// The entity that uses the effect
  Self = 0x1,
  /// The other entities of its faction
  Allies = 0x2,
  /// Every other entity, also one without a faction
  Others = 0x4,
  All = Self | Allies | Others
};

/// True if \p Mask holds every bit of \p Group
constexpr bool contains(TargetGroup Mask, TargetGroup Group) {
  return (static_cast<unsigned>(Mask) & static_cast<unsigned>(Group)) ==
         static_cast<unsigned>(Group);
}

/// Returns the group of its name in the game data: "self", "allies" or
/// "others"
/// \throws std::runtime_error for any other name
TargetGroup getTargetGroup(std::string_view Name);

/// Returns the group \p Target belongs to, seen from \p Source. The factions
/// are passed in, so damage can keep its source's faction after the source is
/// gone. Without a faction on either side the target counts as other.
TargetGroup getTargetGroup(entt::entity Source,
                           std::optional<FactionKind> SourceFaction,
                           entt::entity Target,
                           std::optional<FactionKind> TargetFaction);

enum class RaceKind {
  None = 0x0,
  Human = 0x1,
  Elf = 0x2,
  Dwarf = 0x4,
  Orc = 0x8,
  Troll = 0x10,
  Goblin = 0x20,
  Undead = 0x40,
  Creature = 0x80,
  Dummy = 0x100,
  Construct = 0x200
};

RaceKind getRace(std::string_view Name);

struct RaceComp {
  RaceKind Kind;
};

} // namespace rogue

YMIR_BITFIELD_ENUM(rogue::TargetGroup);

#endif // #ifndef ROGUE_COMPONENTS_RACE_FACTION_H
