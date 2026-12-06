#include <rogue/UI/Theme.h>

namespace rogue::ui {

Theme::Color Theme::getColor(markup::Tag T) const {
  switch (T) {
  case markup::Tag::Header:
    return Header;
  case markup::Tag::Description:
    return Description;
  case markup::Tag::CraftingOnly:
    return CraftingOnly;
  case markup::Tag::Damage:
    return Damage;
  case markup::Tag::Heal:
    return Heal;
  case markup::Tag::Mana:
    return Mana;
  case markup::Tag::Health:
    return Health;
  case markup::Tag::ActionPoints:
    return ActionPoints;
  case markup::Tag::Stats:
    return Stats;
  case markup::Tag::Defense:
    return Defense;
  case markup::Tag::Quest:
    return Quest;
  case markup::Tag::Consumable:
    return Consumable;
  case markup::Tag::Crafting:
    return Crafting;
  case markup::Tag::CraftingBase:
    return CraftingBase;
  case markup::Tag::Equipment:
    return Equipment;
  case markup::Tag::Uncommon:
    return Uncommon;
  case markup::Tag::Rare:
    return Rare;
  case markup::Tag::Epic:
    return Epic;
  case markup::Tag::Legendary:
    return Legendary;
  case markup::Tag::Name:
    return Name;
  case markup::Tag::Buff:
    return Buff;
  case markup::Tag::Debuff:
    return Debuff;
  case markup::Tag::Effect:
    return Effect;
  case markup::Tag::Warning:
    return Warning;
  case markup::Tag::Error:
    return Error;
  case markup::Tag::Debug:
    return Debug;
  case markup::Tag::Key:
    return Key;
  }
  return cxxg::types::Color::NONE;
}

const Theme &Theme::getDefault() {
  static const Theme Default;
  return Default;
}

markup::Tag getItemTypeTag(ItemType Type) {
  if (Type & ItemType::Quest) {
    return markup::Tag::Quest;
  }
  if (Type & ItemType::Consumable) {
    return markup::Tag::Consumable;
  }
  if (Type & ItemType::CraftingBase) {
    return markup::Tag::CraftingBase;
  }
  if (Type & ItemType::Crafting) {
    return markup::Tag::Crafting;
  }
  return markup::Tag::Equipment;
}

} // namespace rogue::ui
