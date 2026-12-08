#include <rogue/Components/RaceFaction.h>
#include <stdexcept>
#include <string>

namespace rogue {

FactionKind getFaction(std::string_view Name) {
  if (Name == "nature") {
    return FactionKind::Nature;
  }
  if (Name == "enemy") {
    return FactionKind::Enemy;
  }
  if (Name == "player") {
    return FactionKind::Player;
  }
  return FactionKind::None;
}

TargetGroup getTargetGroup(std::string_view Name) {
  if (Name == "self") {
    return TargetGroup::Self;
  }
  if (Name == "allies") {
    return TargetGroup::Allies;
  }
  if (Name == "others") {
    return TargetGroup::Others;
  }
  throw std::runtime_error("Unknown target group: " + std::string(Name));
}

TargetGroup getTargetGroup(entt::entity Source,
                           std::optional<FactionKind> SourceFaction,
                           entt::entity Target,
                           std::optional<FactionKind> TargetFaction) {
  if (Source != entt::null && Target == Source) {
    return TargetGroup::Self;
  }
  if (SourceFaction && TargetFaction && *SourceFaction == *TargetFaction) {
    return TargetGroup::Allies;
  }
  return TargetGroup::Others;
}

RaceKind getRace(std::string_view Name) {
  if (Name == "human") {
    return RaceKind::Human;
  }
  if (Name == "elf") {
    return RaceKind::Elf;
  }
  if (Name == "dwarf") {
    return RaceKind::Dwarf;
  }
  if (Name == "orc") {
    return RaceKind::Orc;
  }
  if (Name == "troll") {
    return RaceKind::Troll;
  }
  if (Name == "goblin") {
    return RaceKind::Goblin;
  }
  if (Name == "undead") {
    return RaceKind::Undead;
  }
  if (Name == "creature") {
    return RaceKind::Creature;
  }
  if (Name == "dummy") {
    return RaceKind::Dummy;
  }
  if (Name == "construct") {
    return RaceKind::Construct;
  }
  return RaceKind::None;
}

} // namespace rogue
