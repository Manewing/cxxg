// Item texts of real items, as tooltips and the work bench show them. The
// expected texts are reviewed against item_db.json. The tags say what each
// part is (TextMarkup.h), the theme colors them.

#include <gtest/gtest.h>
#include <rogue/ItemDatabase.h>
#include <rogue/Random.h>
#include <rogue/TextMarkup.h>
#include <rogue/UI/Item.h>

#ifndef ROGUE_DATA_DIR
#error "ROGUE_DATA_DIR must point to the build data directory of rogue"
#endif

namespace {

const std::filesystem::path DataDir = ROGUE_DATA_DIR;

class ItemTextTest : public ::testing::Test {
public:
  static void SetUpTestSuite() {
    ItemDb = rogue::ItemDatabase::load(DataDir / "item_db.json");
  }

  static std::string getText(const std::string &Name) {
    const auto It = ItemDb.createItem(ItemDb.getItemId(Name), /*Count=*/1,
                                      /*AllowEnchanting=*/false);
    return rogue::ui::getItemText(It);
  }

  static rogue::ItemDatabase ItemDb;
};

rogue::ItemDatabase ItemTextTest::ItemDb;

TEST_F(ItemTextTest, EffectsComeBeforeTheDescription) {
  EXPECT_EQ(
      getText("Minor Health Potion"),
      "{consumable}Consumable{/}\n"
      "{header}Use:{/}\n"
      "- Heals for {heal}18HP{/}\n"
      "{description}This entry-level potion offers a modest restoration of "
      "health, making it a valuable asset for those embarking on their "
      "initial quests. Its instability, however, limits its "
      "effectiveness, preventing further enhancements or extensions "
      "beyond its fundamental healing capabilities.{/}");
}

TEST_F(ItemTextTest, ItemWithoutEffectsHasNoDividers) {
  EXPECT_EQ(getText("Iron Ingot"), "{crafting}Crafting{/}\n"
                                   "{description}An iron ingot{/}");
}

TEST_F(ItemTextTest, DismantleListsOneResultPerLine) {
  EXPECT_EQ(getText("Wooden Shield"), "{equipment}Shield{/}\n"
                                      "{header}Equip:{/}\n"
                                      "- Chance to block {defense}10%{/}\n"
                                      "{header}Dismantle:{/}\n"
                                      "- 2x Iron Scrap\n"
                                      "{description}A shield of wood{/}");
}

TEST_F(ItemTextTest, CraftingOnlyEffectsHaveTheirOwnSection) {
  // A quest item cannot cast its skill, crafting passes it on
  EXPECT_EQ(getText("Striking I"),
            "{quest}Quest{/}, {crafting}Crafting{/}\n"
            "{header}Dismantle:{/}\n"
            "- 1x Rune Stone\n"
            "{crafting_only}Crafting only:{/}\n"
            "{header}Skill:{/} {ap}12AP{/} {mana}10MP{/}\n"
            "- Sweeping Strike I: Hits all surrounding enemies with "
            "{damage}70% melee damage{/}.\n"
            "{description}Rune spell that strikes targets in the surrounding "
            "area{/}");
}

TEST_F(ItemTextTest, EnhanceFilterFollowsTheType) {
  EXPECT_EQ(getText("Smiting I"),
            "{quest}Quest{/}, {crafting}Crafting{/}\n"
            "{header}Enhances:{/} Weapon\n"
            "{header}Dismantle:{/}\n"
            "- 1x Rune Stone\n"
            "{crafting_only}Crafting only:{/}\n"
            "{header}Adjacent skill:{/} {ap}15AP{/} {mana}10MP{/}\n"
            "- Smite I: Smite a single target with {damage}250% melee "
            "damage{/}.\n"
            "{description}A rune spell that smites the target with enormous "
            "power{/}");
}

TEST_F(ItemTextTest, AllEquipmentSlotsShareTheEquipmentTag) {
  const auto Text = getText("Leather Tunic");
  EXPECT_EQ(Text.substr(0, Text.find('\n')), "{equipment}Chest Plate{/}");
}

TEST_F(ItemTextTest, PlainTextHasNoTags) {
  EXPECT_EQ(rogue::markup::toPlainText(getText("Wooden Shield")),
            "Shield\n"
            "Equip:\n"
            "- Chance to block 10%\n"
            "Dismantle:\n"
            "- 2x Iron Scrap\n"
            "A shield of wood");
}

TEST_F(ItemTextTest, EveryItemTextReadsWithoutLeftoverMarkup) {
  // The data has no braces, a "{" in the plain text is a misspelled tag or a
  // missed escape. Enchanted rolls add the effects of their enchantments.
  rogue::random::seed(1);
  for (const auto &[Id, Proto] : ItemDb.getItemProtos()) {
    for (int Roll = 0; Roll < 10; Roll++) {
      const auto It = ItemDb.createItem(Id, /*Count=*/1,
                                        /*AllowEnchanting=*/Roll > 0);
      const auto Plain = rogue::markup::toPlainText(rogue::ui::getItemText(It));
      EXPECT_EQ(Plain.find('{'), std::string::npos) << Proto.Name << ":\n"
                                                    << Plain;
    }
  }
}

} // namespace
