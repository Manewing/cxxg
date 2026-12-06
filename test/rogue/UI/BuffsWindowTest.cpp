#include <cxxg/Screen.h>
#include <gtest/gtest.h>
#include <rogue/Components/Buffs.h>
#include <rogue/Components/Combat.h>
#include <rogue/UI/Buffs.h>
#include <rogue/UI/Theme.h>
#include <sstream>
#include <utility>

namespace {

using rogue::ui::getBuffsText;

TEST(BuffsWindowTest, EntityWithoutBuffsOrAttacks) {
  entt::registry Reg;
  const auto Entity = Reg.create();
  EXPECT_EQ(getBuffsText(Reg, Entity), "No buffs active");
}

TEST(BuffsWindowTest, DebuffsAreThePlainDebuffs) {
  EXPECT_TRUE(rogue::PoisonDebuffComp().isDebuff());
  EXPECT_TRUE(rogue::BleedingDebuffComp().isDebuff());
  EXPECT_TRUE(rogue::BlindedDebuffComp().isDebuff());
  // Chance on hit to poison the target helps the one who has it
  EXPECT_FALSE(rogue::CoHTargetPoisonDebuffComp().isDebuff());
  EXPECT_FALSE(rogue::BlockBuffComp().isDebuff());
  EXPECT_FALSE(rogue::HealthRegenBuffComp().isDebuff());
}

TEST(BuffsWindowTest, BuffsAreMarkedAndAttacksTagged) {
  entt::registry Reg;
  const auto Entity = Reg.create();
  Reg.emplace<rogue::BlockBuffComp>(Entity).BlockChance = 10;
  Reg.emplace<rogue::PoisonDebuffComp>(Entity).init(0.5, 10.0, 2);
  auto &Melee = Reg.emplace<rogue::MeleeAttackComp>(Entity);
  Melee.PhysDamage = 10;
  Melee.MagicDamage = 0;
  Melee.APCost = 10;
  Melee.ManaCost = 2;

  EXPECT_EQ(getBuffsText(Reg, Entity),
            "{buff}+{/} Chance to block 10%\n"
            "{debuff}-{/} Poison reduces health by {damage}0.5 HP{/} every 2 "
            "ticks, for 10 ticks (2.5HP)\n"
            "{header}Melee:{/} {damage}10 phys. dmg.{/} (eff. 10), 10AP, "
            "{mana}2MP{/}");
}

TEST(BuffsWindowTest, UpdateShowsBuffsAddedAfterOpening) {
  entt::registry Reg;
  const auto Entity = Reg.create();
  rogue::ui::BuffsInfo Wdw(Entity, Reg);
  Reg.emplace<rogue::BlindedDebuffComp>(Entity).TicksLeft = 5;
  Wdw.update();

  std::stringstream Out;
  cxxg::Screen Scr({80, 24}, Out, /*SetupTerminal=*/false);
  Wdw.draw(Scr);
  for (int Y = 0; Y < 24; Y++) {
    const auto &Row = std::as_const(Scr)[Y];
    const auto X = Row.getBuffer().find("- Blinded for 5 ticks");
    if (X != std::string::npos) {
      EXPECT_EQ(Row.getColorInfo().at(X),
                rogue::ui::Theme::getDefault().Debuff);
      EXPECT_EQ(Row.getColorInfo().at(X + 2),
                cxxg::types::TermColor(cxxg::types::Color::NONE));
      return;
    }
  }
  ADD_FAILURE() << "The debuff is not on screen";
}

} // namespace
