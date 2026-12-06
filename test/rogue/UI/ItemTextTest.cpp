// Item texts of real items, as tooltips and the work bench show them. The
// expected texts are reviewed against item_db.json. Colors: type in the item's
// color, headers in yellow (#e6c85a), mana costs in the HUD's mana color,
// "Crafting only:" in blue (#78a0c8) and the description in grey (#969696).

#include <gtest/gtest.h>
#include <rogue/ItemDatabase.h>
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
  EXPECT_EQ(getText("Minor Health Potion"),
            "{#707cdb}Consumable{/}\n"
            "{#e6c85a}Use:{/}\n"
            "- Heals for 18HP\n"
            "{#969696}This entry-level potion offers a modest restoration of "
            "health, making it a valuable asset for those embarking on their "
            "initial quests. Its instability, however, limits its "
            "effectiveness, preventing further enhancements or extensions "
            "beyond its fundamental healing capabilities.{/}");
}

TEST_F(ItemTextTest, ItemWithoutEffectsHasNoDividers) {
  EXPECT_EQ(getText("Iron Ingot"), "{#b6bad6}Crafting{/}\n"
                                   "{#969696}An iron ingot{/}");
}

TEST_F(ItemTextTest, DismantleListsOneResultPerLine) {
  EXPECT_EQ(getText("Wooden Shield"), "{#82a0d2}Shield{/}\n"
                                      "{#e6c85a}Equip:{/}\n"
                                      "- Chance to block 10%\n"
                                      "{#e6c85a}Dismantle:{/}\n"
                                      "- 2x Iron Scrap\n"
                                      "{#969696}A shield of wood{/}");
}

TEST_F(ItemTextTest, CraftingOnlyEffectsHaveTheirOwnSection) {
  // A quest item cannot cast its skill, crafting passes it on
  EXPECT_EQ(getText("Striking I"),
            "{#c3c45a}Quest, Crafting{/}\n"
            "{#e6c85a}Dismantle:{/}\n"
            "- 1x Rune Stone\n"
            "{#78a0c8}Crafting only:{/}\n"
            "{#e6c85a}Skill:{/} 12AP {#0a8cfa}10MP{/}\n"
            "- Sweeping Strike I: Hits all surrounding enemies with 70% "
            "melee damage.\n"
            "{#969696}Rune spell that strikes targets in the surrounding "
            "area{/}");
}

TEST_F(ItemTextTest, EnhanceFilterFollowsTheType) {
  EXPECT_EQ(getText("Smiting I"),
            "{#c3c45a}Quest, Crafting{/}\n"
            "{#e6c85a}Enhances:{/} Weapon\n"
            "{#e6c85a}Dismantle:{/}\n"
            "- 1x Rune Stone\n"
            "{#78a0c8}Crafting only:{/}\n"
            "{#e6c85a}Adjacent skill:{/} 15AP {#0a8cfa}10MP{/}\n"
            "- Smite I: Smite a single target with 250% melee damage.\n"
            "{#969696}A rune spell that smites the target with enormous "
            "power{/}");
}

} // namespace
