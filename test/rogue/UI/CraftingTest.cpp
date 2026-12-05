// Integration tests for the work bench: the crafting window driven by key
// presses on the game's item, crafting and entity data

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
#include <rogue/LevelDatabase.h>
#include <rogue/UI/Controller.h>
#include <rogue/UI/Controls.h>
#include <rogue/UI/Crafting.h>
#include <rogue/UI/Item.h>
#include <sstream>
#include <utility>

#ifndef ROGUE_DATA_DIR
#error "ROGUE_DATA_DIR must point to the build data directory of rogue"
#endif

namespace {

using rogue::ui::Controls;

const std::filesystem::path DataDir = ROGUE_DATA_DIR;

class MessageListener {
public:
  void onPlayerInfoMessageEvent(const rogue::PlayerInfoMessageEvent &E) {
    Messages.push_back(E.Message.str());
  }
  void onCraftEvent(const rogue::CraftEvent &E) { CraftEvents.push_back(E); }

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
    Reg.ctx().emplace<rogue::GameContext>(Ctx);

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

  void press(std::initializer_list<int> Keys) {
    for (const auto Key : Keys) {
      Ctrl.handleInput(Key);
    }
  }

  /// Draws the crafting window and returns the screen as text
  std::string render() {
    Scr.clear();
    const auto *Wdw = Ctrl.getWindowOfType<rogue::ui::CraftingController>();
    if (!Wdw) {
      return "";
    }
    Wdw->draw(Scr);
    std::string Text;
    for (int Y = 0; Y < static_cast<int>(Scr.getSize().Y); Y++) {
      Text += std::as_const(Scr)[Y].getBuffer() + "\n";
    }
    expectDrawnInside(*Wdw, Text);
    return Text;
  }

  /// Checks that nothing was drawn outside of the window
  void expectDrawnInside(const rogue::ui::CraftingController &Wdw,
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

  static bool contains(const std::string &Text, const std::string &Str) {
    return Text.find(Str) != std::string::npos;
  }

  rogue::EventHub Hub;
  rogue::ItemDatabase ItemDb;
  rogue::EntityDatabase EntityDb;
  rogue::LevelDatabase LevelDb;
  rogue::CraftingDatabase CraftingDb;
  rogue::CraftingHandler Crafter;
  rogue::GameContext Ctx{Hub, ItemDb, EntityDb, LevelDb, CraftingDb, Crafter};

  entt::registry Reg;
  entt::entity Player = entt::null;
  MessageListener Listener;

  std::stringstream Out;
  cxxg::Screen Scr{cxxg::types::Size{100, 30}, Out, false};
  rogue::ui::Controller Ctrl{Scr};
};

TEST_F(CraftingUITest, WorkBenchOpensCraftingWindow) {
  EntityDb = rogue::EntityDatabase::load(ItemDb, DataDir / "entity_db.json");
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

TEST_F(CraftingUITest, RefineMaterials) {
  learnRecipe("Leather");
  learnRecipe("Leather Boots");
  addItem("Leather Scrap", 7);
  openWorkBench();

  press({'2'});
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

  press({'3'});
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

TEST_F(CraftingUITest, ImbueUndoMaterial) {
  addItem("Small Sword");
  addItem("Vampiric Shard");
  openWorkBench();

  press({'3', Controls::MoveRight.Char, Controls::AddMaterial.Char,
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

  press({'4'});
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

TEST_F(CraftingUITest, CloseWindow) {
  openWorkBench();
  press({Controls::CloseWindow.Char});
  EXPECT_FALSE(Ctrl.hasCraftingUI());
}

} // namespace
