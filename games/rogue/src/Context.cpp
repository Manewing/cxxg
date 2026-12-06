#include <rogue/Context.h>

namespace rogue {

void GameContext::install(entt::registry &Reg) const {
  setService(Reg, EvHub);
  setService<const ItemDatabase>(Reg, ItemDb);
  setService<const EntityDatabase>(Reg, EntityDb);
  setService<const LevelDatabase>(Reg, LevelDb);
  setService<const CraftingDatabase>(Reg, CraftingDb);
  setService<const CraftingHandler>(Reg, Crafter);
}

} // namespace rogue
