#ifndef ROGUE_UI_EQUIPMENT_H
#define ROGUE_UI_EQUIPMENT_H

#include <entt/entt.hpp>
#include <optional>
#include <rogue/InventoryHandler.h>
#include <rogue/UI/Decorator.h>
#include <rogue/UI/ItemSelect.h>
#include <rogue/UI/Widget.h>
#include <string_view>

namespace rogue {
class Equipment;
class Controller;
class Level;
struct EquipmentSlot;
} // namespace rogue

namespace rogue::ui {

class EquipmentController : public BaseRectDecorator {
public:
  /// Returns true if the skill was used
  static bool handleUseSkill(Controller &Ctrl, Level &Lvl, entt::entity Entity,
                             const EquipmentSlot &ES);

public:
  EquipmentController(Controller &Ctrl, Equipment &Equip, entt::entity Entity,
                      Level &Lvl, cxxg::types::Position Pos);
  bool handleInput(int Char) final;
  std::string getInteractMsg() const final;

  /// Shows the items equipped now, they can change in other windows
  void update() final;

protected:
  void addSelect(const EquipmentSlot &ES, cxxg::types::Position Pos);
  void updateSelectValues();

protected:
  Controller &Ctrl;
  Equipment &Equip;
  entt::entity Entity;
  Level &Lvl;
  entt::registry &Reg;
  std::shared_ptr<ItemSelect> ItSel;
  InventoryHandler InvHandler;
};

} // namespace rogue::ui

#endif // #define ROGUE_UI_EQUIPMENT_H
