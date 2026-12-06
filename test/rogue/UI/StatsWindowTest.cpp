#include <cxxg/Screen.h>
#include <gtest/gtest.h>
#include <rogue/Components/Buffs.h>
#include <rogue/Components/Combat.h>
#include <rogue/Components/Stats.h>
#include <rogue/UI/Controller.h>
#include <rogue/UI/Controls.h>
#include <rogue/UI/Stats.h>
#include <rogue/UI/Theme.h>
#include <sstream>
#include <utility>

namespace {

using cxxg::types::TermColor;

/// A value on the screen and the color of its first character
struct Value {
  std::string Text;
  TermColor Color;

  bool operator==(const Value &Other) const {
    return Text == Other.Text && Color == Other.Color;
  }
};

std::ostream &operator<<(std::ostream &Out, const Value &V) {
  return Out << "\"" << V.Text << "\" in " << V.Color;
}

class StatsWindowTest : public ::testing::Test {
protected:
  void SetUp() override {
    // All stats are zero, so the effective attacks and armor are the base ones
    Reg.emplace<rogue::StatsComp>(Entity);
    Reg.emplace<rogue::AgilityComp>(Entity, /*Agility=*/11.0, /*AP=*/7.5);
    auto &Armor = Reg.emplace<rogue::ArmorBuffComp>(Entity);
    Armor.PhysArmor = 4;
    Armor.MagicArmor = 6;
    auto &Melee = Reg.emplace<rogue::MeleeAttackComp>(Entity);
    Melee.PhysDamage = 12;
    Melee.MagicDamage = 3;
    auto &Ranged = Reg.emplace<rogue::RangedAttackComp>(Entity);
    Ranged.PhysDamage = 8;
    Ranged.MagicDamage = 0;
  }

  void render() {
    rogue::ui::StatsController Wdw(Ctrl, Reg.get<rogue::StatsComp>(Entity),
                                   Entity, Reg);
    Wdw.update();
    Wdw.draw(Scr);
  }

  /// Returns the value after \p Label in the row that shows \p RowLabel
  Value getValue(const std::string &RowLabel, const std::string &Label) {
    for (int Y = 0; Y < static_cast<int>(Scr.getSize().Y); Y++) {
      const auto &Row = std::as_const(Scr)[Y];
      const auto &Buffer = Row.getBuffer();
      const auto RowX = Buffer.find(RowLabel);
      if (RowX == std::string::npos) {
        continue;
      }
      const auto LabelX = Buffer.find(Label, RowX);
      if (LabelX == std::string::npos) {
        break;
      }
      const auto Start = Buffer.find_first_not_of(' ', LabelX + Label.size());
      const auto End = Buffer.find(' ', Start);
      return {Buffer.substr(Start, End - Start), Row.getColorInfo().at(Start)};
    }
    ADD_FAILURE() << "Not on screen: " << RowLabel << " ... " << Label;
    return {};
  }

  std::stringstream Out;
  cxxg::Screen Scr{{80, 24}, Out, /*SetupTerminal=*/false};
  rogue::ui::Controller Ctrl{Scr};
  entt::registry Reg;
  entt::entity Entity = Reg.create();
  const rogue::ui::Theme &Th = rogue::ui::Theme::getDefault();
};

TEST_F(StatsWindowTest, InteractMessageOffersNoSpendingOfPoints) {
  // There are no stat points to spend, so [e] would do nothing
  rogue::ui::StatsController Wdw(Ctrl, Reg.get<rogue::StatsComp>(Entity),
                                 Entity, Reg);
  EXPECT_EQ(Wdw.getInteractMsg(), "[^/q] Nav./Info");
}

TEST(StatDescriptionTest, SaysWhatEachStatDoes) {
  // The values follow Components/Combat.cpp, ArmorBuffComp and the
  // StatsSystem constants of 9.1 health per Vit and 9.1 mana per Int
  const std::pair<std::string, std::string> Cases[] = {
      {"Str", "Each point adds 1 {damage}physical melee damage{/} and raises "
              "it by 1%."},
      {"Dex", "Each point adds 1 {damage}physical ranged damage{/} and raises "
              "it by 1%. It also raises {ap}agility{/}, the action points "
              "gained per tick, each point a bit less."},
      {"Int", "Each point adds {mana}9.1 max. mana{/} and faster mana "
              "regeneration. It adds 1 {damage}magic damage{/} to attacks "
              "that deal it and raises it by 1%, and raises {defense}magic "
              "armor{/} by 0.5%."},
      {"Vit", "Each point adds {health}9.1 max. health{/} and faster health "
              "regeneration, and raises {defense}armor{/} by 0.5%."},
      {"Luck", ""},
  };
  for (const auto &[Stat, Expected] : Cases) {
    EXPECT_EQ(rogue::ui::getStatDescription(Stat), Expected) << Stat;
  }
}

TEST_F(StatsWindowTest, InfoShowsWhatStrengthDoesFirst) {
  Ctrl.setStatsUI(Entity, Reg);
  Ctrl.handleInput(rogue::ui::Controls::Info.Char);
  Ctrl.update();
  Ctrl.draw(0, {}, {});

  // Str, the first stat, is selected when the window opens
  bool Found = false;
  for (int Y = 0; Y < static_cast<int>(Scr.getSize().Y); Y++) {
    const auto &Row = std::as_const(Scr)[Y];
    const auto X = Row.getBuffer().find("physical melee");
    if (X != std::string::npos) {
      Found = true;
      EXPECT_EQ(Row.getColorInfo().at(X), Th.Damage);
    }
  }
  EXPECT_TRUE(Found);
}

TEST_F(StatsWindowTest, StatsAreInTheStatsColor) {
  auto &Stats = Reg.get<rogue::StatsComp>(Entity);
  Stats.Base.Dex = 3;
  Stats.Bonus.Dex = 2;
  render();
  // Str is selected, its value keeps the color
  EXPECT_EQ(getValue("Str:", "Str:"), (Value{"0+0", Th.Stats}));
  EXPECT_EQ(getValue("Dex:", "Dex:"), (Value{"3+2", Th.Stats}));
  EXPECT_EQ(getValue("Int:", "Int:"), (Value{"0+0", Th.Stats}));
  EXPECT_EQ(getValue("Vit:", "Vit:"), (Value{"0+0", Th.Stats}));
}

TEST_F(StatsWindowTest, ActionPointsAreInTheirColorAndAgilityIsNot) {
  render();
  EXPECT_EQ(getValue("Agility", "AP:"), (Value{"7.5", Th.ActionPoints}));
  EXPECT_EQ(getValue("Agility", "AG:"),
            (Value{"11.0", TermColor(cxxg::types::Color::NONE)}));
}

TEST_F(StatsWindowTest, ArmorIsInTheDefenseColor) {
  render();
  EXPECT_EQ(getValue("Armor", "Ph."), (Value{"4.0", Th.Defense}));
  EXPECT_EQ(getValue("Armor", "Ma."), (Value{"6.0", Th.Defense}));
}

TEST_F(StatsWindowTest, AttacksAreInTheDamageColor) {
  render();
  EXPECT_EQ(getValue("Melee", "Ph."), (Value{"12.0", Th.Damage}));
  EXPECT_EQ(getValue("Melee", "Ma."), (Value{"3.0", Th.Damage}));
  EXPECT_EQ(getValue("Ranged", "Ph."), (Value{"8.0", Th.Damage}));
  EXPECT_EQ(getValue("Ranged", "Ma."), (Value{"0.0", Th.Damage}));
}

TEST_F(StatsWindowTest, SeparatorsAfterValuesHaveNoColor) {
  render();
  // The "|" between the values would keep the color of the value before it
  EXPECT_EQ(getValue("Armor", "4.0"),
            (Value{"|", TermColor(cxxg::types::Color::NONE)}));
}

} // namespace
