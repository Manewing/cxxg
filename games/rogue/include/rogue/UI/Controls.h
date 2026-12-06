#ifndef ROGUE_UI_CONTROLS_H
#define ROGUE_UI_CONTROLS_H

#include <cxxg/Utils.h>
#include <string>
#include <vector>

namespace rogue::ui {

struct KeyOption {
  int Char = -1;
  std::string_view Help = "<help-missing>";
  std::string_view Desc = "<description-missing>";

  static const char *getCharStr(int Char);
  static std::string getInteractMsg(const std::vector<KeyOption> &Options);
  inline std::string getInteractMsg() const { return getInteractMsg({*this}); }

  /// Returns the key in brackets and tagged as a key, e.g. `{key}[e]{/}`
  std::string getKeyMarkup() const;
};

struct Controls {
  // UI controls
  static constexpr KeyOption InventoryUI = {'i', "Inventory", "Open inventory"};
  static constexpr KeyOption CharacterUI = {'c', "Character", "Open character"};
  static constexpr KeyOption EquipmentUI = {'o', "Equipment", "Open equipment"};
  static constexpr KeyOption HistoryUI = {'h', "History", "Open history"};
  static constexpr KeyOption BuffsUI = {'b', "Buffs", "Open buffs"};
  static constexpr KeyOption TargetUI = {'t', "Target",
                                         "Target object for info or attack"};

  // Window controls
  static constexpr KeyOption MoveWindow = {'m', "Move", "Move the window"};
  static constexpr KeyOption NextWindow = {cxxg::utils::KEY_TAB, "Next",
                                           "Select next window"};
  static constexpr KeyOption PrevWindow = {'V', "Prev", "Select prev window"};
  static constexpr KeyOption AutoLayout = {'X', "Auto", "Auto layout windows"};
  static constexpr KeyOption CloseWindow = {cxxg::utils::KEY_ESC, "Close",
                                            "Close the window"};

  // Game controls
  static constexpr KeyOption MoveUp = {cxxg::utils::KEY_UP, "Move", "Move up"};
  static constexpr KeyOption MoveDown = {cxxg::utils::KEY_DOWN, "",
                                         "Move down"};
  static constexpr KeyOption MoveLeft = {cxxg::utils::KEY_LEFT, "",
                                         "Move left"};
  static constexpr KeyOption MoveRight = {cxxg::utils::KEY_RIGHT, "",
                                          "Move right"};
  static constexpr KeyOption Interact = {'e', "Interact", "Interact"};
  static constexpr KeyOption Rest = {' ', "Rest", "Rest"};

  // Inventory controls
  static constexpr KeyOption Info = {'q', "Info", "Show info about the item"};
  static constexpr KeyOption Navigate = {'^', "Nav.", "Navigate up/down"};
  static constexpr KeyOption Take = {'e', "Take", "Take the item stack"};
  static constexpr KeyOption TakeOne = {'E', "Take x1",
                                        "Take one item from the stack"};
  static constexpr KeyOption SpendPoint = {'e', "Spend", "Spend a point"};
  static constexpr KeyOption Equip = {'e', "Equip", "Equip the selected item"};
  static constexpr KeyOption Unequip = {'u', "Unequip",
                                        "Unequip the selected item"};
  static constexpr KeyOption Drop = {'d', "Drop", "Drop the selected item"};
  static constexpr KeyOption Dismantle = {'a', "Dismantle",
                                          "Dismantle the selected item"};
  static constexpr KeyOption Store = {'S', "Store",
                                      "Store the selected item stack"};
  static constexpr KeyOption StoreOne = {'s', "Store x1",
                                         "Store one item of selected stack"};
  static constexpr KeyOption Use = {
      'u', "Use", "Use the selected item, only works for consumables."};
  static constexpr KeyOption Skill = {'s', "Skill",
                                      "Uses the skill of the selected item."};
  static constexpr KeyOption SelectTarget = {' ', "Sel.",
                                             "Select the current target"};
  static constexpr KeyOption Craft = {'x', "Craft",
                                      "Craft the selected recipe once"};
  static constexpr KeyOption CraftAll = {
      'A', "Craft all", "Craft the recipe as often as possible"};

  // Work bench controls
  static constexpr KeyOption NextTab = {cxxg::utils::KEY_TAB, "Next tab",
                                        "Select the next tab"};
  static constexpr KeyOption SwitchColumn = {
      cxxg::utils::KEY_RIGHT, "Column", "Switch between items and materials"};
  static constexpr KeyOption AddMaterial = {'e', "Add",
                                            "Add the selected material"};
  static constexpr KeyOption RemoveMaterial = {
      'd', "Undo", "Remove the last added material"};
  static constexpr KeyOption Imbue = {
      'x', "Imbue", "Imbue the item with the added materials"};
  static constexpr KeyOption Salvage = {
      'x', "Salvage", "Dismantle one item into crafting materials"};
  static constexpr KeyOption SalvageAll = {'A', "Salvage all",
                                           "Dismantle the whole item stack"};

  static int getRemappedChar(int Char);
};

} // namespace rogue::ui

#endif // #define ROGUE_UI_CONTROLS_H
