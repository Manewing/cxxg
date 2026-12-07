#include <gtest/gtest.h>
#include <rogue/UI/Theme.h>

namespace {

using rogue::ItemType;
using rogue::markup::Tag;
using rogue::ui::getItemTypeTag;
using rogue::ui::Theme;

TEST(ThemeTest, AllEquipmentSlotsShareOneTag) {
  for (const auto Slot :
       {ItemType::Ring, ItemType::Amulet, ItemType::Helmet,
        ItemType::ChestPlate, ItemType::Pants, ItemType::Boots,
        ItemType::Weapon, ItemType::Shield, ItemType::Ranged}) {
    EXPECT_EQ(getItemTypeTag(Slot), Tag::Equipment) << ItemType(Slot);
  }
}

TEST(ThemeTest, GeneralTypesHaveTheirOwnTags) {
  EXPECT_EQ(getItemTypeTag(ItemType::Quest), Tag::Quest);
  EXPECT_EQ(getItemTypeTag(ItemType::Consumable), Tag::Consumable);
  EXPECT_EQ(getItemTypeTag(ItemType::Crafting), Tag::Crafting);
  EXPECT_EQ(getItemTypeTag(ItemType::CraftingBase), Tag::CraftingBase);
}

TEST(ThemeTest, GetColorReturnsTheMemberOfTheTag) {
  Theme Th;
  Th.Damage = cxxg::types::RgbColor{1, 2, 3};
  Th.Equipment = cxxg::types::RgbColor{4, 5, 6};
  EXPECT_EQ(Th.getColor(Tag::Damage),
            cxxg::types::TermColor(cxxg::types::RgbColor{1, 2, 3}));
  EXPECT_EQ(Th.getColor(Tag::Equipment),
            cxxg::types::TermColor(cxxg::types::RgbColor{4, 5, 6}));
}

TEST(ThemeTest, StatsDefenseAndActionPointsHaveTheirOwnColors) {
  Theme Th;
  Th.ActionPoints = cxxg::types::RgbColor{1, 2, 3};
  Th.Stats = cxxg::types::RgbColor{4, 5, 6};
  Th.Defense = cxxg::types::RgbColor{7, 8, 9};
  EXPECT_EQ(Th.getColor(Tag::ActionPoints),
            cxxg::types::TermColor(cxxg::types::RgbColor{1, 2, 3}));
  EXPECT_EQ(Th.getColor(Tag::Stats),
            cxxg::types::TermColor(cxxg::types::RgbColor{4, 5, 6}));
  EXPECT_EQ(Th.getColor(Tag::Defense),
            cxxg::types::TermColor(cxxg::types::RgbColor{7, 8, 9}));
}

TEST(ThemeTest, QualitiesHaveTheColorsOfTheirTiers) {
  // Green, yellow-green, orange and pink as before the quality tags
  const Theme Th;
  EXPECT_EQ(Th.getColor(Tag::Uncommon),
            cxxg::types::TermColor(cxxg::types::RgbColor{50, 150, 50}));
  EXPECT_EQ(Th.getColor(Tag::Rare),
            cxxg::types::TermColor(cxxg::types::RgbColor{185, 215, 50}));
  EXPECT_EQ(Th.getColor(Tag::Epic),
            cxxg::types::TermColor(cxxg::types::RgbColor{240, 125, 50}));
  EXPECT_EQ(Th.getColor(Tag::Legendary),
            cxxg::types::TermColor(cxxg::types::RgbColor{240, 60, 180}));
}

} // namespace
