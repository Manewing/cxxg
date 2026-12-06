#include <gtest/gtest.h>
#include <rogue/TextMarkup.h>

namespace {

using rogue::markup::escape;
using rogue::markup::getTag;
using rogue::markup::getTagName;
using rogue::markup::parse;
using rogue::markup::Tag;
using rogue::markup::tagged;
using rogue::markup::TagSpan;
using rogue::markup::toPlainText;

struct MarkupCase {
  std::string Markup;
  std::string ExpectedText;
  std::vector<TagSpan> ExpectedSpans;
};

void PrintTo(const MarkupCase &C, std::ostream *Out) { *Out << C.Markup; }

class TextMarkupTest : public ::testing::TestWithParam<MarkupCase> {};

TEST_P(TextMarkupTest, ParsesTextAndTags) {
  const auto &C = GetParam();
  const auto Result = parse(C.Markup);
  EXPECT_EQ(Result.Text, C.ExpectedText);
  EXPECT_EQ(Result.Spans, C.ExpectedSpans);
  EXPECT_EQ(toPlainText(C.Markup), C.ExpectedText);
}

INSTANTIATE_TEST_SUITE_P(
    Tags, TextMarkupTest,
    ::testing::Values(
        MarkupCase{"plain text", "plain text", {}}, MarkupCase{"", "", {}},
        MarkupCase{
            "a {damage}12 dmg{/} b", "a 12 dmg b", {{2, 8, Tag::Damage}}},
        MarkupCase{"{heal}+5{/}{mana}MP{/}",
                   "+5MP",
                   {{0, 2, Tag::Heal}, {2, 4, Tag::Mana}}},
        // Nested tags return to the enclosing tag
        MarkupCase{
            "{header}a{damage}b{/}c{/}d",
            "abcd",
            {{0, 1, Tag::Header}, {1, 2, Tag::Damage}, {2, 3, Tag::Header}}},
        // A tag without {/} lasts to the end
        MarkupCase{"x{heal}ab", "xab", {{1, 3, Tag::Heal}}},
        // Empty tagged parts have no span
        MarkupCase{"{damage}{/}a", "a", {}}));

INSTANTIATE_TEST_SUITE_P(
    LiteralText, TextMarkupTest,
    ::testing::Values(
        MarkupCase{"{{heal}", "{heal}", {}}, MarkupCase{"{{", "{", {}},
        // Unknown names, also the colors of older versions
        MarkupCase{"{nope}x", "{nope}x", {}},
        MarkupCase{"{red}x", "{red}x", {}},
        MarkupCase{"{#ff8000}x", "{#ff8000}x", {}},
        MarkupCase{"{Heal}x", "{Heal}x", {}}, MarkupCase{"a{/}b", "a{/}b", {}},
        MarkupCase{"{heal", "{heal", {}}, MarkupCase{"a}b", "a}b", {}}));

TEST(TextMarkupTagTest, NamesAreStable) {
  const std::vector<std::pair<Tag, std::string>> Expected = {
      {Tag::Header, "header"},
      {Tag::Description, "description"},
      {Tag::CraftingOnly, "crafting_only"},
      {Tag::Damage, "damage"},
      {Tag::Heal, "heal"},
      {Tag::Mana, "mana"},
      {Tag::Health, "health"},
      {Tag::ActionPoints, "ap"},
      {Tag::Stats, "stats"},
      {Tag::Defense, "defense"},
      {Tag::Quest, "quest"},
      {Tag::Consumable, "consumable"},
      {Tag::Crafting, "crafting"},
      {Tag::CraftingBase, "crafting_base"},
      {Tag::Equipment, "equipment"},
      {Tag::Uncommon, "uncommon"},
      {Tag::Rare, "rare"},
      {Tag::Epic, "epic"},
      {Tag::Legendary, "legendary"},
      {Tag::Name, "name"},
      {Tag::Buff, "buff"},
      {Tag::Debuff, "debuff"},
      {Tag::Effect, "effect"},
      {Tag::Warning, "warning"},
      {Tag::Error, "error"},
      {Tag::Debug, "debug"},
      {Tag::Key, "key"},
  };
  for (const auto &[T, Name] : Expected) {
    EXPECT_EQ(getTagName(T), Name);
    EXPECT_EQ(getTag(Name), T) << Name;
  }
  EXPECT_EQ(getTag("unknown"), std::nullopt);
  EXPECT_EQ(getTag(""), std::nullopt);
}

TEST(TextMarkupHelpersTest, EscapeDoublesOpeningBraces) {
  EXPECT_EQ(escape("a {heal} b}"), "a {{heal} b}");
  EXPECT_EQ(escape(""), "");
  EXPECT_EQ(toPlainText(escape("{heal}x{/}")), "{heal}x{/}");
}

TEST(TextMarkupHelpersTest, TaggedEscapesTheText) {
  EXPECT_EQ(tagged(Tag::Heal, "18HP"), "{heal}18HP{/}");
  EXPECT_EQ(tagged(Tag::Description, "a {b"), "{description}a {{b{/}");
  EXPECT_EQ(tagged(Tag::Heal, ""), "");
  EXPECT_EQ(parse(tagged(Tag::Damage, "{x}")).Spans,
            (std::vector<TagSpan>{{0, 3, Tag::Damage}}));
}

} // namespace
