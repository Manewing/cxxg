#ifndef ROGUE_INVENTORY_HANDLER_H
#define ROGUE_INVENTORY_HANDLER_H

#include <cstddef>
#include <entt/entt.hpp>
#include <optional>
#include <rogue/EventHub.h>
#include <rogue/Item.h>
#include <rogue/ItemEffect.h>
#include <rogue/ItemType.h>
#include <rogue/Types.h>
#include <vector>

namespace rogue {
class Inventory;
class Equipment;
class CraftingRecipe;
class CraftingHandler;
} // namespace rogue

namespace rogue {

class InventoryHandler : public EventHubConnector {
public:
  explicit InventoryHandler(entt::entity Entity, entt::registry &Reg,
                            const CraftingHandler &Crafter);

  /// Updates the inventory handler with the latest inventory and equipment
  void refresh();

  /// Tries to unequip the item with the given item type
  bool tryUnequip(ItemType Type);

  /// Tries to equip the item at the given inventory index to the entity
  /// @param InvItemIdx The index of the item in the inventory
  /// @return True if the item was equipped, false otherwise
  bool tryEquipItem(std::size_t InvItemIdx);

  /// Drop item from inventory
  /// @param InvItemIdx The index of the item in the inventory
  /// @return True if the item was dropped, false otherwise
  bool tryDropItem(std::size_t InvItemIdx);

  /// Try dismantle item from inventory
  /// @param InvItemIdx The index of the item in the inventory
  /// @return True if the item was dismantled, false otherwise
  bool tryDismantleItem(std::size_t InvItemIdx);

  /// Try using item from inventory
  /// @param InvItemIdx The index of the item in the inventory
  /// @return True if the item was used, false otherwise
  bool tryUseItem(std::size_t InvItemIdx);

  /// Try using item from inventory on target entity
  /// @param InvItemIdx The index of the item in the inventory
  /// @param TargetEt The target entity to use the item on
  /// @return True if the item was used, false otherwise
  bool tryUseItemOnTarget(std::size_t InvItemIdx, entt::entity TargetEt);

  /// Try using skill of item from equipment
  bool tryUseSkill(ItemType SlotType);

  /// Try using skill of item from equipment on target entity
  void handleCanNotUseSkill(entt::entity TargetEt, Item const &It);
  bool tryUseSkillOnTarget(ItemType SlotType, entt::entity TargetEt);

  /// Auto equip items from inventory
  void autoEquipItems();

  /// Returns what one item of \p It dismantles into
  static std::vector<DismantleEffect::DismantleResult>
  getDismantleResults(const Item &It);

  /// Returns the inventory indices of all items that can be dismantled
  std::vector<std::size_t> getDismantleableItems() const;

  /// Returns the inventory indices of all items that can be enhanced
  std::vector<std::size_t> getEnhanceableItems() const;

  /// Returns the inventory indices of all items that add at least one effect
  /// when enhancing the item at \p BaseIdx
  std::vector<std::size_t> getEnhancementsFor(std::size_t BaseIdx) const;

  /// Returns the item resulting from enhancing one item of the stack at
  /// \p BaseIdx with one item of each id in \p Enhancements, applied in
  /// order, or nothing if the inventory lacks an item or they do not combine
  std::optional<Item>
  previewEnhanceItem(std::size_t BaseIdx,
                     const std::vector<ItemProtoId> &Enhancements) const;

  /// Enhances one item of the stack at \p BaseIdx, see previewEnhanceItem(),
  /// the used items are taken from the inventory
  /// \return True if the item was enhanced, false otherwise
  bool tryEnhanceItem(std::size_t BaseIdx,
                      const std::vector<ItemProtoId> &Enhancements);

  /// Required and available amount of one ingredient of a crafting recipe
  struct IngredientInfo {
    ItemProtoId Id;
    unsigned Required = 0;
    unsigned Available = 0;

    bool isAvailable() const { return Available >= Required; }
  };

  /// Returns the ingredients of the recipe grouped by item, in the order of
  /// their first occurrence in the recipe, with the amount available in the
  /// inventory
  std::vector<IngredientInfo>
  getIngredients(const CraftingRecipe &Recipe) const;

  /// Returns how many times the recipe can be crafted from the inventory
  unsigned getMaxCraftCount(const CraftingRecipe &Recipe) const;

  /// Checks if the inventory has all items to craft the recipe
  bool canCraft(const CraftingRecipe &Recipe) const;

  /// Tries to craft the recipe from the inventory
  bool tryCraft(const CraftingRecipe &Recipe);

private:
  entt::entity Entity;
  entt::registry &Reg;
  const CraftingHandler &Crafter;

  Inventory *Inv = nullptr;
  Equipment *Equip = nullptr;

  // FIXME we can get rid of this when changing to general events for
  // equip/unequip, etc.
  bool IsPlayer = false;
};

} // namespace rogue

#endif // #ifndef ROGUE_INVENTORY_HANDLER_H
