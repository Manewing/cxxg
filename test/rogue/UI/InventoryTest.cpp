// Tests of the player's inventory window on the game's item data

#include <cxxg/Screen.h>
#include <gtest/gtest.h>
#include <rogue/Components/Items.h>
#include <rogue/Components/Player.h>
#include <rogue/ItemDatabase.h>
#include <rogue/Level.h>
#include <rogue/UI/Controller.h>
#include <rogue/UI/Controls.h>
#include <rogue/UI/Inventory.h>
#include <rogue/UI/Tooltip.h>
#include <sstream>
#include <utility>

#ifndef ROGUE_DATA_DIR
#error "ROGUE_DATA_DIR must point to the build data directory of rogue"
#endif

namespace {

using rogue::ui::InventoryController;

const std::filesystem::path DataDir = ROGUE_DATA_DIR;

class InventoryUITest : public ::testing::Test {
public:
  void SetUp() override {
    ItemDb = rogue::ItemDatabase::load(DataDir / "item_db.json");
    Player = Lvl.Reg.create();
    Lvl.Reg.emplace<rogue::PlayerComp>(Player);
    Lvl.Reg.emplace<rogue::InventoryComp>(Player);
  }

  void addItem(const std::string &Name) {
    Lvl.Reg.get<rogue::InventoryComp>(Player).Inv.addItem(ItemDb.createItem(
        ItemDb.getItemId(Name), /*StackSize=*/1, /*AllowEnchanting=*/false));
  }

  const InventoryController &openInventory() {
    Ctrl.setInventoryUI(Player, Lvl);
    Ctrl.update();
    const auto *Wdw = Ctrl.getWindowOfType<InventoryController>();
    EXPECT_NE(Wdw, nullptr);
    return *Wdw;
  }

protected:
  rogue::ItemDatabase ItemDb;
  rogue::Level Lvl{0, {10, 10}};
  std::stringstream Out;
  cxxg::Screen Scr{{80, 24}, Out, /*SetupTerminal=*/false};
  rogue::ui::Controller Ctrl{Scr};
  entt::entity Player = entt::null;
};

TEST_F(InventoryUITest, InteractMessageListsTheActionsOfTheSelectedItem) {
  // Crafting happens at the work bench, so crafting items offer no Craft
  // action (x) in the inventory
  struct Case {
    std::string Item;
    std::string Expected;
  };
  const Case Cases[] = {
      {"Wooden Log", "[q/d] Info/Drop"},          // crafting
      {"Blueberry", "[q/d/u] Info/Drop/Use"},     // + consumable
      {"Stone", "[q/d/e/u] Info/Drop/Equip/Use"}, // + weapon
  };
  for (const auto &C : Cases) {
    Lvl.Reg.replace<rogue::InventoryComp>(Player);
    addItem(C.Item);
    EXPECT_EQ(openInventory().getInteractMsg(), C.Expected) << C.Item;
    Ctrl.closeInventoryUI();
  }
}

TEST_F(InventoryUITest, EmptyInventoryHasNoInteractMessage) {
  EXPECT_EQ(openInventory().getInteractMsg(), "");
}

TEST_F(InventoryUITest, DismantleDialogShowsTheNameAsWritten) {
  // Names come from the data, the dialog must not read them as tags
  const rogue::ItemPrototype Proto(rogue::ItemProtoId(9999), "Odd {heal} Ring",
                                   "", rogue::ItemType::Ring, 1, {});
  Lvl.Reg.get<rogue::InventoryComp>(Player).Inv.addItem(rogue::Item(Proto));
  openInventory();
  Ctrl.handleInput(rogue::ui::Controls::Dismantle.Char);
  Ctrl.update();
  const auto *Dialog = Ctrl.getWindowOfType<rogue::ui::YesNoDialog>();
  ASSERT_NE(Dialog, nullptr);
  Dialog->draw(Scr);

  bool Found = false;
  for (int Y = 0; Y < 24; Y++) {
    if (std::as_const(Scr)[Y].getBuffer().find("Dismantle Odd {heal} Ring") !=
        std::string::npos) {
      Found = true;
    }
  }
  EXPECT_TRUE(Found);
}

} // namespace
