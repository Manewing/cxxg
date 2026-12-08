#ifndef ROGUE_SYSTEMS_DEATH_SYSTEM_H
#define ROGUE_SYSTEMS_DEATH_SYSTEM_H

#include <rogue/Inventory.h>
#include <rogue/Systems/System.h>

namespace rogue {

/// What \p Entity leaves behind when it dies: its inventory and, if it has a
/// DropEquipmentComp, its equipment. Unequips that equipment. Built-in items
/// of creatures (claws, plating) are equipped without the component and are
/// not dropped.
Inventory takeDropInventory(entt::registry &Reg, entt::entity Entity);

class DeathSystem : public System {
public:
  using System::System;
  void update(UpdateType Type) override;
};

} // namespace rogue

#endif // #ifndef ROGUE_SYSTEMS_DEATH_SYSTEM_H
