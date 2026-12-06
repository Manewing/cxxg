#ifndef ROGUE_TEXT_MARKUP_H
#define ROGUE_TEXT_MARKUP_H

#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

/// Texts shown to the player, like item and effect descriptions, mark what
/// their parts mean with tags, e.g. `Heals for {heal}18HP{/}`. The UI's theme
/// gives each tag a color, toPlainText() drops the tags.
///
///  - `{name}text{/}` tags text, names are those of getTagName()
///  - Tags nest, `{/}` returns to the enclosing tag. A tag that is not closed
///    lasts to the end of the text.
///  - `{{` is a literal `{`; text from the game data goes through escape()
///  - Anything else, e.g. an unknown name or a `{/}` without an open tag, stays
///    in the text as it is
namespace rogue::markup {

/// What a part of a text means
enum class Tag {
  /// Headers of item texts, e.g. "Use:"
  Header,
  /// Flavor text of items
  Description,
  /// Header of the effects only crafting passes on
  CraftingOnly,
  Damage,
  Heal,
  Mana,
  Health,
  /// Action points, e.g. the cost of an attack
  ActionPoints,
  /// Stat points, e.g. "Str: 2"
  Stats,
  /// Armor and the chance to block
  Defense,
  /// Item types
  Quest,
  Consumable,
  Crafting,
  CraftingBase,
  Equipment,
  /// Item qualities by the number of effects an item has, from two effects up
  Uncommon,
  Rare,
  Epic,
  Legendary,
  /// Names of entities
  Name,
  /// Buffs that help their target
  Buff,
  /// Buffs that harm their target
  Debuff,
  /// Buffs and effects that are neither
  Effect,
  Warning,
  Error,
  Debug,
  /// Keys of the controls, e.g. "[e]"
  Key,
};

/// Returns the name of the tag in texts, e.g. "heal"
std::string_view getTagName(Tag T);

/// Returns the tag with the given name, if there is one
std::optional<Tag> getTag(std::string_view Name);

/// A tagged part of a text, from Start up to but excluding End
struct TagSpan {
  std::size_t Start = 0;
  std::size_t End = 0;
  Tag T = Tag::Header;

  bool operator==(const TagSpan &Other) const {
    return Start == Other.Start && End == Other.End && T == Other.T;
  }
};

/// A text with its tags taken out
struct MarkedText {
  /// The text as it is shown
  std::string Text;

  /// The tagged parts of the text, in order and not overlapping. A nested tag
  /// replaces the enclosing one for its part.
  std::vector<TagSpan> Spans;
};

/// Separates the text from its tags
MarkedText parse(std::string_view Markup);

/// Returns the text without its tags
std::string toPlainText(std::string_view Markup);

/// Returns \p Text with its braces escaped, so it shows as written
std::string escape(std::string_view Text);

/// Returns \p Text, escaped, in the tag \p T
std::string tagged(Tag T, std::string_view Text);

/// Returns the values, written to a stream one after the other, in the tag
/// \p T, e.g. `taggedValue(Tag::Heal, 18, "HP")` is `{heal}18HP{/}`
template <typename... Ts> std::string taggedValue(Tag T, const Ts &...Values) {
  std::ostringstream SS;
  (SS << ... << Values);
  return tagged(T, SS.str());
}

} // namespace rogue::markup

#endif // #ifndef ROGUE_TEXT_MARKUP_H
