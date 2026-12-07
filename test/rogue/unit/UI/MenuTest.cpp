#include <cxxg/Screen.h>
#include <gtest/gtest.h>
#include <rogue/TextMarkup.h>
#include <rogue/UI/Controls.h>
#include <rogue/UI/Menu.h>
#include <rogue/UI/TextBox.h>
#include <rogue/UI/Theme.h>
#include <sstream>
#include <utility>

namespace {

using rogue::ui::Controls;

TEST(MenuTextTest, KeyMarkupTagsTheKeyInBrackets) {
  EXPECT_EQ(Controls::Interact.getKeyMarkup(), "{key}[e]{/}");
  EXPECT_EQ(Controls::NextTab.getKeyMarkup(), "{key}[TAB]{/}");
  EXPECT_EQ(Controls::MoveUp.getKeyMarkup(), "{key}[^]{/}");
}

TEST(MenuTextTest, ControlsTakeOneLineEach) {
  EXPECT_EQ(rogue::ui::getControlsText(),
            "{header}Game{/}\n"
            "{key}[^]{/} Move up\n"
            "{key}[v]{/} Move down\n"
            "{key}[<]{/} Move left\n"
            "{key}[>]{/} Move right\n"
            "{key}[e]{/} Interact\n"
            "{key}[ ]{/} Rest\n"
            "{key}[0-9]{/} Cast skill of related item in equipment slot\n"
            "{header}UI{/}\n"
            "{key}[i]{/} Open inventory\n"
            "{key}[c]{/} Open character\n"
            "{key}[o]{/} Open equipment\n"
            "{key}[h]{/} Open history\n"
            "{key}[b]{/} Open buffs\n"
            "{key}[t]{/} Target object for info or attack\n"
            "{key}[m]{/} Move the window\n"
            "{key}[TAB]{/} Select next window\n"
            "{key}[V]{/} Select prev window\n"
            "{key}[ESC]{/} Close the window");
}

TEST(MenuTextTest, HelpTextsReadWithoutLeftoverMarkup) {
  for (const auto &Text :
       {rogue::ui::getControlsText(), rogue::ui::getHelpText(),
        rogue::ui::getHelpCombatText(), rogue::ui::getHelpCraftingText()}) {
    const auto Plain = rogue::markup::toPlainText(Text);
    EXPECT_EQ(Plain.find('{'), std::string::npos) << Plain;
  }
}

TEST(MenuTextTest, HelpTellsTheGoalAndWhereToStart) {
  const auto Help = rogue::ui::getHelpText();
  EXPECT_NE(Help.find("Your goal is to clear the dungeons around the hub and "
                      "leave through its final gate."),
            std::string::npos);
  EXPECT_NE(Help.find("The Old Sewers are open from the start."),
            std::string::npos);
}

TEST(MenuTextTest, HelpTagsKeysHeadersAndStats) {
  const auto Help = rogue::ui::getHelpText();
  EXPECT_NE(Help.find("{header}Welcome to Rogue{/}\n"), std::string::npos);
  EXPECT_NE(Help.find("interact with entities using ({key}[e]{/} Interact)."),
            std::string::npos);
  EXPECT_NE(Help.find(" - Your health ({health}HP{/})"), std::string::npos);
  EXPECT_NE(Help.find(" - Your mana ({mana}MP{/})"), std::string::npos);

  const auto Combat = rogue::ui::getHelpCombatText();
  EXPECT_NE(Combat.find("rest using ({key}[ ]{/} Rest)"), std::string::npos);

  // The crafting help names the keys of the work bench's controls
  const auto Crafting = rogue::ui::getHelpCraftingText();
  EXPECT_NE(Crafting.find("{header}Imbue:{/}\n"), std::string::npos);
  EXPECT_NE(Crafting.find("Craft once with {key}[x]{/}, or as often as your "
                          "items allow with {key}[A]{/}."),
            std::string::npos);
  EXPECT_NE(Crafting.find("{key}[d]{/} removes the last one"),
            std::string::npos);
}

TEST(MenuTextTest, ControlsDrawKeysInTheKeyColor) {
  std::stringstream Out;
  cxxg::Screen Scr({60, 22}, Out, /*SetupTerminal=*/false);
  rogue::ui::TextBox TB({0, 0}, {60, 22}, rogue::ui::getControlsText(), {0, 0});
  TB.draw(Scr);
  const auto &Th = rogue::ui::Theme::getDefault();
  const auto &Header = std::as_const(Scr)[0];
  EXPECT_EQ(Header.getBuffer().substr(0, 5), "Game ");
  EXPECT_EQ(Header.getColorInfo().at(0), Th.Header);
  const auto &First = std::as_const(Scr)[1];
  EXPECT_EQ(First.getBuffer().substr(0, 12), "[^] Move up ");
  EXPECT_EQ(First.getColorInfo().at(0), Th.Key);
  EXPECT_EQ(First.getColorInfo().at(2), Th.Key);
  EXPECT_EQ(First.getColorInfo().at(4),
            cxxg::types::TermColor(cxxg::types::Color::NONE));
}

} // namespace
