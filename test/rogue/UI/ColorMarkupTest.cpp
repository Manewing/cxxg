#include <gtest/gtest.h>
#include <rogue/UI/ColorMarkup.h>

namespace {

using cxxg::types::RgbColor;
using cxxg::types::TermColor;
using rogue::ui::ColorSpan;
using rogue::ui::parseColorMarkup;
namespace Color = cxxg::types::Color;

struct MarkupCase {
  std::string Markup;
  std::string ExpectedText;
  std::vector<ColorSpan> ExpectedSpans;
};

void PrintTo(const MarkupCase &C, std::ostream *Out) { *Out << C.Markup; }

class ColorMarkupTest : public ::testing::TestWithParam<MarkupCase> {};

TEST_P(ColorMarkupTest, ParsesTextAndColors) {
  const auto &C = GetParam();
  const auto Result = parseColorMarkup(C.Markup);
  EXPECT_EQ(Result.Text, C.ExpectedText);
  EXPECT_EQ(Result.Spans, C.ExpectedSpans);
}

INSTANTIATE_TEST_SUITE_P(
    Tags, ColorMarkupTest,
    ::testing::Values(
        MarkupCase{"plain text", "plain text", {}}, MarkupCase{"", "", {}},
        MarkupCase{"a {red}12 dmg{/} b", "a 12 dmg b", {{2, 8, Color::RED}}},
        MarkupCase{"{green}+5{/}{blue}MP{/}",
                   "+5MP",
                   {{0, 2, Color::GREEN}, {2, 4, Color::BLUE}}},
        MarkupCase{"{yellow}a{/}{grey}b{/}",
                   "ab",
                   {{0, 1, Color::YELLOW}, {1, 2, Color::GREY}}},
        MarkupCase{"{#ff8000}x{/}", "x", {{0, 1, RgbColor{255, 128, 0}}}},
        MarkupCase{"{#FF8000}x{/}", "x", {{0, 1, RgbColor{255, 128, 0}}}},
        // Nested tags return to the enclosing color
        MarkupCase{
            "{red}a{blue}b{/}c{/}d",
            "abcd",
            {{0, 1, Color::RED}, {1, 2, Color::BLUE}, {2, 3, Color::RED}}},
        // A color without {/} lasts to the end
        MarkupCase{"x{green}ab", "xab", {{1, 3, Color::GREEN}}},
        // Empty colored parts have no span
        MarkupCase{"{red}{/}a", "a", {}}));

INSTANTIATE_TEST_SUITE_P(LiteralText, ColorMarkupTest,
                         ::testing::Values(MarkupCase{"{{red}", "{red}", {}},
                                           MarkupCase{"{{", "{", {}},
                                           MarkupCase{"{nope}x", "{nope}x", {}},
                                           MarkupCase{"a{/}b", "a{/}b", {}},
                                           MarkupCase{"{red", "{red", {}},
                                           MarkupCase{
                                               "{#12345g}x", "{#12345g}x", {}},
                                           MarkupCase{"{#fff}x", "{#fff}x", {}},
                                           MarkupCase{"a}b", "a}b", {}}));

TEST(ColoredTextTest, GetColorReturnsTheSpanColorOrNoColor) {
  const auto Result = parseColorMarkup("a{red}bc{/}d");
  EXPECT_EQ(Result.getColor(0), TermColor(cxxg::types::NoColor{}));
  EXPECT_EQ(Result.getColor(1), TermColor(Color::RED));
  EXPECT_EQ(Result.getColor(2), TermColor(Color::RED));
  EXPECT_EQ(Result.getColor(3), TermColor(cxxg::types::NoColor{}));
  EXPECT_EQ(Result.getColor(100), TermColor(cxxg::types::NoColor{}));
}

} // namespace
