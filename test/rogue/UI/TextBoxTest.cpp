#include <cxxg/Screen.h>
#include <gtest/gtest.h>
#include <rogue/UI/TextBox.h>
#include <sstream>
#include <utility>

namespace {

using cxxg::types::TermColor;
namespace Color = cxxg::types::Color;

class TextBoxTest : public ::testing::Test {
protected:
  /// Draws the box at the top left without padding and returns the row
  const cxxg::Row &drawRow(const rogue::ui::TextBox &TB, int Y) {
    Scr.clear();
    TB.draw(Scr);
    return std::as_const(Scr)[Y];
  }

  std::stringstream Out;
  cxxg::Screen Scr{{20, 5}, Out, /*SetupTerminal=*/false};
};

TEST_F(TextBoxTest, DrawsMarkupAsColoredTextWithoutTags) {
  rogue::ui::TextBox TB({0, 0}, {20, 5}, "Hit {red}12 dmg{/} now", {0, 0});
  const auto &Row = drawRow(TB, 0);
  EXPECT_EQ(Row.getBuffer().substr(0, 15), "Hit 12 dmg now ");
  const std::vector<TermColor> Expected = {cxxg::types::NoColor{},
                                           cxxg::types::NoColor{},
                                           cxxg::types::NoColor{},
                                           cxxg::types::NoColor{},
                                           Color::RED,
                                           Color::RED,
                                           Color::RED,
                                           Color::RED,
                                           Color::RED,
                                           Color::RED,
                                           cxxg::types::NoColor{},
                                           cxxg::types::NoColor{},
                                           cxxg::types::NoColor{},
                                           cxxg::types::NoColor{}};
  EXPECT_EQ(std::vector<TermColor>(Row.getColorInfo().begin(),
                                   Row.getColorInfo().begin() + 14),
            Expected);
}

TEST_F(TextBoxTest, ColorsFollowTheTextOntoWrappedLines) {
  // Width 10 wraps after "one two ", the green word starts the second line
  rogue::ui::TextBox TB({0, 0}, {10, 5}, "one two {green}three{/} four",
                        {0, 0});
  const auto &Line1 = drawRow(TB, 0);
  EXPECT_EQ(Line1.getBuffer().substr(0, 8), "one two ");
  EXPECT_EQ(Line1.getColorInfo().at(0), TermColor(cxxg::types::NoColor{}));
  const auto &Line2 = drawRow(TB, 1);
  EXPECT_EQ(Line2.getBuffer().substr(0, 10), "three four");
  EXPECT_EQ(Line2.getColorInfo().at(0), TermColor(Color::GREEN));
  EXPECT_EQ(Line2.getColorInfo().at(4), TermColor(Color::GREEN));
  EXPECT_EQ(Line2.getColorInfo().at(5), TermColor(cxxg::types::NoColor{}));
  EXPECT_EQ(Line2.getColorInfo().at(6), TermColor(cxxg::types::NoColor{}));
}

TEST_F(TextBoxTest, SetTextParsesTheMarkup) {
  rogue::ui::TextBox TB({0, 0}, {20, 5}, "old", {0, 0});
  TB.setText("{blue}new{/}");
  const auto &Row = drawRow(TB, 0);
  EXPECT_EQ(Row.getBuffer().substr(0, 4), "new ");
  EXPECT_EQ(Row.getColorInfo().at(0), TermColor(Color::BLUE));
  EXPECT_EQ(Row.getColorInfo().at(2), TermColor(Color::BLUE));
}

} // namespace
