#include <cctype>
#include <rogue/Components/Buffs.h>
#include <rogue/Components/Combat.h>
#include <rogue/Item.h>
#include <rogue/ItemEffect.h>
#include <rogue/ItemPrototype.h>
#include <rogue/TextMarkup.h>
#include <rogue/UI/Item.h>
#include <rogue/UI/Theme.h>
#include <sstream>

namespace rogue::ui {

cxxg::types::TermColor getColorForItemType(ItemType Type) {
  const auto &Th = Theme::getDefault();
  if (Type & ItemType::Quest) {
    return Th.Quest;
  }
  if (Type & ItemType::EquipmentMask) {
    return Th.Equipment;
  }
  if (Type & ItemType::Consumable) {
    return Th.Consumable;
  }
  if (Type & ItemType::Crafting) {
    return Th.Crafting;
  }
  return cxxg::types::Color::NONE;
}

namespace {

cxxg::types::TermColor
getColorForItemEffects(const std::vector<EffectInfo> &Effects,
                       CapabilityFlags Flags) {
  unsigned Count = 0;
  for (const auto &EffInfo : Effects) {
    if (dynamic_cast<const NullEffect *>(EffInfo.Effect.get())) {
      continue;
    }
    if (EffInfo.Attributes.Flags & Flags) {
      ++Count;
    }
  }
  if (Count <= 1) {
    return Theme::getDefault().Equipment;
  }
  if (Count <= 2) {
    return cxxg::types::RgbColor{50, 150, 50};
  }
  if (Count <= 3) {
    return cxxg::types::RgbColor{185, 215, 50};
  }
  if (Count <= 4) {
    return cxxg::types::RgbColor{240, 125, 50};
  }
  return cxxg::types::RgbColor{240, 60, 180};
}

} // namespace

cxxg::types::TermColor getColorForItem(const Item &It) {
  const auto AllEffects = It.getAllEffects();
  if (It.getType() & ItemType::EquipmentMask && AllEffects.size() > 1) {
    return getColorForItemEffects(AllEffects, CapabilityFlags::Equipment |
                                                  CapabilityFlags::Skill);
  }
  if (It.getType().is(ItemType::CraftingBase | ItemType::Consumable) &&
      AllEffects.size() > 1) {
    return getColorForItemEffects(AllEffects, CapabilityFlags::UseOn);
  }
  return getColorForItemType(It.getType());
}

namespace {

using markup::escape;
using markup::Tag;
using markup::tagged;

/// Single item type flags in the order ItemType::str() lists them
constexpr ItemType::ValueType TypeFlags[] = {
    ItemType::Ring,         ItemType::Amulet,     ItemType::Helmet,
    ItemType::ChestPlate,   ItemType::Pants,      ItemType::Boots,
    ItemType::Weapon,       ItemType::Shield,     ItemType::Ranged,
    ItemType::CraftingBase, ItemType::Consumable, ItemType::Quest,
    ItemType::Crafting,
};

/// Returns the item types, each tagged with its type
std::string getTypeLine(ItemType Type) {
  std::string Line;
  for (const auto Flag : TypeFlags) {
    if (!(Type & Flag)) {
      continue;
    }
    if (!Line.empty()) {
      Line += ", ";
    }
    Line += tagged(getItemTypeTag(Flag), ItemType(Flag).str());
  }
  return Line;
}

/// Capabilities in the order the item text lists them
const CapabilityFlags SectionFlags[] = {
    CapabilityFlags::Self | CapabilityFlags::UseOn,
    CapabilityFlags::Ranged | CapabilityFlags::UseOn,
    CapabilityFlags::Adjacent | CapabilityFlags::UseOn,
    CapabilityFlags::Self | CapabilityFlags::Skill,
    CapabilityFlags::Ranged | CapabilityFlags::Skill,
    CapabilityFlags::Adjacent | CapabilityFlags::Skill,
    CapabilityFlags::EquipOn,
    CapabilityFlags::Dismantle,
};

std::string formatCost(StatValue Cost, const char *Unit) {
  std::stringstream SS;
  SS << Cost << Unit;
  return SS.str();
}

bool hasFlag(const EffectInfo &EffInfo, CapabilityFlags Flag) {
  return !dynamic_cast<const NullEffect *>(EffInfo.Effect.get()) &&
         (EffInfo.Attributes.Flags & Flag) == Flag;
}

/// Returns the lines of the effects with the given capability: a header with
/// their costs, then one line per effect. Empty if there is none.
std::vector<std::string>
getCapabilityLines(const std::vector<EffectInfo> &AllEffects,
                   CapabilityFlags Flag) {
  EffectAttributes Attrs;
  std::vector<std::string> EffectLines;
  for (const auto &EffInfo : AllEffects) {
    if (!hasFlag(EffInfo, Flag)) {
      continue;
    }
    Attrs.addFrom(EffInfo.Attributes);
    // The header already says dismantle, list what it gives
    if (const auto *DE =
            dynamic_cast<const DismantleEffect *>(EffInfo.Effect.get())) {
      for (const auto &Result : DE->getResults()) {
        std::stringstream Line;
        Line << "- " << Result.Amount << "x " << escape(Result.Name);
        EffectLines.push_back(Line.str());
      }
      continue;
    }
    std::stringstream Line;
    Line << "- ";
    if (Flag & CapabilityFlags::Skill) {
      Line << escape(EffInfo.Effect->getName()) << ": ";
    }
    auto Description = EffInfo.Effect->getDescription();
    while (!Description.empty() && std::isspace(Description.back())) {
      Description.pop_back();
    }
    // Effects tag their descriptions themselves
    Line << Description;
    EffectLines.push_back(Line.str());
  }
  if (EffectLines.empty()) {
    return {};
  }

  std::stringstream Header;
  Header << tagged(Tag::Header, std::string(Flag.str()) + ":");
  if (Attrs.APCost > 0) {
    Header << " " << tagged(Tag::ActionPoints, formatCost(Attrs.APCost, "AP"));
  }
  if (Attrs.ManaCost > 0) {
    Header << " " << tagged(Tag::Mana, formatCost(Attrs.ManaCost, "MP"));
  }
  if (Attrs.HealthCost > 0) {
    Header << " " << tagged(Tag::Health, formatCost(Attrs.HealthCost, "HP"));
  }

  std::vector<std::string> Lines = {Header.str()};
  Lines.insert(Lines.end(), EffectLines.begin(), EffectLines.end());
  return Lines;
}

std::string joinLines(const std::vector<std::string> &Lines) {
  std::string Text;
  for (const auto &Line : Lines) {
    if (!Text.empty()) {
      Text += "\n";
    }
    Text += Line;
  }
  return Text;
}

} // namespace

std::string getItemEffectDescription(const Item &It) {
  const auto AllEffects = It.getAllEffects();
  std::vector<std::string> Lines;
  std::vector<std::string> CraftingOnlyLines;
  for (const auto Flag : SectionFlags) {
    const auto SectionLines = getCapabilityLines(AllEffects, Flag);
    auto &Target =
        ItemPrototype::canApply(It.getType(), Flag) ? Lines : CraftingOnlyLines;
    Target.insert(Target.end(), SectionLines.begin(), SectionLines.end());
  }
  if (!CraftingOnlyLines.empty()) {
    Lines.push_back(tagged(Tag::CraftingOnly, "Crafting only:"));
    Lines.insert(Lines.end(), CraftingOnlyLines.begin(),
                 CraftingOnlyLines.end());
  }
  return joinLines(Lines);
}

std::string getItemText(const Item &It) {
  std::vector<std::string> Lines = {getTypeLine(It.getType())};
  if (auto EhItFilter = It.getEnhanceFilterType()) {
    std::stringstream Filter;
    Filter << *EhItFilter;
    Lines.push_back(tagged(Tag::Header, "Enhances:") + " " +
                    escape(Filter.str()));
  }
  if (auto Effects = getItemEffectDescription(It); !Effects.empty()) {
    Lines.push_back(Effects);
  }
  if (!It.getDescription().empty()) {
    Lines.push_back(tagged(Tag::Description, It.getDescription()));
  }
  return joinLines(Lines);
}

} // namespace rogue::ui
