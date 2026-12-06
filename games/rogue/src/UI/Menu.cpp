#include <array>
#include <cxxg/Screen.h>
#include <rogue/Level.h>
#include <rogue/Serialization.h>
#include <rogue/UI/Controller.h>
#include <rogue/UI/Controls.h>
#include <rogue/UI/Frame.h>
#include <rogue/UI/ItemSelect.h>
#include <rogue/UI/Menu.h>
#include <rogue/UI/TextBox.h>

static constexpr cxxg::types::Position DefaultPos = {2, 2};
static constexpr cxxg::types::Size DefaultSize = {60, 20};

struct MenuItemInfo {
  cxxg::types::Position Offset = {0, 0};
  const char *Text = "<unimp. text>";
  bool Debug = false;
};
static constexpr std::array<MenuItemInfo, 8> MenuItemInfos = {{
    {{(DefaultSize.X - 6) / 2, 2}, "Resume", false},
    {{(DefaultSize.X - 8) / 2, 4}, "Controls", false},
    {{(DefaultSize.X - 4) / 2, 6}, "Help", false},
    {{(DefaultSize.X - 11) / 2, 8}, "Help Combat", false},
    {{(DefaultSize.X - 13) / 2, 10}, "Help Crafting", false},
    {{(DefaultSize.X - 9) / 2, 12}, "Save Game", false},
    {{(DefaultSize.X - 9) / 2, 14}, "Load Game", false},
    {{(DefaultSize.X - 12) / 2, 16}, "Command Line", true},
}};

static constexpr std::array<const rogue::ui::KeyOption *, 6> GameCtrlInfos = {
    &rogue::ui::Controls::MoveUp,   &rogue::ui::Controls::MoveDown,
    &rogue::ui::Controls::MoveLeft, &rogue::ui::Controls::MoveRight,
    &rogue::ui::Controls::Interact, &rogue::ui::Controls::Rest,
};

static constexpr std::array<const rogue::ui::KeyOption *, 10> UICtrlInfos = {
    &rogue::ui::Controls::InventoryUI, &rogue::ui::Controls::CharacterUI,
    &rogue::ui::Controls::EquipmentUI, &rogue::ui::Controls::HistoryUI,
    &rogue::ui::Controls::BuffsUI,     &rogue::ui::Controls::TargetUI,
    &rogue::ui::Controls::MoveWindow,  &rogue::ui::Controls::NextWindow,
    &rogue::ui::Controls::PrevWindow,  &rogue::ui::Controls::CloseWindow,
};

namespace rogue::ui {

namespace {

std::shared_ptr<Widget> makeHelpWindow(const std::string &Title,
                                       const std::string &Text,
                                       const cxxg::types::Position &Pos,
                                       const cxxg::types::Size &Size) {
  std::shared_ptr<Widget> HelpTB = std::make_shared<TextBox>(Pos, Size, Text);
  HelpTB = std::make_shared<Frame>(HelpTB, Pos, Size, Title);
  return HelpTB;
}

std::shared_ptr<Widget> makeHelpWindow() {
  std::stringstream SS;
  SS << "Welcome to Rogue\n"
     << "\n"
     << "Rogue is a turn based rogue-like dungeon crawler. Your goal is to "
        "find the Final Key and escape the dungeon.\n"
     << "\n"
     << "You will find the key for the first level in your Stash. Keys for the "
        "subsequent levels can be found in dungeons.\n"
     << "\n"
     << "You can move around using the arrow keys and interact with "
        "entities using ("
     << Controls::Interact.getInteractMsg() << ").\n"
     << "\n"
     << "At the top of the screen you can see:\n"
     << " - The current level\n"
     << " - Your health (HP)\n"
     << " - Your mana (MP)\n"
     << " - Information on your current target ([T])\n"
     << " - Possible actions and their keybindings\n"
     << "\n"
     << "Progress is heavily based on your equipment. So make sure to upgrade "
        "your equipment regularly from found items, by crafting or by "
        "enhancing your items. You can equip items using ("
     << Controls::Equip.getInteractMsg() << ").\n\n"
     << "Equipment is also the only way to get access to new skills. You can "
        "use skills by pressing the corresponding number key (0-9). You can "
        "see the skills of your currently equipped items in the equipment "
        "window. Items without skill will show '[-]'.\n";

  return makeHelpWindow("Help", SS.str(), DefaultPos, DefaultSize);
}

std::shared_ptr<Widget> makeHelpCombatWindow() {
  std::stringstream SS;
  SS << "Combat is turn based. You can move around and attack enemies. "
        "Enemies will also move around and attack you.\n"
     << "\n"
     << "You can attack enemies by moving into them. You can also attack "
        "enemies from a distance by using ranged weapons or spells. For this "
        "use ("
     << Controls::TargetUI.getInteractMsg() << ")\n"
     << "\n"
     << "You can use items from the inventory using ("
     << Controls::Use.getInteractMsg()
     << "). Most items will be used on yourself, though some items will allow "
        "you to target another entity.\n"
     << "\n"
     << "You can rest using (" << Controls::Rest.getInteractMsg()
     << "). This will restore your health "
        "and mana.\n"
     << "\n";
  return makeHelpWindow("Help Combat", SS.str(), DefaultPos, DefaultSize);
}

std::shared_ptr<Widget> makeHelpCraftingWindow() {
  std::stringstream SS;
  SS << "All crafting is done at the work bench, choose Craft there.\n"
     << "\n"
     << "Controls:\n"
     << "[Tab] selects the next tab. The window has three columns, [<] and "
        "[>] move between them, the focused column is highlighted. [^] and "
        "[v] select in the focused column or scroll the result. [q] shows the "
        "selected item of the focused column.\n"
     << "\n"
     << "Forge and Refine:\n"
     << "Craft items from recipes you know, Forge makes equipment and "
        "potions, Refine makes crafting materials. For the selected recipe "
        "the window shows the ingredients you have and need, and the "
        "resulting items. Craft once with [x], or as often as your items "
        "allow with [A]. Recipes you do not know yet are shown as ???, books "
        "of crafting teach new recipes.\n"
     << "\n"
     << "Imbue:\n"
     << "Equipment and crafting bases can be enhanced with crafting "
        "materials, which add their properties to the item. Select the item, "
        "switch to the materials with [>] or [e] and add them with [e], [d] "
        "removes the last one. The order matters, the result shows a preview "
        "of the imbued item. Imbue it with [x].\n"
     << "\n"
     << "Salvage:\n"
     << "Dismantle items into crafting materials, one with [x] or the whole "
        "stack with [A].";

  return makeHelpWindow("Help Crafting", SS.str(), DefaultPos, DefaultSize);
}

std::shared_ptr<Widget> makeSlotsWindow(
    const std::string &Title, bool StoreAsJSON,
    const std::function<void(const SaveGameInfo &SGI)> &SlotSelectCb) {
  cxxg::types::Position Pos = {2, 2};
  static constexpr auto SlotWdwPos = cxxg::types::Position{2, 2};
  static constexpr auto SlotWdwSize = cxxg::types::Size{30, 12};

  std::shared_ptr<ItemSelect> SlotSelect = std::make_shared<ItemSelect>(Pos);

  std::string SlotStr = "Slot 0";

  std::map<std::string, SaveGameInfo> SgMap;
  for (unsigned SlotIdx = 0; SlotIdx < 5; SlotIdx++) {
    SlotStr[5] = '1' + SlotIdx;

    auto SGI = SaveGameInfo::fromSlot(SlotIdx, StoreAsJSON);
    SGI.Name = SlotStr;
    SgMap[SlotStr] = SGI;

    std::string Label = "Empty";
    cxxg::types::TermColor LabelColor = cxxg::types::Color::GREY;
    if (SGI.exists()) {
      Label = SGI.getDateStr();
      LabelColor = cxxg::types::Color::GREEN;
    }

    auto SlotPos = Pos;
    SlotPos.Y += SlotIdx * 2;
    SlotSelect->addSelect<LabeledSelect>(
        SlotStr, Label, SlotPos, static_cast<unsigned>(SlotWdwSize.X - 2),
        LabelColor, LabelColor);
  }

  SlotSelect->registerOnSelectCallback([SgMap, SlotSelectCb](const Select &S) {
    auto &LS = static_cast<const LabeledSelect &>(S);
    SlotSelectCb(SgMap.at(LS.getLabel()));
  });

  std::shared_ptr<Widget> Wdw =
      std::make_shared<BaseRectDecorator>(SlotWdwPos, SlotWdwSize, SlotSelect);
  Wdw = std::make_shared<Frame>(Wdw, SlotWdwPos, SlotWdwSize, Title);

  return Wdw;
}

void handleLoadGame(Controller &Ctrl, const SaveGameInfo &SGI,
                    const MenuController::LoadGameCbTy &LoadGameCb) {
  try {
    LoadGameCb(SGI);
    // This kills all other UI including this one, so we can't do anything
    // after
    Ctrl.tooltip("Loaded game", "Info", /*CloseOtherWindows=*/true);
  } catch (const std::exception &E) {
    // This kills all other UI including this one, so we can't do anything
    // after
    Ctrl.tooltip("Failed to load game from " + SGI.Path.string() + ":\n" +
                     E.what(),
                 "Error", /*CloseOtherWindows=*/true);
  }
}

std::shared_ptr<Widget>
makeLoadSlotWindow(Controller &Ctrl, MenuController::LoadGameCbTy LoadGameCb,
                   bool StoreAsJSON) {
  return makeSlotsWindow(
      "Load Game", StoreAsJSON, [LoadGameCb, &Ctrl](const auto SGI) mutable {
        if (!SGI.exists()) {
          return;
        }
        std::stringstream SS;
        SS << "Load game from " << SGI.Name
           << "? This will overwrite the current game.\n\n"
           << "Save Game Info:\n"
           << SGI.getDateStr() << "\n"
           << SGI.Path.string();
        Ctrl.createYesNoDialog(SS.str(), [LoadGameCb, &Ctrl, SGI](bool Yes) {
          if (Yes) {
            handleLoadGame(Ctrl, SGI, LoadGameCb);
          }
        });
      });
}

void handleSaveGame(Controller &Ctrl, const SaveGameInfo &SGI,
                    const MenuController::SaveGameCbTy &SaveGameCb) {
  try {
    SaveGameCb(SGI);
    // This kills all other UI including this one, so we can't do anything
    // after
    Ctrl.tooltip("Saved game", "Info", /*CloseOtherWindows=*/true);
  } catch (const std::exception &E) {
    // This kills all other UI including this one, so we can't do anything
    // after
    Ctrl.tooltip("Failed to save game to" + SGI.Path.string() + ":\n" +
                     E.what(),
                 "Error", /*CloseOtherWindows=*/true);
  }
}

std::shared_ptr<Widget>
makeSaveSlotWindow(Controller &Ctrl, MenuController::SaveGameCbTy SaveGameCb,
                   bool StoreAsJSON) {
  return makeSlotsWindow(
      "Save Game", StoreAsJSON, [SaveGameCb, &Ctrl](const auto SGI) mutable {
        std::stringstream SS;
        SS << "Save game to " << SGI.Name << "?";
        if (SGI.exists()) {
          SS << " This will overwrite the existing save game.";
        }
        SS << "\n\nSave Game Info:\n";
        if (SGI.exists()) {
          SS << SGI.getDateStr() << "\n";
        }
        SS << SGI.Path.string();
        Ctrl.createYesNoDialog(SS.str(), [SaveGameCb, &Ctrl, SGI](bool Yes) {
          if (Yes) {
            handleSaveGame(Ctrl, SGI, SaveGameCb);
          }
        });
      });
}

} // namespace

MenuController::MenuController(Controller &C, Level &L, LoadGameCbTy Ld,
                               SaveGameCbTy Sv)
    : BaseRectDecorator(DefaultPos, DefaultSize, nullptr), Ctrl(C), Lvl(L),
      LoadGameCb(std::move(Ld)), SaveGameCb(std::move(Sv)) {
  MenuItSel = std::make_shared<ItemSelect>(Pos);

  const bool Debug = getenv("ROGUE_DEBUG") != nullptr;
  for (const auto &SI : MenuItemInfos) {
    if (SI.Debug && !Debug) {
      continue;
    }
    MenuItSel->addSelect<Select>(SI.Text, SI.Offset, 14);
  }

  CtrlTB = std::make_shared<TextBox>(Pos, DefaultSize, "Controls");
  std::stringstream SS;
  SS << "--- Game ---\n";
  for (const auto *C : GameCtrlInfos) {
    SS << C->getInteractMsg() << "\n" << C->Desc << "\n\n";
  }
  SS << "[0-9] Skill\nCast skill of related item in equipment slot.\n\n";
  SS << "--- UI ---\n";
  for (const auto *C : UICtrlInfos) {
    SS << C->getInteractMsg() << "\n" << C->Desc << "\n\n";
  }
  CtrlTB->setText(SS.str());

  Comp = std::make_shared<Frame>(MenuItSel, Pos, DefaultSize, "Menu");

  static const bool StoreAsJSON = true;

  MenuItSel->registerOnSelectCallback([this](const Select &S) {
    if (S.getValue() == "Resume") {
      Ctrl.closeMenuUI();
    } else if (S.getValue() == "Controls") {
      CtrlTB->setPos(Pos);
      static_cast<Frame *>(Comp.get())->setComp(CtrlTB);
    } else if (S.getValue() == "Help") {
      Ctrl.addWindow(makeHelpWindow(), false, true);
      Ctrl.closeMenuUI();
    } else if (S.getValue() == "Help Combat") {
      Ctrl.addWindow(makeHelpCombatWindow(), false, true);
      Ctrl.closeMenuUI();
    } else if (S.getValue() == "Help Crafting") {
      Ctrl.addWindow(makeHelpCraftingWindow(), false, true);
      Ctrl.closeMenuUI();
    } else if (S.getValue() == "Load Game") {
      Ctrl.addWindow(makeLoadSlotWindow(Ctrl, LoadGameCb, StoreAsJSON), false,
                     true);
      Ctrl.closeMenuUI();
    } else if (S.getValue() == "Save Game") {
      Ctrl.addWindow(makeSaveSlotWindow(Ctrl, SaveGameCb, StoreAsJSON), false,
                     true);
      Ctrl.closeMenuUI();
    } else if (S.getValue() == "Command Line") {
      Ctrl.setCommandLineUI(Lvl);
    }
  });
}

bool MenuController::handleInput(int Char) {
  switch (Char) {
  default:
    return BaseRectDecorator::handleInput(Char);
  }
  return true;
}

std::string MenuController::getInteractMsg() const {
  std::vector<KeyOption> Options = {Controls::Navigate};
  return KeyOption::getInteractMsg(Options);
}

void MenuController::draw(cxxg::Screen &Scr) const {
  BaseRectDecorator::draw(Scr);
}

} // namespace rogue::ui
