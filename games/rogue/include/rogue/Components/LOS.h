#ifndef ROGUE_COMPONENTS_LOS_H
#define ROGUE_COMPONENTS_LOS_H

namespace rogue {

struct LineOfSightComp {
  unsigned LOSRange = 14;
  unsigned MaxLOSRange = 14;

  void reset() { LOSRange = MaxLOSRange; }
};

struct BlocksLOS {};

/// Stays on the map once the player has seen its tile, drawn in the shadow
/// when out of sight, e.g. level exits and chests. Entities that block the
/// line of sight stay too.
struct RememberedComp {};

struct VisibleLOSComp {
  bool Temporary = false;
};

struct VisibleComp {
  bool IsVisible = true;
  bool Partially = false;
};

} // namespace rogue

#endif // #ifndef ROGUE_COMPONENTS_LOS_H
