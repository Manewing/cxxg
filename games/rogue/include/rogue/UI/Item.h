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

/// Returns what the item does, as color markup: per capability a header with
/// its costs and one line per effect, then the effects only crafting passes on
std::string getItemEffectDescription(const Item &It);

/// Returns the text of an item's tooltip as color markup, without blank or
/// divider lines: its type, the enhance filter, its effects and, in grey, its
/// description. See parseColorMarkup().
std::string getItemText(const Item &It);

} // namespace rogue::ui

#endif // ROGUE_UI_ITEM_H
