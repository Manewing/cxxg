// Effects tag the values of their descriptions by meaning (TextMarkup.h), so
// the UI can color damage, healing and mana.

#include <gtest/gtest.h>
#include <rogue/Components/Combat.h>
#include <rogue/ItemEffect.h>
#include <rogue/ItemEffectImpl.h>
#include <rogue/TextMarkup.h>

namespace {

using namespace rogue;

TEST(EffectDescriptionTest, HealTagsTheAmount) {
  EXPECT_EQ(HealItemEffect(18).getDescription(), "Heals for {heal}18HP{/}");
}

TEST(EffectDescriptionTest, DamageTagsTheAmount) {
  EXPECT_EQ(DamageItemEffect(7).getDescription(), "Deals {damage}7 damage{/}");
}

TEST(EffectDescriptionTest, ManaTagsTheAmount) {
  EXPECT_EQ(ManaItemEffect(5).getDescription(), "Restores {mana}5 mana{/}.");
}

TEST(EffectDescriptionTest, MeleeTagsDamageAndCosts) {
  MeleeAttackComp Comp;
  Comp.PhysDamage = 5;
  Comp.MagicDamage = 3;
  Comp.APCost = 10;
  Comp.ManaCost = 2;
  EXPECT_EQ(SetMeleeCompEffect(Comp).getDescription(),
            "melee {damage}5 phys.{/} {damage}3 magic{/} dmg. {ap}10AP{/} "
            "{mana}2MP{/}");
}

TEST(EffectDescriptionTest, RangedWithoutDamageHasNoTags) {
  RangedAttackComp Comp;
  Comp.PhysDamage = 0;
  Comp.MagicDamage = 0;
  EXPECT_EQ(SetRangedCompEffect(Comp).getDescription(), "no dmg.");
}

TEST(EffectDescriptionTest, SkillsTagTheirDamage) {
  EXPECT_EQ(SmiteEffect("Smite", 250).getDescription(),
            "Smite a single target with {damage}250% melee damage{/}.");
  EXPECT_EQ(SweepingStrikeEffect("Sweep", 70, Tile{}).getDescription(),
            "Hits all surrounding enemies with {damage}70% melee damage{/}.");
}

TEST(EffectDescriptionTest, AreaHitTagsEachDamage) {
  const DiscAreaHitEffect Effect(
      "Nova", /*Radius=*/3, /*PhysDamage=*/4, /*MagicDamage=*/12, std::nullopt,
      std::nullopt, std::nullopt, Tile{},
      /*DecreasePercent=*/0, /*MinTicks=*/0, /*MaxTicks=*/0,
      /*DamageTargets=*/TargetGroup::Others,
      /*EffectTargets=*/TargetGroup::None, std::nullopt);
  EXPECT_EQ(Effect.getDescription(),
            "Hits all enemies in a 3 tile radius for {damage}12 magic{/} and "
            "{damage}4 phys.{/} damage.");
}

TEST(EffectDescriptionTest, SpawnEscapesTheEntityName) {
  const SpawnEntityEffect Effect("Rat {heal}", 0);
  EXPECT_EQ(markup::toPlainText(Effect.getDescription()), "Spawns Rat {heal}");
}

} // namespace
