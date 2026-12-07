#include <cxxg/Screen.h>
#include <gtest/gtest.h>
#include <rogue/UI/ColorMarkup.h>
#include <sstream>
#include <utility>

namespace {

using cxxg::types::RgbColor;
using cxxg::types::TermColor;
using rogue::ui::ColorSpan;
using rogue::ui::getSpansInRange;
using rogue::ui::parseColorMarkup;
using rogue::ui::Theme;
using rogue::ui::writeColored;
namespace Color = cxxg::types::Color;

/// A theme with colors that differ from the default one
Theme getTestTheme() {
  Theme Th;
  Th.Damage = Color::RED;
  Th.Heal = Color::GREEN;
  Th.Header = RgbColor{1, 2, 3};
  return Th;
}

TEST(ColorMarkupTest, TagsTakeTheColorsOfTheTheme) {
  const auto Result = parseColorMarkup(
      "{header}Use:{/} {damage}5{/}/{heal}3{/}", getTestTheme());
  EXPECT_EQ(Result.Text, "Use: 5/3");
  EXPECT_EQ(Result.Spans, (std::vector<ColorSpan>{{0, 4, RgbColor{1, 2, 3}},
                                                  {5, 6, Color::RED},
                                                  {7, 8, Color::GREEN}}));
}

TEST(ColorMarkupTest, DefaultThemeColorsTags) {
  const auto Result = parseColorMarkup("{damage}5{/}");
  EXPECT_EQ(Result.Spans,
            (std::vector<ColorSpan>{{0, 1, Theme::getDefault().Damage}}));
}

TEST(ColorMarkupTest, SpansInRangeAreClippedAndRelative) {
  // Text "abcdef", "bcd" red and "f" green
  const auto Text =
      parseColorMarkup("a{damage}bcd{/}e{heal}f{/}", getTestTheme());
  EXPECT_EQ(getSpansInRange(Text, 2, 6),
            (std::vector<ColorSpan>{{0, 2, Color::RED}, {3, 4, Color::GREEN}}));
  EXPECT_EQ(getSpansInRange(Text, 0, 1), std::vector<ColorSpan>{});
  EXPECT_EQ(getSpansInRange(Text, 4, 5), std::vector<ColorSpan>{});
}

TEST(ColorMarkupTest, WriteColoredUsesTheDefaultOutsideOfSpans) {
  std::stringstream Out;
  cxxg::Screen Scr({10, 1}, Out, /*SetupTerminal=*/false);
  {
    // The accessor writes its last part when it goes away
    auto Row = Scr[0][0];
    writeColored(Row, "abcde", {{1, 2, Color::RED}, {3, 5, Color::GREEN}},
                 Color::BLUE);
  }
  const auto &Drawn = std::as_const(Scr)[0];
  EXPECT_EQ(Drawn.getBuffer().substr(0, 6), "abcde ");
  EXPECT_EQ(std::vector<TermColor>(Drawn.getColorInfo().begin(),
                                   Drawn.getColorInfo().begin() + 5),
            (std::vector<TermColor>{Color::BLUE, Color::RED, Color::BLUE,
                                    Color::GREEN, Color::GREEN}));
}

TEST(ColorMarkupTest, WriteColoredWithoutSpansUsesTheDefault) {
  std::stringstream Out;
  cxxg::Screen Scr({10, 1}, Out, /*SetupTerminal=*/false);
  {
    auto Row = Scr[0][0];
    writeColored(Row, "ab", {}, Color::BLUE);
  }
  const auto &Drawn = std::as_const(Scr)[0];
  EXPECT_EQ(Drawn.getBuffer().substr(0, 3), "ab ");
  EXPECT_EQ(Drawn.getColorInfo().at(0), TermColor(Color::BLUE));
  EXPECT_EQ(Drawn.getColorInfo().at(1), TermColor(Color::BLUE));
}

} // namespace
