#include <array>
#include <rogue/TextMarkup.h>
#include <utility>

namespace rogue::markup {

namespace {

constexpr std::array<std::pair<Tag, std::string_view>, 27> TagNames = {{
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
}};

} // namespace

std::string_view getTagName(Tag T) {
  for (const auto &[Candidate, Name] : TagNames) {
    if (Candidate == T) {
      return Name;
    }
  }
  return "";
}

std::optional<Tag> getTag(std::string_view Name) {
  for (const auto &[T, Candidate] : TagNames) {
    if (Candidate == Name) {
      return T;
    }
  }
  return std::nullopt;
}

MarkedText parse(std::string_view Markup) {
  MarkedText Result;
  std::vector<Tag> Tags;
  std::size_t SpanStart = 0;

  // Ends the span of the current tag at the current end of the text
  auto closeSpan = [&]() {
    if (!Tags.empty() && SpanStart < Result.Text.size()) {
      Result.Spans.push_back({SpanStart, Result.Text.size(), Tags.back()});
    }
    SpanStart = Result.Text.size();
  };

  std::size_t Pos = 0;
  while (Pos < Markup.size()) {
    if (Markup[Pos] != '{') {
      Result.Text.push_back(Markup[Pos++]);
      continue;
    }
    if (Markup.substr(Pos, 2) == "{{") {
      Result.Text.push_back('{');
      Pos += 2;
      continue;
    }
    const auto TagEnd = Markup.find('}', Pos);
    if (TagEnd == std::string_view::npos) {
      Result.Text.push_back(Markup[Pos++]);
      continue;
    }
    const auto Name = Markup.substr(Pos + 1, TagEnd - Pos - 1);
    if (Name == "/" && !Tags.empty()) {
      closeSpan();
      Tags.pop_back();
      Pos = TagEnd + 1;
      continue;
    }
    if (const auto T = getTag(Name)) {
      closeSpan();
      Tags.push_back(*T);
      Pos = TagEnd + 1;
      continue;
    }
    Result.Text.push_back(Markup[Pos++]);
  }
  closeSpan();
  return Result;
}

std::string toPlainText(std::string_view Markup) { return parse(Markup).Text; }

std::string escape(std::string_view Text) {
  std::string Escaped;
  Escaped.reserve(Text.size());
  for (const char C : Text) {
    if (C == '{') {
      Escaped.push_back('{');
    }
    Escaped.push_back(C);
  }
  return Escaped;
}

std::string tagged(Tag T, std::string_view Text) {
  if (Text.empty()) {
    return "";
  }
  std::string Result = "{";
  Result += getTagName(T);
  Result += "}";
  Result += escape(Text);
  Result += "{/}";
  return Result;
}

} // namespace rogue::markup
