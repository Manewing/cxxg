#ifndef ROGUE_UI_ITEM_H
#define ROGUE_UI_ITEM_H

#include <cxxg/Types.h>
#include <rogue/EffectInfo.h>
#include <rogue/ItemType.h>
#include <string>
#include <vector>

namespace rogue {
class Item;
}

namespace rogue::ui {

cxxg::types::TermColor getColorForItemType(ItemType Type);

cxxg::types::TermColor getColorForItem(const Item &It);

/// Returns what the item does, tagged as in TextMarkup.h: per capability a
/// header with its costs and one line per effect, then the effects only
/// crafting passes on
std::string getItemEffectDescription(const Item &It);

/// Returns the text of an item's tooltip, tagged as in TextMarkup.h, without
/// blank or divider lines: its types, the enhance filter, its effects and its
/// description. markup::toPlainText() gives the text without tags.
std::string getItemText(const Item &It);

} // namespace rogue::ui

#endif // ROGUE_UI_ITEM_H
