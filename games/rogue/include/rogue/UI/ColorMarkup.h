#ifndef ROGUE_UI_COLOR_MARKUP_H
#define ROGUE_UI_COLOR_MARKUP_H

#include <cxxg/Row.h>
#include <cxxg/Types.h>
#include <rogue/UI/Theme.h>
#include <string>
#include <string_view>
#include <vector>

namespace rogue::ui {

/// A part of a text drawn in one color, from Start up to but excluding End
struct ColorSpan {
  std::size_t Start = 0;
  std::size_t End = 0;
  cxxg::types::TermColor Color;
};

inline bool operator==(const ColorSpan &Lhs, const ColorSpan &Rhs) noexcept {
  return Lhs.Start == Rhs.Start && Lhs.End == Rhs.End && Lhs.Color == Rhs.Color;
}

/// A text with its tags replaced by colors
struct ColoredText {
  /// The text as it is shown
  std::string Text;

  /// The colored parts of the text, in order and not overlapping
  std::vector<ColorSpan> Spans;
};

/// Separates the text from its tags (see TextMarkup.h) and colors the tagged
/// parts as the theme says
ColoredText parseColorMarkup(std::string_view Markup,
                             const Theme &Th = Theme::getDefault());

/// Returns the spans of \p Text that color the part from \p Start up to but
/// excluding \p End, relative to \p Start
std::vector<ColorSpan> getSpansInRange(const ColoredText &Text,
                                       std::size_t Start, std::size_t End);

/// Writes \p Text to \p Out, the parts in \p Spans in their colors and the rest
/// in \p Default
void writeColored(cxxg::RowAccessor &Out, std::string_view Text,
                  const std::vector<ColorSpan> &Spans,
                  const cxxg::types::TermColor &Default);

} // namespace rogue::ui

#endif // #ifndef ROGUE_UI_COLOR_MARKUP_H
