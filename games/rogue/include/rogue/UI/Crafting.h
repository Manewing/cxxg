#ifndef ROGUE_UI_CRAFTING_H
#define ROGUE_UI_CRAFTING_H

#include <array>
#include <entt/entt.hpp>
#include <optional>
#include <rogue/Item.h>
#include <rogue/Types.h>
#include <rogue/UI/ColorMarkup.h>
#include <rogue/UI/Decorator.h>
#include <string>
#include <vector>

namespace rogue {
class CraftingDatabase;
class CraftingHandler;
class CraftingRecipe;
class ItemDatabase;
class InventoryHandler;
} // namespace rogue

namespace rogue::ui {
class Controller;
class ListSelect;
} // namespace rogue::ui

namespace rogue::ui {

/// Returns the recipe's name in the tag of the result of the same name, the
/// item it crafts, escaped and without a tag if no result has its name
std::string getRecipeNameMarkup(const CraftingRecipe &Recipe,
                                const ItemDatabase &ItemDb);

/// Work bench window, all crafting is done here. It fits into 79x22, the space
/// for windows on an 80x24 terminal.
///
///     +--------------------------[Work Bench]---------------------------+
///     | [Forge]   Refine    Imbue    Salvage                            |
///     +-[Recipes]---------+-[Ingredients]-----------+-[Result]----------+
///     |>Leather Boots (1) | Leather          5/4    | Leather Boots     |
///     | Wooden Bow        | Iron Scrap      12/2    |  <item text>      |
///     | ??? (Helmet)      |                         |                   |
///     |                   | Can craft 1x            |                 v |
///     +-------------------+-------------------------+-------------------+
///     | [Tab] tab  [<>] column  [^v] select  [x] craft  [q] info  ...   |
///     +-----------------------------------------------------------------+
///
/// Tab selects the next tab:
///  - Forge: recipes for equipment and consumables
///  - Refine: recipes for crafting materials
///  - Imbue: enhance an item with crafting materials, in the order they are
///    added, with a preview of the result
///  - Salvage: dismantle items into crafting materials
///
/// Left and right move the focus between the three columns, the header of the
/// focused column and its selection marker are highlighted. Up and down select
/// in the focused column, or scroll the result. Info shows the selected item of
/// the focused column.
///
/// Recipes that are not known yet are listed as "??? (<result type>)". In the
/// imbue tab the result shows a hint until the first material is added, then
/// the materials in order and a preview of the imbued item.
class CraftingController : public BaseRectDecorator {
public:
  enum class Tab { Forge = 0, Refine, Imbue, Salvage };
  static constexpr std::size_t NumTabs = 4;
  static constexpr std::size_t NumColumns = 3;

  /// The active tab, the header of the focused column and its selection
  static constexpr auto FocusColor = cxxg::types::RgbColor{230, 200, 90};

  /// Headers of the columns without focus
  static constexpr auto HeaderColor = cxxg::types::RgbColor{140, 130, 72};

  /// Selection in columns without focus, hints and unknown recipes
  static constexpr auto DimColor = cxxg::types::RgbColor{110, 110, 110};

public:
  CraftingController(Controller &Ctrl, entt::entity Entity, entt::registry &Reg,
                     const CraftingDatabase &CraftingDb,
                     const CraftingHandler &Crafter);
  bool handleInput(int Char) override;
  bool capturesKey(int Char) const override;

  /// Rebuilds the lists from the inventory and the known recipes
  void update() final;
  void draw(cxxg::Screen &Scr) const final;

  std::string getInteractMsg() const final;

private:
  void selectTab(Tab NewTab);
  bool isRecipeTab() const;
  void handleSelect(int Char);
  void onLeftSelectionChanged();

  // Forge and refine
  const CraftingRecipe *getSelectedRecipe() const;
  bool isSelectedRecipeKnown() const;
  void handleCraft(bool CraftAll);

  // Imbue and salvage
  std::optional<std::size_t> getSelectedItemIdx() const;
  void handleAddMaterial();
  void handleRemoveMaterial();
  void handleImbue();
  void handleSalvage(bool SalvageAll);

  void handleShowInfo();
  std::optional<Item> getLeftItem() const;
  std::optional<Item> getMiddleItem() const;
  std::optional<Item> getResultItem() const;

  void updateElements();
  void updateRecipeElements(InventoryHandler &InvHandler);
  void updateItemElements(InventoryHandler &InvHandler);

  /// A line of the result column
  struct ResultLine {
    std::string Text;
    cxxg::types::TermColor Color = cxxg::types::Color::NONE;
    unsigned Indent = 1;
    /// Parts of the text in other colors than Color
    std::vector<ColorSpan> Spans = {};
  };
  std::vector<ResultLine> getResultLines(InventoryHandler &InvHandler) const;

  /// Returns the first line of the result column that shows its last page
  std::size_t getMaxResultScroll() const;
  void addItemLines(std::vector<ResultLine> &Lines, const Item &It,
                    bool WithName = true) const;

  void drawFrame(cxxg::Screen &Scr) const;
  void drawMiddleStatus(cxxg::Screen &Scr, InventoryHandler &InvHandler) const;
  void drawResult(cxxg::Screen &Scr, InventoryHandler &InvHandler) const;

private:
  Controller &Ctrl;
  entt::entity Entity;
  entt::registry &Reg;
  const CraftingDatabase &CraftingDb;
  const CraftingHandler &Crafter;

  /// List in the left column: recipes or items depending on the tab
  std::shared_ptr<ListSelect> List;

  /// List in the middle column: ingredients, materials or salvaged items
  std::shared_ptr<ListSelect> MiddleList;

  Tab CurrentTab = Tab::Forge;
  std::array<std::size_t, NumTabs> TabSelection = {};

  /// Column with the focus, 0 is the left one
  std::size_t FocusColumn = 0;

  /// First line of the result column that is shown, at most
  /// getMaxResultScroll()
  std::size_t ResultScroll = 0;

  /// Imbue: materials added to the selected item, in order
  std::vector<ItemProtoId> AddedMaterials;

  /// Recipe ids in the order shown in the list, known recipes first
  std::vector<CraftingRecipeId> RecipeIds;
  std::size_t NumKnownRecipes = 0;

  /// Inventory indices of the items in the list, imbue and salvage
  std::vector<std::size_t> ItemIndices;

  /// Item ids of the entries in the middle list
  std::vector<ItemProtoId> MiddleIds;
};

} // namespace rogue::ui

#endif // #ifndef ROGUE_UI_CRAFTING_H
