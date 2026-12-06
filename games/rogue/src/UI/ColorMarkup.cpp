#include <optional>
#include <rogue/UI/ColorMarkup.h>

namespace rogue::ui {

namespace {

std::optional<int> parseHexDigit(char C) {
  if (C >= '0' && C <= '9') {
    return C - '0';
  }
  if (C >= 'a' && C <= 'f') {
    return C - 'a' + 10;
  }
  if (C >= 'A' && C <= 'F') {
    return C - 'A' + 10;
  }
  return std::nullopt;
}

/// Returns the color of a tag name, e.g. "red" or "#ff8000"
std::optional<cxxg::types::TermColor> parseColorName(std::string_view Name) {
  using namespace cxxg::types;
  if (Name == "red") {
    return Color::RED;
  }
  if (Name == "green") {
    return Color::GREEN;
  }
  if (Name == "yellow") {
    return Color::YELLOW;
  }
  if (Name == "blue") {
    return Color::BLUE;
  }
  if (Name == "grey") {
    return Color::GREY;
  }
  if (Name.size() != 7 || Name[0] != '#') {
    return std::nullopt;
  }
  std::uint8_t Channels[3] = {};
  for (std::size_t Idx = 0; Idx < 3; Idx++) {
    const auto High = parseHexDigit(Name[1 + Idx * 2]);
    const auto Low = parseHexDigit(Name[2 + Idx * 2]);
    if (!High || !Low) {
      return std::nullopt;
    }
    Channels[Idx] = static_cast<std::uint8_t>(*High * 16 + *Low);
  }
  return RgbColor{Channels[0], Channels[1], Channels[2]};
}

} // namespace

cxxg::types::TermColor ColoredText::getColor(std::size_t Pos) const {
  for (const auto &Span : Spans) {
    if (Pos >= Span.Start && Pos < Span.End) {
      return Span.Color;
    }
  }
  return cxxg::types::NoColor{};
}

ColoredText parseColorMarkup(std::string_view Markup) {
  ColoredText Result;
  std::vector<cxxg::types::TermColor> Colors;
  std::size_t SpanStart = 0;

  // Ends the span of the current color at the current end of the text
  auto closeSpan = [&]() {
    if (!Colors.empty() && SpanStart < Result.Text.size()) {
      Result.Spans.push_back({SpanStart, Result.Text.size(), Colors.back()});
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
    if (Name == "/" && !Colors.empty()) {
      closeSpan();
      Colors.pop_back();
      Pos = TagEnd + 1;
      continue;
    }
    if (const auto Color = parseColorName(Name)) {
      closeSpan();
      Colors.push_back(*Color);
      Pos = TagEnd + 1;
      continue;
    }
    Result.Text.push_back(Markup[Pos++]);
  }
  closeSpan();
  return Result;
}

} // namespace rogue::ui
