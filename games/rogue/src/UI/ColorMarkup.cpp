#include <algorithm>
#include <rogue/UI/ColorMarkup.h>

namespace rogue::ui {

ColoredText parseColorMarkup(std::string_view Markup, const Theme &Th) {
  auto Marked = markup::parse(Markup);
  ColoredText Result;
  Result.Text = std::move(Marked.Text);
  Result.Spans.reserve(Marked.Spans.size());
  for (const auto &Span : Marked.Spans) {
    Result.Spans.push_back({Span.Start, Span.End, Th.getColor(Span.T)});
  }
  return Result;
}

std::vector<ColorSpan> getSpansInRange(const ColoredText &Text,
                                       std::size_t Start, std::size_t End) {
  std::vector<ColorSpan> Spans;
  for (const auto &Span : Text.Spans) {
    const auto SpanStart = std::max(Span.Start, Start);
    const auto SpanEnd = std::min(Span.End, End);
    if (SpanStart < SpanEnd) {
      Spans.push_back({SpanStart - Start, SpanEnd - Start, Span.Color});
    }
  }
  return Spans;
}

void writeColored(cxxg::RowAccessor &Out, std::string_view Text,
                  const std::vector<ColorSpan> &Spans,
                  const cxxg::types::TermColor &Default) {
  std::size_t Pos = 0;
  for (const auto &Span : Spans) {
    if (Pos < Span.Start) {
      Out << Default << Text.substr(Pos, Span.Start - Pos);
    }
    Out << Span.Color << Text.substr(Span.Start, Span.End - Span.Start);
    Pos = Span.End;
  }
  if (Pos < Text.size()) {
    Out << Default << Text.substr(Pos);
  }
}

} // namespace rogue::ui
