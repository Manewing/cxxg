#ifndef ROGUE_SYSTEMS_STATS_SYSTEM_H
#define ROGUE_SYSTEMS_STATS_SYSTEM_H

#include <rogue/Systems/System.h>

namespace rogue {

/// Maximum health per point of vitality
inline constexpr float HealthPerVit = 9.1f;

/// Maximum mana per point of intelligence
inline constexpr float ManaPerInt = 9.1f;

class StatsSystem : public System {
public:
  using System::System;
  void update(UpdateType Type) override;
};

} // namespace rogue

#endif // #ifndef ROGUE_SYSTEMS_STATS_SYSTEM_H
