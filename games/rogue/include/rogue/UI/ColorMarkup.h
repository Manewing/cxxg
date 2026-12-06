#ifndef ROGUE_UI_COLOR_MARKUP_H
#define ROGUE_UI_COLOR_MARKUP_H

#include <cxxg/Types.h>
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

/// A text with its color markup taken out
struct ColoredText {
  /// The text as it is shown
  std::string Text;

  /// The colored parts of the text, in order and not overlapping
  std::vector<ColorSpan> Spans;

  /// Returns the color of the character at \p Pos, NoColor if it has none
  cxxg::types::TermColor getColor(std::size_t Pos) const;
};

/// Parses a text with color markup:
///  - `{red}text{/}` shows text in a named color: red, green, yellow, blue or
///    grey
///  - `{#rrggbb}text{/}` shows text in a hex color, e.g. `{#ff8000}`
///  - Tags nest, `{/}` returns to the enclosing color. A color that is not
///    closed lasts to the end of the text.
///  - `{{` is a literal `{`
/// Anything else, e.g. an unknown color or a `{/}` without an open tag, stays
/// in the text as it is.
ColoredText parseColorMarkup(std::string_view Markup);

/// Returns \p Text with its braces escaped, so it shows as written
std::string escapeColorMarkup(std::string_view Text);

/// Returns the markup that shows \p Text in \p Color, or just \p Text if the
/// color is not an RGB color
std::string colorMarkup(std::string_view Text,
                        const cxxg::types::TermColor &Color);

/// Returns the spans of \p Text that color the part from \p Start up to but
/// excluding \p End, relative to \p Start
std::vector<ColorSpan> getSpansInRange(const ColoredText &Text,
                                       std::size_t Start, std::size_t End);

} // namespace rogue::ui

#endif // #ifndef ROGUE_UI_COLOR_MARKUP_H
