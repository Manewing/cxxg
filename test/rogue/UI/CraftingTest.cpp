// Integration tests for the work bench: the crafting window driven by key
// presses on the game's item, crafting and entity data. They render on an
// 80x24 screen, the size rogue has to fit into.
//
// Controls of the window:
//  - Tab selects the next tab: Forge, Refine, Imbue, Salvage
//  - Left/right move the focus between the three columns, also to columns
//    with nothing to select. The header of the focused column and its
//    selection marker are highlighted.
//  - Up/down select in the focused column, or scroll the result column
//  - q shows the selected item of the focused column

#include <cxxg/Screen.h>
#include <gtest/gtest.h>
#include <rogue/Components/Items.h>
#include <rogue/Components/Player.h>
#include <rogue/Context.h>
#include <rogue/CraftingDatabase.h>
#include <rogue/CraftingHandler.h>
#include <rogue/EntityDatabase.h>
#include <rogue/Event.h>
#include <rogue/InventoryHandler.h>
#include <rogue/ItemDatabase.h>
#include <rogue/TextMarkup.h>
#include <rogue/UI/Controller.h>
#include <rogue/UI/Controls.h>
#include <rogue/UI/Crafting.h>
#include <rogue/UI/Item.h>
#include <rogue/UI/Theme.h>
#include <rogue/UI/Tooltip.h>
#include <sstream>
#include <utility>

#ifndef ROGUE_DATA_DIR
#error "ROGUE_DATA_DIR must point to the build data directory of rogue"
#endif

namespace {

using rogue::ui::Controls;
using rogue::ui::CraftingController;

const std::filesystem::path DataDir = ROGUE_DATA_DIR;

constexpr cxxg::types::Size ScreenSize = {80, 24};

class MessageListener {
public:
  void onPlayerInfoMessageEvent(const rogue::PlayerInfoMessageEvent &E) {
    Markups.push_back(E.Message.str());
    Messages.push_back(rogue::markup::toPlainText(E.Message.str()));
  }
  void onCraftEvent(const rogue::CraftEvent &E) { CraftEvents.push_back(E); }

  /// The messages as they are sent, tagged
  std::vector<std::string> Markups;
  /// The messages as the player reads them
  std::vector<std::string> Messages;
  std::vector<rogue::CraftEvent> CraftEvents;
};

class CraftingUITest : public ::testing::Test {
public:
  void SetUp() override {
    ItemDb = rogue::ItemDatabase::load(DataDir / "item_db.json");
    CraftingDb =
        rogue::CraftingDatabase::load(ItemDb, DataDir / "crafting_db.json");
    Crafter = rogue::CraftingHandler(ItemDb);
    for (const auto &[RecipeId, Recipe] : CraftingDb.getRecipes()) {
      Crafter.addRecipe(RecipeId, Recipe);
    }
    // Salvaging creates the materials through the item database
    rogue::setService<const rogue::ItemDatabase>(Reg, ItemDb);

    Hub.subscribe(Listener, &MessageListener::onPlayerInfoMessageEvent);
    Ctrl.setEventHub(&Hub);

    Player = Reg.create();
    Reg.emplace<rogue::NameComp>(Player, "Player", "Desc");
    Reg.emplace<rogue::PlayerComp>(Player);
    Reg.emplace<rogue::InventoryComp>(Player);
  }

  void learnRecipe(const std::string &Name) {
    for (const auto &[RecipeId, Recipe] : CraftingDb.getRecipes()) {
      if (Recipe.getName() == Name) {
        Reg.get<rogue::PlayerComp>(Player).KnownRecipes.insert(RecipeId);
        return;
      }
    }
    FAIL() << "Unknown recipe: " << Name;
  }

  void addItem(const std::string &Name, int Count = 1) {
    getInv().addItem(ItemDb.createItem(ItemDb.getItemId(Name), Count,
                                       /*AllowEnchanting=*/false));
  }

  unsigned count(const std::string &Name) const {
    return Reg.get<rogue::InventoryComp>(Player).Inv.getItemCount(
        ItemDb.getItemId(Name));
  }

  rogue::Inventory &getInv() {
    return Reg.get<rogue::InventoryComp>(Player).Inv;
  }

  void openWorkBench() {
    Ctrl.setCraftingUI(Player, Reg, CraftingDb, Crafter);
    ASSERT_TRUE(Ctrl.hasCraftingUI());
  }

  const CraftingController &getWindow() {
    const auto *Wdw = Ctrl.getWindowOfType<CraftingController>();
    EXPECT_NE(Wdw, nullptr);
    return *Wdw;
  }

  void press(std::initializer_list<int> Keys) {
    for (const auto Key : Keys) {
      Ctrl.handleInput(Key);
    }
  }

  /// Selects the tab with the given index, starting from the forge tab
  void pressTab(unsigned Count) {
    for (unsigned Idx = 0; Idx < Count; Idx++) {
      press({Controls::NextTab.Char});
    }
  }

  /// Draws the widget on a cleared screen and returns the screen as text. Like
  /// the game, the windows are updated before drawing unless \p Update is
  /// false.
  std::string render(const rogue::ui::Widget &Wdw, bool Update = true) {
    if (Update) {
      Ctrl.update();
    }
    Scr.clear();
    Wdw.draw(Scr);
    std::string Text;
    for (int Y = 0; Y < static_cast<int>(Scr.getSize().Y); Y++) {
      Text += std::as_const(Scr)[Y].getBuffer() + "\n";
    }
    return Text;
  }

  /// Draws the crafting window and checks that it stays inside its frame
  std::string render() {
    const auto &Wdw = getWindow();
    const auto Text = render(Wdw);
    expectDrawnInside(Wdw, Text);
    return Text;
  }

  /// Checks that nothing was drawn outside of the window
  void expectDrawnInside(const CraftingController &Wdw,
                         const std::string &Text) {
    const auto Pos = Wdw.getPos();
    const auto Size = Wdw.getSize();
    for (int Y = 0; Y < static_cast<int>(Scr.getSize().Y); Y++) {
      const auto &Line = std::as_const(Scr)[Y].getBuffer();
      for (int X = 0; X < static_cast<int>(Line.size()); X++) {
        const bool Inside = X >= Pos.X && X < Pos.X + int(Size.X) &&
                            Y >= Pos.Y && Y < Pos.Y + int(Size.Y);
        if (!Inside && Line.at(X) != ' ') {
          ADD_FAILURE() << "Drawn outside of the window at " << X << ", " << Y
                        << "\n"
                        << Text;
          return;
        }
      }
    }
  }

  /// Returns the color of the first character of \p Text on the screen, needs
  /// render()
  cxxg::types::TermColor getTextColor(const std::string &Text) {
    for (int Y = 0; Y < static_cast<int>(Scr.getSize().Y); Y++) {
      const auto &Row = std::as_const(Scr)[Y];
      const auto X = Row.getBuffer().find(Text);
      if (X != std::string::npos) {
        return Row.getColorInfo().at(X);
      }
    }
    ADD_FAILURE() << "Not on screen: " << Text;
    return cxxg::types::Color::NONE;
  }

  /// Returns the color of the header "[<Name>]" of a column, needs render()
  cxxg::types::TermColor getHeaderColor(const std::string &Name) {
    const int Y = getWindow().getPos().Y + 2;
    const auto &Row = std::as_const(Scr)[Y];
    const auto X = Row.getBuffer().find("[" + Name + "]");
    if (X == std::string::npos) {
      ADD_FAILURE() << "No header " << Name;
      return cxxg::types::Color::NONE;
    }
    return Row.getColorInfo().at(X + 1);
  }

  /// Returns the color of the selection marker in front of \p Text, or nothing
  /// if \p Text is not selected, needs render()
  std::optional<cxxg::types::TermColor>
  getMarkerColor(const std::string &Text) {
    for (int Y = 0; Y < static_cast<int>(Scr.getSize().Y); Y++) {
      const auto &Row = std::as_const(Scr)[Y];
      const auto X = Row.getBuffer().find(Text);
      if (X == std::string::npos) {
        continue;
      }
      for (std::size_t Offset = 1; Offset <= 2 && Offset <= X; Offset++) {
        if (Row.getBuffer().at(X - Offset) == '>') {
          return Row.getColorInfo().at(X - Offset);
        }
      }
      return std::nullopt;
    }
    ADD_FAILURE() << "Not on screen: " << Text;
    return std::nullopt;
  }

  /// Returns the scroll markers of the result column, needs render()
  std::pair<bool, bool> getScrollMarkers() {
    const auto Pos = getWindow().getPos();
    const auto Size = getWindow().getSize();
    const int X = Pos.X + static_cast<int>(Size.X) - 2;
    const int FirstY = Pos.Y + 3;
    const int LastY = Pos.Y + static_cast<int>(Size.Y) - 4;
    return {std::as_const(Scr)[FirstY].getBuffer().at(X) == '^',
            std::as_const(Scr)[LastY].getBuffer().at(X) == 'v'};
  }

  /// Returns the text of the item tooltip opened with info, or nothing
  std::string getTooltipText() {
    const auto *Tooltip = Ctrl.getWindowOfType<rogue::ui::ItemTooltip>();
    if (!Tooltip) {
      return "";
    }
    return render(*Tooltip);
  }

  static bool contains(const std::string &Text, const std::string &Str) {
    return Text.find(Str) != std::string::npos;
  }

  rogue::EventHub Hub;
  rogue::ItemDatabase ItemDb;
  rogue::CraftingDatabase CraftingDb;
  rogue::CraftingHandler Crafter;

  entt::registry Reg;
  entt::entity Player = entt::null;
  MessageListener Listener;

  std::stringstream Out;
  cxxg::Screen Scr{ScreenSize, Out, false};
  rogue::ui::Controller Ctrl{Scr};
};

TEST_F(CraftingUITest, WorkBenchOpensCraftingWindow) {
  const auto EntityDb =
      rogue::EntityDatabase::load(ItemDb, DataDir / "entity_db.json");
  rogue::EntityFactory Factory(Reg, EntityDb);
  const auto Bench =
      Factory.createEntity(EntityDb.getEntityTemplateId("work_bench"));

  const auto &ITC = Reg.get<rogue::InteractableComp>(Bench);
  ASSERT_EQ(ITC.Actions.size(), 1)
      << "Expect all crafting to go through a single action";
  EXPECT_EQ(ITC.Actions.at(0).Msg, "Craft");

  struct Connector : public rogue::EventHubConnector {};
  Connector EHC;
  EHC.setEventHub(&Hub);
  Hub.subscribe(Listener, &MessageListener::onCraftEvent);
  ITC.Actions.at(0).Execute(EHC, Player, Reg);
  ASSERT_EQ(Listener.CraftEvents.size(), 1);
  EXPECT_EQ(Listener.CraftEvents.at(0).Entity, Player);
  EXPECT_EQ(Listener.CraftEvents.at(0).Registry, &Reg);
}

TEST_F(CraftingUITest, WindowFitsAn80x24Terminal) {
  learnRecipe("Leather Boots");
  addItem("Leather Pants");
  openWorkBench();

  const auto &Wdw = getWindow();
  EXPECT_GE(Wdw.getPos().Y, 2) << "Expect the HUD rows to stay visible";
  EXPECT_LE(Wdw.getPos().X + int(Wdw.getSize().X), int(ScreenSize.X));
  EXPECT_LE(Wdw.getPos().Y + int(Wdw.getSize().Y), int(ScreenSize.Y));

  // Each tab is drawn inside of the window, see render()
  for (unsigned Tab = 0; Tab < CraftingController::NumTabs; Tab++) {
    render();
    pressTab(1);
  }

  // The HUD shows the floor, health, mana and target in about 51 columns
  // before the interaction hint
  EXPECT_LE(Wdw.getInteractMsg().size(), 80u - 51u) << Wdw.getInteractMsg();
}

TEST_F(CraftingUITest, ForgeShowsKnownAndUnknownRecipes) {
  learnRecipe("Leather Boots");
  addItem("Leather", 5);
  addItem("Iron Scrap", 12);
  openWorkBench();

  const auto Text = render();
  EXPECT_TRUE(contains(Text, "[Work Bench]"));
  EXPECT_TRUE(contains(Text, "[Forge]"));
  EXPECT_TRUE(contains(Text, "Leather Boots (1)"));
  EXPECT_TRUE(contains(Text, "??? (Helmet)"))
      << "Expect unknown recipes to show the result type";
  EXPECT_TRUE(contains(Text, "5/4"));
  EXPECT_TRUE(contains(Text, "12/2"));
  EXPECT_TRUE(contains(Text, "Can craft 1x"));
  EXPECT_FALSE(contains(Text, "??? (Crafting)"))
      << "Expect refine recipes not to be listed in the forge tab";
}

TEST_F(CraftingUITest, CraftOnceAndAll) {
  learnRecipe("Leather Boots");
  addItem("Leather", 12);
  addItem("Iron Scrap", 12);
  openWorkBench();

  press({Controls::Craft.Char});
  EXPECT_EQ(count("Leather Boots"), 1);
  EXPECT_EQ(count("Leather"), 8);
  EXPECT_EQ(count("Iron Scrap"), 10);

  press({Controls::CraftAll.Char});
  EXPECT_EQ(count("Leather Boots"), 3);
  EXPECT_EQ(count("Leather"), 0);
  EXPECT_EQ(count("Iron Scrap"), 6);
  EXPECT_TRUE(contains(render(), "Missing ingredients"));

  press({Controls::Craft.Char});
  EXPECT_EQ(count("Leather Boots"), 3);

  const std::vector<std::string> RefMessages = {
      "You crafted Leather Boots.", "You crafted 2x Leather Boots.",
      "You do not have the required items to craft Leather Boots."};
  EXPECT_EQ(Listener.Messages, RefMessages);
  // Boots are equipment, the recipe has the color of what it crafts
  EXPECT_EQ(Listener.Markups.front(),
            "You crafted {equipment}Leather Boots{/}.");
}

TEST_F(CraftingUITest, RecipeNamesHaveTheColorOfTheItemTheyCraft) {
  const auto Name = [this](const std::string &Recipe) {
    return rogue::ui::getRecipeNameMarkup(
        CraftingDb.getRecipe(CraftingDb.getRecipeId(Recipe)), ItemDb);
  };
  EXPECT_EQ(Name("Minor Health Potion"), "{consumable}Minor Health Potion{/}");
  // Returns a Fire Stone too, the tag is the orb's
  EXPECT_EQ(Name("Orb of Strength"), "{quest}Orb of Strength{/}");
  // Crafts Ash, Fire Stone and Charcoal, none named like the recipe
  EXPECT_EQ(Name("Burn Wooden Logs"), "Burn Wooden Logs");
}

TEST_F(CraftingUITest, CraftFromAnyColumn) {
  learnRecipe("Leather Boots");
  addItem("Leather", 4);
  addItem("Iron Scrap", 2);
  openWorkBench();

  press({Controls::MoveRight.Char, Controls::MoveRight.Char,
         Controls::Craft.Char});
  EXPECT_EQ(count("Leather Boots"), 1);
}

TEST_F(CraftingUITest, UnknownRecipeCanNotBeCrafted) {
  learnRecipe("Leather Boots");
  addItem("Leather", 20);
  addItem("Iron Scrap", 20);
  openWorkBench();

  // The unknown recipes follow the known ones
  press({Controls::MoveDown.Char});
  const auto Text = render();
  EXPECT_TRUE(contains(Text, "You do not know this")) << Text;
  press({Controls::Craft.Char, Controls::CraftAll.Char});
  EXPECT_EQ(count("Leather"), 20);
  EXPECT_EQ(count("Iron Scrap"), 20);
  ASSERT_EQ(Listener.Messages.size(), 2);
  EXPECT_TRUE(contains(Listener.Messages.at(0), "do not know this recipe"));
}

TEST_F(CraftingUITest, TabSelectsTheNextTab) {
  openWorkBench();
  EXPECT_TRUE(contains(render(), "[Forge]"));

  for (const auto *Name : {"[Refine]", "[Imbue]", "[Salvage]", "[Forge]"}) {
    press({Controls::NextTab.Char});
    EXPECT_TRUE(contains(render(), Name)) << "Expect the tab " << Name;
  }

  press({'2', '3', '4'});
  EXPECT_TRUE(contains(render(), "[Forge]"))
      << "Expect the number keys not to select tabs";
}

TEST_F(CraftingUITest, TabIsKeptFromTheWindowContainer) {
  openWorkBench();
  // Tab selects the next window of the container unless the active window
  // handles it itself
  EXPECT_TRUE(getWindow().capturesKey(Controls::NextTab.Char));
  EXPECT_FALSE(getWindow().capturesKey(Controls::MoveRight.Char));
}

TEST_F(CraftingUITest, LeftRightMoveTheFocusBetweenColumns) {
  learnRecipe("Leather Boots");
  addItem("Leather", 5);
  addItem("Iron Scrap", 12);
  openWorkBench();
  const auto Focus = CraftingController::FocusColor;
  const auto Header = CraftingController::HeaderColor;
  const auto Dim = CraftingController::DimColor;

  render();
  EXPECT_EQ(getHeaderColor("Recipes"), Focus);
  EXPECT_EQ(getHeaderColor("Ingredients"), Header);
  EXPECT_EQ(getHeaderColor("Result"), Header);
  EXPECT_EQ(getMarkerColor("Leather Boots"), Focus);
  EXPECT_EQ(getMarkerColor("Leather    "), Dim)
      << "Expect the selection of other columns to stay visible, dimmed";

  press({Controls::MoveRight.Char});
  render();
  EXPECT_EQ(getHeaderColor("Recipes"), Header);
  EXPECT_EQ(getHeaderColor("Ingredients"), Focus);
  EXPECT_EQ(getMarkerColor("Leather Boots"), Dim);
  EXPECT_EQ(getMarkerColor("Leather    "), Focus);

  // The focus stops at the last column
  press({Controls::MoveRight.Char, Controls::MoveRight.Char});
  render();
  EXPECT_EQ(getHeaderColor("Ingredients"), Header);
  EXPECT_EQ(getHeaderColor("Result"), Focus);
  EXPECT_TRUE(contains(render(), "[^v] scroll"));

  // And at the first one
  press({Controls::MoveLeft.Char, Controls::MoveLeft.Char,
         Controls::MoveLeft.Char});
  render();
  EXPECT_EQ(getHeaderColor("Recipes"), Focus);
  EXPECT_EQ(getHeaderColor("Result"), Header);
}

TEST_F(CraftingUITest, FocusMovesToColumnsWithNothingToSelect) {
  openWorkBench();
  pressTab(3);
  EXPECT_TRUE(contains(render(), "Nothing to salvage"));

  press({Controls::MoveRight.Char});
  render();
  EXPECT_EQ(getHeaderColor("Items"), CraftingController::HeaderColor);
  EXPECT_EQ(getHeaderColor("You get"), CraftingController::FocusColor);

  press({Controls::MoveRight.Char});
  render();
  EXPECT_EQ(getHeaderColor("You get"), CraftingController::HeaderColor);
  EXPECT_EQ(getHeaderColor("Item"), CraftingController::FocusColor);
}

TEST_F(CraftingUITest, UpDownSelectInTheFocusedColumn) {
  learnRecipe("Leather Boots");
  learnRecipe("Leather Pants");
  addItem("Leather", 5);
  addItem("Iron Scrap", 12);
  openWorkBench();

  // Select the second ingredient, the recipe stays selected
  press({Controls::MoveRight.Char, Controls::MoveDown.Char});
  render();
  EXPECT_TRUE(getMarkerColor("Leather Boots"));
  EXPECT_FALSE(getMarkerColor("Leather    "));
  EXPECT_TRUE(getMarkerColor("Iron Scrap"));

  // Info shows the selected ingredient
  press({Controls::Info.Char});
  EXPECT_TRUE(contains(getTooltipText(), "Iron Scrap"));
}

TEST_F(CraftingUITest, InfoShowsTheItemOfTheFocusedColumn) {
  learnRecipe("Leather Boots");
  openWorkBench();

  press({Controls::Info.Char});
  EXPECT_TRUE(contains(getTooltipText(), "Leather Boots"));
  press({Controls::CloseWindow.Char});

  press({Controls::MoveRight.Char, Controls::Info.Char});
  EXPECT_TRUE(contains(getTooltipText(), "Leather"));
  EXPECT_FALSE(contains(getTooltipText(), "Leather Boots"));
}

TEST_F(CraftingUITest, RefineMaterials) {
  learnRecipe("Leather");
  learnRecipe("Leather Boots");
  addItem("Leather Scrap", 7);
  openWorkBench();

  pressTab(1);
  auto Text = render();
  EXPECT_TRUE(contains(Text, "[Refine]"));
  EXPECT_TRUE(contains(Text, "Leather (2)"));
  EXPECT_FALSE(contains(Text, "Leather Boots"))
      << "Expect forge recipes not to be listed in the refine tab";

  press({Controls::CraftAll.Char});
  EXPECT_EQ(count("Leather"), 2);
  EXPECT_EQ(count("Leather Scrap"), 1);
}

TEST_F(CraftingUITest, ImbueItemWithPreview) {
  addItem("Leather Pants");
  addItem("Small Sword");
  addItem("Vampiric Shard");
  addItem("Blueberry", 3);
  openWorkBench();

  pressTab(2);
  auto Text = render();
  EXPECT_TRUE(contains(Text, "[Imbue]"));
  EXPECT_TRUE(contains(Text, "Leather Pants"));
  EXPECT_TRUE(contains(Text, "Small Sword"));
  EXPECT_TRUE(contains(Text, "Vampiric Shard")) << Text;
  EXPECT_FALSE(contains(Text, "Blueberry"))
      << "Expect food not to be offered for the pants, its healing effect "
         "would never trigger on them\n"
      << Text;

  // Select the sword, switch to the materials and add the shard
  press({Controls::MoveDown.Char, Controls::MoveRight.Char,
         Controls::AddMaterial.Char});
  Text = render();
  EXPECT_TRUE(contains(Text, "+ Vampiric Shard"));
  EXPECT_TRUE(contains(Text, "Life steal")) << "Expect a preview of the result";
  EXPECT_EQ(count("Vampiric Shard"), 1)
      << "Expect the preview not to use any materials";

  // There is only one shard
  press({Controls::AddMaterial.Char});
  press({Controls::Imbue.Char});
  EXPECT_EQ(count("Vampiric Shard"), 0);
  EXPECT_EQ(count("Blueberry"), 3);
  EXPECT_EQ(count("Small Sword"), 1);
  const auto &Imbued = getInv().getItem(getInv().size() - 1);
  EXPECT_EQ(Imbued.getName(), "Small Sword");
  EXPECT_TRUE(contains(rogue::ui::getItemText(Imbued), "Life steal"));

  const std::vector<std::string> RefMessages = {
      "You have no more Vampiric Shard.",
      "Imbued Small Sword with Vampiric Shard"};
  EXPECT_EQ(Listener.Messages, RefMessages);
}

TEST_F(CraftingUITest, ImbueResultIsAHintUntilMaterialsAreAdded) {
  addItem("Small Sword");
  addItem("Vampiric Shard");
  openWorkBench();

  pressTab(2);
  auto Text = render();
  EXPECT_TRUE(contains(Text, "Add materials to see")) << Text;
  EXPECT_FALSE(contains(Text, "A small sword"))
      << "Expect no item text before materials are added\n"
      << Text;

  press({Controls::MoveRight.Char, Controls::AddMaterial.Char});
  Text = render();
  EXPECT_FALSE(contains(Text, "Add materials to see")) << Text;
  EXPECT_TRUE(contains(Text, "Becomes:"));
  EXPECT_TRUE(contains(Text, "A small sword"));
}

TEST_F(CraftingUITest, EnterInTheItemsSwitchesToTheMaterials) {
  addItem("Small Sword");
  addItem("Vampiric Shard");
  openWorkBench();

  pressTab(2);
  press({Controls::AddMaterial.Char});
  auto Text = render();
  EXPECT_EQ(getHeaderColor("Materials"), CraftingController::FocusColor);
  EXPECT_FALSE(contains(Text, "+ Vampiric Shard"))
      << "Expect enter in the items not to add a material";

  press({Controls::AddMaterial.Char});
  EXPECT_TRUE(contains(render(), "+ Vampiric Shard"));
}

TEST_F(CraftingUITest, ImbueResultScrolls) {
  addItem("Small Sword");
  addItem("Leather Pants");
  addItem("Vampiric Shard", 12);
  openWorkBench();

  pressTab(2);
  press({Controls::MoveRight.Char});
  for (int Idx = 0; Idx < 12; Idx++) {
    press({Controls::AddMaterial.Char});
  }
  press({Controls::MoveRight.Char});
  render();
  EXPECT_EQ(getScrollMarkers(), std::make_pair(false, true))
      << "Expect a marker that there is more below";
  EXPECT_TRUE(contains(render(), "+ Vampiric Shard"));
  EXPECT_FALSE(contains(render(), "Dismantle"));

  press({Controls::MoveDown.Char});
  render();
  EXPECT_EQ(getScrollMarkers(), std::make_pair(true, true));

  // Scrolling stops at the end of the result
  for (int Idx = 0; Idx < 50; Idx++) {
    press({Controls::MoveDown.Char});
  }
  auto Text = render();
  EXPECT_EQ(getScrollMarkers(), std::make_pair(true, false));
  EXPECT_TRUE(contains(Text, "Dismantle")) << Text;

  press({Controls::MoveUp.Char});
  render();
  EXPECT_EQ(getScrollMarkers(), std::make_pair(true, true))
      << "Expect one up to leave the end";
  for (int Idx = 0; Idx < 50; Idx++) {
    press({Controls::MoveUp.Char});
  }
  render();
  EXPECT_EQ(getScrollMarkers(), std::make_pair(false, true));

  // Selecting another item drops the added materials and starts at the top
  press({Controls::MoveDown.Char});
  render();
  EXPECT_EQ(getScrollMarkers(), std::make_pair(true, true))
      << "Expect up and down to scroll while the result has the focus";
  press({Controls::MoveLeft.Char, Controls::MoveLeft.Char,
         Controls::MoveDown.Char});
  auto Text2 = render();
  EXPECT_EQ(getScrollMarkers(), std::make_pair(false, false));
  EXPECT_TRUE(contains(Text2, "Add materials to see")) << Text2;
}

TEST_F(CraftingUITest, ImbueUndoMaterial) {
  addItem("Small Sword");
  addItem("Vampiric Shard");
  openWorkBench();

  pressTab(2);
  press({Controls::MoveRight.Char, Controls::AddMaterial.Char,
         Controls::RemoveMaterial.Char});
  EXPECT_FALSE(contains(render(), "+ Vampiric Shard"));
  press({Controls::Imbue.Char});
  EXPECT_EQ(count("Vampiric Shard"), 1);
  ASSERT_EQ(Listener.Messages.size(), 1);
  EXPECT_EQ(Listener.Messages.at(0),
            "Add materials to imbue the item with first.");
}

TEST_F(CraftingUITest, SalvageItems) {
  addItem("Leather Pants");
  addItem("Iron Band", 3);
  openWorkBench();

  pressTab(3);
  auto Text = render();
  EXPECT_TRUE(contains(Text, "[Salvage]"));
  EXPECT_TRUE(contains(Text, "Leather Scrap"));

  press({Controls::Salvage.Char});
  EXPECT_EQ(count("Leather Pants"), 0);
  EXPECT_EQ(count("Leather Scrap"), 2);

  // The bands are now the first item, salvage the whole stack
  const auto Results =
      rogue::InventoryHandler::getDismantleResults(getInv().getItem(
          getInv().getItemIndexForId(ItemDb.getItemId("Iron Band")).value()));
  ASSERT_FALSE(Results.empty());
  const auto ResultCountBefore = count(Results.front().Name);
  press({Controls::SalvageAll.Char});
  EXPECT_EQ(count("Iron Band"), 0);
  EXPECT_EQ(count(Results.front().Name),
            ResultCountBefore + 3 * Results.front().Amount);

  ASSERT_EQ(Listener.Messages.size(), 2);
  EXPECT_EQ(Listener.Messages.at(0),
            "You salvaged Leather Pants into 2x Leather Scrap.");
  EXPECT_TRUE(
      contains(Listener.Messages.at(1), "You salvaged 3x Iron Band into"))
      << Listener.Messages.at(1);
}

TEST_F(CraftingUITest, UpdateShowsInventoryChangesFromOtherWindows) {
  addItem("Leather Pants");
  openWorkBench();
  pressTab(3);
  EXPECT_TRUE(contains(render(), "Leather Pants"));

  // Other windows change the inventory while the bench is open
  addItem("Iron Band", 3);
  getInv().takeItem(
      getInv().getItemIndexForId(ItemDb.getItemId("Leather Pants")).value());

  auto Text = render(getWindow(), /*Update=*/false);
  EXPECT_TRUE(contains(Text, "Leather Pants"))
      << "Expect drawing not to change the window, only the update\n"
      << Text;

  Text = render();
  EXPECT_FALSE(contains(Text, "Leather Pants")) << Text;
  EXPECT_TRUE(contains(Text, "Iron Band")) << Text;

  // The keys act on what the player sees
  press({Controls::SalvageAll.Char});
  EXPECT_EQ(count("Iron Band"), 0);
}

TEST_F(CraftingUITest, ResultScrollStopsAtTheEnd) {
  addItem("Small Sword");
  addItem("Vampiric Shard", 12);
  openWorkBench();
  pressTab(2);
  press({Controls::MoveRight.Char});
  for (int Idx = 0; Idx < 12; Idx++) {
    press({Controls::AddMaterial.Char});
  }
  press({Controls::MoveRight.Char});

  // Without drawing in between, one key press up leaves the end again
  for (int Idx = 0; Idx < 50; Idx++) {
    press({Controls::MoveDown.Char});
  }
  press({Controls::MoveUp.Char});
  render();
  EXPECT_EQ(getScrollMarkers(), std::make_pair(true, true));
}

TEST_F(CraftingUITest, ResultShowsTheItemTextInItsColors) {
  learnRecipe("Minor Health Potion");
  openWorkBench();
  const auto Text = render();
  EXPECT_FALSE(contains(Text, "{")) << Text;
  // Item lines are indented by two, a divider would read "  ------"
  EXPECT_FALSE(contains(Text, "  ------")) << Text;
  const auto &Th = rogue::ui::Theme::getDefault();
  EXPECT_EQ(getTextColor("Use:"), Th.Header);
  EXPECT_EQ(getTextColor("- Heals for 18HP"),
            cxxg::types::TermColor(cxxg::types::Color::NONE));
  EXPECT_EQ(getTextColor("This entry-level"), Th.Description);
  EXPECT_EQ(getTextColor("Consumable"), Th.Consumable);
}

TEST_F(CraftingUITest, CloseWindow) {
  openWorkBench();
  press({Controls::CloseWindow.Char});
  EXPECT_FALSE(Ctrl.hasCraftingUI());
}

} // namespace
