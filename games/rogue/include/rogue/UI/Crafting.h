#ifndef ROGUE_UI_CRAFTING_H
#define ROGUE_UI_CRAFTING_H

#include <array>
#include <entt/entt.hpp>
#include <optional>
#include <rogue/Item.h>
#include <rogue/Types.h>
#include <rogue/UI/Decorator.h>
#include <string>
#include <vector>

namespace rogue {
class CraftingDatabase;
class CraftingHandler;
class CraftingRecipe;
class InventoryHandler;
} // namespace rogue

namespace rogue::ui {
class Controller;
class ListSelect;
} // namespace rogue::ui

namespace rogue::ui {

/// Work bench window, all crafting is done here
///
///     +---------------------------[Work Bench]---------------------------+
///     | [Forge]  Refine  Imbue  Salvage                                  |
///     +-[Recipes]---------+-[Ingredients]-----------+-[Result]-----------+
///     |>Leather Boots (1) | Leather          5/4    | Leather Boots      |
///     | Wooden Bow        | Iron Scrap      12/2    |  <item text>       |
///     | ??? (Helmet)      |                         |                    |
///     |                   | Can craft 1x            |                    |
///     +-------------------+-------------------------+--------------------+
///     | [Up/Dn] recipe  [x] craft  [A] craft all  [q] info  [1-4] tab    |
///     +------------------------------------------------------------------+
///
/// Tabs:
///  - Forge: recipes for equipment and consumables
///  - Refine: recipes for crafting materials
///  - Imbue: enhance an item with crafting materials, in the order they are
///    added, with a preview of the result
///  - Salvage: dismantle items into crafting materials
///
/// Recipes that are not known yet are listed as "??? (<result type>)".
class CraftingController : public BaseRectDecorator {
public:
  enum class Tab { Forge = 0, Refine, Imbue, Salvage };
  static constexpr std::size_t NumTabs = 4;

public:
  CraftingController(Controller &Ctrl, entt::entity Entity, entt::registry &Reg,
                     const CraftingDatabase &CraftingDb,
                     const CraftingHandler &Crafter);
  bool handleInput(int Char) override;
  void draw(cxxg::Screen &Scr) const final;

  std::string getInteractMsg() const final;

private:
  void selectTab(Tab NewTab);
  bool isRecipeTab() const;

  // Forge and refine
  const CraftingRecipe *getSelectedRecipe() const;
  bool isSelectedRecipeKnown() const;
  void handleCraft(bool CraftAll);

  // Imbue
  std::optional<std::size_t> getSelectedItemIdx() const;
  std::optional<std::size_t> getSelectedMaterialIdx() const;
  void handleAddMaterial();
  void handleRemoveMaterial();
  void handleImbue();

  // Salvage
  void handleSalvage(bool SalvageAll);

  void handleShowInfo();

  void updateElements() const;
  void updateRecipeElements(InventoryHandler &InvHandler) const;
  void updateItemElements(InventoryHandler &InvHandler) const;

  void drawFrame(cxxg::Screen &Scr) const;
  void drawRecipeInfo(cxxg::Screen &Scr, InventoryHandler &InvHandler) const;
  void drawImbueInfo(cxxg::Screen &Scr, InventoryHandler &InvHandler) const;
  void drawSalvageInfo(cxxg::Screen &Scr, InventoryHandler &InvHandler) const;
  int drawItem(cxxg::Screen &Scr, const Item &It, int Row, int LastRow) const;

private:
  Controller &Ctrl;
  entt::entity Entity;
  entt::registry &Reg;
  const CraftingDatabase &CraftingDb;
  const CraftingHandler &Crafter;

  /// List in the left column: recipes or items depending on the tab
  std::shared_ptr<ListSelect> List;

  /// Crafting materials to imbue the selected item with
  std::shared_ptr<ListSelect> MaterialList;

  Tab CurrentTab = Tab::Forge;
  std::array<std::size_t, NumTabs> TabSelection = {};

  /// Imbue: true if the material list has the focus
  bool MaterialFocus = false;

  /// Imbue: materials added to the selected item, in order
  std::vector<ItemProtoId> AddedMaterials;

  /// Recipe ids in the order shown in the list, known recipes first
  mutable std::vector<CraftingRecipeId> RecipeIds;
  mutable std::size_t NumKnownRecipes = 0;

  /// Inventory indices of the items in the list, imbue and salvage
  mutable std::vector<std::size_t> ItemIndices;

  /// Inventory indices of the materials in the material list, imbue
  mutable std::vector<std::size_t> MaterialIndices;
};

} // namespace rogue::ui

#endif // #ifndef ROGUE_UI_CRAFTING_H
