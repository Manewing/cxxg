#ifndef ROGUE_UI_THEME_H
#define ROGUE_UI_THEME_H

#include <cxxg/Types.h>
#include <rogue/ItemType.h>
#include <rogue/TextMarkup.h>

namespace rogue::ui {

/// Colors of the UI. Texts tag what their parts mean (markup::Tag), the theme
/// gives each tag its color.
struct Theme {
  using Color = cxxg::types::TermColor;
  using Rgb = cxxg::types::RgbColor;

  Color Header = Rgb{230, 200, 90};
  Color Description = Rgb{150, 150, 150};
  Color CraftingOnly = Rgb{120, 160, 200};
  Color Damage = Rgb{235, 80, 65};
  Color Heal = Rgb{90, 210, 90};
  /// The HUD's colors of full mana and health
  Color Mana = Rgb{10, 140, 250};
  Color Health = Rgb{135, 250, 10};
  Color ActionPoints = Rgb{240, 150, 50};
  Color Stats = Rgb{190, 120, 230};
  Color Defense = Rgb{60, 190, 170};

  /// Item types, all equipment slots share one color
  Color Quest = Rgb{195, 196, 90};
  Color Consumable = Rgb{112, 124, 219};
  Color Crafting = Rgb{182, 186, 214};
  Color CraftingBase = Rgb{200, 160, 110};
  Color Equipment = Rgb{130, 160, 210};

  /// Item qualities
  Color Uncommon = Rgb{50, 150, 50};
  Color Rare = Rgb{185, 215, 50};
  Color Epic = Rgb{240, 125, 50};
  Color Legendary = Rgb{240, 60, 180};

  /// History and messages
  Color Name = Rgb{140, 130, 72};
  Color Buff = Rgb{90, 210, 90};
  Color Debuff = Rgb{235, 80, 65};
  Color Effect = Rgb{201, 198, 139};
  Color Warning = Rgb{255, 255, 25};
  Color Error = Rgb{255, 25, 25};
  Color Debug = Rgb{25, 255, 25};

  /// Keys of the controls
  Color Key = Rgb{120, 200, 220};

  /// Returns the color of the tag
  Color getColor(markup::Tag T) const;

  /// Returns the theme the game uses
  static const Theme &getDefault();
};

/// Returns the tag of an item type, e.g. Equipment for all equipment slots
markup::Tag getItemTypeTag(ItemType Type);

} // namespace rogue::ui

#endif // #ifndef ROGUE_UI_THEME_H
