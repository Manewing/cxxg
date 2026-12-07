#ifndef ROGUE_SYSTEMS_UNLOCK_SYSTEM_H
#define ROGUE_SYSTEMS_UNLOCK_SYSTEM_H

#include <rogue/Systems/System.h>

namespace rogue {

class Level;

/// Replaces the stand-ins of the level (UnlockComp) whose unlock the player's
/// cleared dungeons give with their replacement, in their place. Runs on every
/// update, so stand-ins are replaced after a clear and after loading a save.
/// Neither the stand-in nor the replacement may have saved state, i.e. a
/// serialization id: the replacement is created fresh, and a save made after
/// the replacement has no state for the stand-in, so loading it would fail.
class UnlockSystem : public System {
public:
  explicit UnlockSystem(Level &L);
  void update(UpdateType Type) override;

private:
  Level &L;
};

} // namespace rogue

#endif // #ifndef ROGUE_SYSTEMS_UNLOCK_SYSTEM_H
