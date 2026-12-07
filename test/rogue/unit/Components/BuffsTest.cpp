#include <gtest/gtest.h>
#include <rogue/Components/Buffs.h>

namespace {

TEST(BuffsTest, AdditiveBuff) {
  rogue::AdditiveBuff A, B;

  A.SourceCount = 5;
  B.SourceCount = 3;

  A.add(B);

  EXPECT_EQ(A.SourceCount, 8);
  EXPECT_EQ(B.SourceCount, 3);

  A.remove(B);

  EXPECT_EQ(A.SourceCount, 5);
  EXPECT_EQ(B.SourceCount, 3);
}

TEST(BuffsTest, TimedBuffTickExpired) {
  rogue::TimedBuff TB;

  TB.TicksLeft = 0;
  TB.TickPeriod = 0;
  TB.TickPeriodsLeft = 0;
  EXPECT_EQ(TB.totalTicksLeft(), 0);
  EXPECT_EQ(TB.tick(), rogue::TimedBuff::State::Expired);
  EXPECT_EQ(TB.totalTicksLeft(), 0);
  EXPECT_FALSE(TB.remove(TB));
}

TEST(BuffsTest, TimedBuffTickWaiting) {
  rogue::TimedBuff TB;

  TB.TicksLeft = 1;
  TB.TickPeriod = 0;
  TB.TickPeriodsLeft = 0;
  EXPECT_EQ(TB.totalTicksLeft(), 1);
  EXPECT_EQ(TB.tick(), rogue::TimedBuff::State::Waiting);
  EXPECT_EQ(TB.totalTicksLeft(), 0);
  EXPECT_EQ(TB.tick(), rogue::TimedBuff::State::Expired);
  EXPECT_EQ(TB.totalTicksLeft(), 0);
}

TEST(BuffsTest, TimedBuffTickActive) {
  rogue::TimedBuff TB;

  TB.TicksLeft = 0;
  TB.TickPeriod = 1;
  TB.TickPeriodsLeft = 1;
  EXPECT_EQ(TB.totalTicksLeft(), 1);
  EXPECT_EQ(TB.tick(), rogue::TimedBuff::State::Active);
  EXPECT_EQ(TB.totalTicksLeft(), 0);
  EXPECT_EQ(TB.tick(), rogue::TimedBuff::State::Expired);
  EXPECT_EQ(TB.totalTicksLeft(), 0);

  TB.TicksLeft = 0;
  TB.TickPeriod = 2;
  TB.TickPeriodsLeft = 1;
  EXPECT_EQ(TB.totalTicksLeft(), 2);
  EXPECT_EQ(TB.tick(), rogue::TimedBuff::State::Active);
  EXPECT_EQ(TB.totalTicksLeft(), 1);
  EXPECT_EQ(TB.tick(), rogue::TimedBuff::State::Waiting);
  EXPECT_EQ(TB.totalTicksLeft(), 0);
  EXPECT_EQ(TB.tick(), rogue::TimedBuff::State::Expired);
  EXPECT_EQ(TB.totalTicksLeft(), 0);

  TB.TicksLeft = 0;
  TB.TickPeriod = 3;
  TB.TickPeriodsLeft = 3;
  EXPECT_EQ(TB.totalTicksLeft(), 9);
  EXPECT_EQ(TB.tick(), rogue::TimedBuff::State::Active);
  EXPECT_EQ(TB.totalTicksLeft(), 8);
  EXPECT_EQ(TB.tick(), rogue::TimedBuff::State::Waiting);
  EXPECT_EQ(TB.totalTicksLeft(), 7);
  EXPECT_EQ(TB.tick(), rogue::TimedBuff::State::Waiting);
  EXPECT_EQ(TB.totalTicksLeft(), 6);
  EXPECT_EQ(TB.tick(), rogue::TimedBuff::State::Active);
  EXPECT_EQ(TB.totalTicksLeft(), 5);
  EXPECT_EQ(TB.tick(), rogue::TimedBuff::State::Waiting);
  EXPECT_EQ(TB.totalTicksLeft(), 4);
  EXPECT_EQ(TB.tick(), rogue::TimedBuff::State::Waiting);
  EXPECT_EQ(TB.totalTicksLeft(), 3);
  EXPECT_EQ(TB.tick(), rogue::TimedBuff::State::Active);
  EXPECT_EQ(TB.totalTicksLeft(), 2);
  EXPECT_EQ(TB.tick(), rogue::TimedBuff::State::Waiting);
  EXPECT_EQ(TB.totalTicksLeft(), 1);
  EXPECT_EQ(TB.tick(), rogue::TimedBuff::State::Waiting);
  EXPECT_EQ(TB.totalTicksLeft(), 0);
  EXPECT_EQ(TB.tick(), rogue::TimedBuff::State::Expired);
  EXPECT_EQ(TB.totalTicksLeft(), 0);
}

struct TestDiminishingReturnsValueGenBuff
    : public rogue::DiminishingReturnsValueGenBuff {

  TestDiminishingReturnsValueGenBuff()
      : rogue::DiminishingReturnsValueGenBuff() {
    Coeff = 20.0f;
  }

  std::string getApplyDesc() const override {
    return "Apply: " + getParamApplyDesc("Inc. by ", "<;>", "P");
  }

  std::string getDescription() const {
    return "Description: " + getParamDescription("Inc. by ", "<;>", "P",
                                                 rogue::markup::Tag::Heal);
  }
};

TEST(BuffsTest, DiminishingReturnsValueGenBuffText) {
  TestDiminishingReturnsValueGenBuff TB;
  TB.init(0.5, 10.0, 2);

  EXPECT_EQ(TB.getApplyDesc(), "Apply: Inc. by 0.5 P<;>");
  EXPECT_EQ(TB.getDescription(),
            "Description: Inc. by {heal}0.5 P{/} every 2 ticks, for 10 ticks "
            "(2.5P)<;>");
  TB.init(0.2, 4.0, 2);
}

TEST(BuffsTest, DiminishingReturnsValueGenBuffInit) {
  TestDiminishingReturnsValueGenBuff TB;
  TB.init(0.5, 10.0, 2);
  EXPECT_EQ(TB.TickPeriod, 2);
  EXPECT_EQ(TB.TicksLeft, 0);
  EXPECT_EQ(TB.TickAmount, 0.5);
  EXPECT_EQ(TB.TickPeriodsLeft, 5);
  EXPECT_EQ(TB.RealDuration, 10.0);
  TB.init(0.2, 4.0, 2);
  EXPECT_EQ(TB.TickPeriod, 2);
  EXPECT_EQ(TB.TicksLeft, 0);
  EXPECT_EQ(TB.TickAmount, 0.2);
  EXPECT_EQ(TB.TickPeriodsLeft, 2);
  EXPECT_EQ(TB.RealDuration, 4.0);
}

TEST(BuffsTest, DiminishingReturnsValueGenBuffTick) {
  TestDiminishingReturnsValueGenBuff TB;
  TB.init(0.5, 4.0, 2);
  EXPECT_EQ(TB.tick(), rogue::TimedBuff::State::Active);
  EXPECT_EQ(TB.TickPeriod, 2);
  EXPECT_EQ(TB.TicksLeft, 1);
  EXPECT_EQ(TB.TickAmount, 0.5);
  EXPECT_EQ(TB.TickPeriodsLeft, 1);
  EXPECT_EQ(TB.RealDuration, 3.0);
  EXPECT_EQ(TB.totalTicksLeft(), 3);
  EXPECT_EQ(TB.tick(), rogue::TimedBuff::State::Waiting);
  EXPECT_EQ(TB.TickPeriod, 2);
  EXPECT_EQ(TB.TicksLeft, 0);
  EXPECT_EQ(TB.TickAmount, 0.5);
  EXPECT_EQ(TB.TickPeriodsLeft, 1);
  EXPECT_EQ(TB.RealDuration, 2.0);
  EXPECT_EQ(TB.totalTicksLeft(), 2);
  EXPECT_EQ(TB.tick(), rogue::TimedBuff::State::Active);
  EXPECT_EQ(TB.TickPeriod, 2);
  EXPECT_EQ(TB.TicksLeft, 1);
  EXPECT_EQ(TB.TickAmount, 0.5);
  EXPECT_EQ(TB.TickPeriodsLeft, 0);
  EXPECT_EQ(TB.RealDuration, 1.0);
  EXPECT_EQ(TB.totalTicksLeft(), 1);
  EXPECT_EQ(TB.tick(), rogue::TimedBuff::State::Waiting);
  EXPECT_EQ(TB.TickPeriod, 2);
  EXPECT_EQ(TB.TicksLeft, 0);
  EXPECT_EQ(TB.TickAmount, 0.5);
  EXPECT_EQ(TB.TickPeriodsLeft, 0);
  EXPECT_EQ(TB.RealDuration, 0.0);
  EXPECT_EQ(TB.totalTicksLeft(), 0);
  EXPECT_EQ(TB.tick(), rogue::TimedBuff::State::Expired);
  EXPECT_EQ(TB.TickPeriod, 2);
  EXPECT_EQ(TB.TicksLeft, 0);
  EXPECT_EQ(TB.TickAmount, 0.5);
  EXPECT_EQ(TB.TickPeriodsLeft, 0);
  EXPECT_EQ(TB.RealDuration, 0.0);
  EXPECT_EQ(TB.totalTicksLeft(), 0);
  EXPECT_EQ(TB.tick(), rogue::TimedBuff::State::Expired);
}

TEST(BuffsTest, DiminishingReturnsValueGenBuffAdd) {
  TestDiminishingReturnsValueGenBuff A, B;
  A.init(0.5, 4.0, 2);
  B.init(0.5, 4.0, 2);
  A.add(B);
  EXPECT_EQ(A.TickPeriod, 2);
  EXPECT_EQ(A.TicksLeft, 0);
  EXPECT_NEAR(A.TickAmount, 0.523, 0.001);
  EXPECT_EQ(A.TickPeriodsLeft, 2);
  EXPECT_NEAR(A.RealDuration, 4.190, 0.001);
  EXPECT_EQ(A.totalTicksLeft(), 4);

  A.init(0.1, 4.0, 2);
  B.init(0.5, 4.0, 2);
  A.add(B);
  EXPECT_EQ(A.TickPeriod, 2);
  EXPECT_EQ(A.TicksLeft, 0);
  EXPECT_NEAR(A.TickAmount, 0.504, 0.001);
  EXPECT_EQ(A.TickPeriodsLeft, 2);
  EXPECT_NEAR(A.RealDuration, 4.190, 0.001);
  EXPECT_EQ(A.totalTicksLeft(), 4);

  A.init(0.5, 4.0, 2);
  B.init(0.1, 8.0, 2);
  A.add(B);
  EXPECT_EQ(A.TickPeriod, 2);
  EXPECT_EQ(A.TicksLeft, 0);
  EXPECT_NEAR(A.TickAmount, 0.504, 0.001);
  EXPECT_EQ(A.TickPeriodsLeft, 4);
  EXPECT_NEAR(A.RealDuration, 8.166, 0.001);
  EXPECT_EQ(A.totalTicksLeft(), 8);

  A.init(0.1, 8.0, 2);
  B.init(0.5, 4.0, 2);
  A.add(B);
  EXPECT_EQ(A.TickPeriod, 2);
  EXPECT_EQ(A.TicksLeft, 0);
  EXPECT_NEAR(A.TickAmount, 0.504, 0.001);
  EXPECT_EQ(A.TickPeriodsLeft, 4);
  EXPECT_NEAR(A.RealDuration, 8.181, 0.001);
  EXPECT_EQ(A.totalTicksLeft(), 8);
}

TEST(BuffsTest, StatsBuffCompTagsEachStatThatIsNotZero) {
  rogue::StatsBuffComp A;
  EXPECT_EQ(A.getName(), "Stats buff");
  EXPECT_EQ(A.getDescription(), "Nothing");
  A.Bonus.Str = 2;
  EXPECT_EQ(A.getDescription(), "{stats}Str: 2{/}");
  A.Bonus = {/*Int=*/1, /*Str=*/2, /*Dex=*/3, /*Vit=*/-1};
  EXPECT_EQ(A.getDescription(), "{stats}Int: 1{/}, {stats}Str: 2{/}, "
                                "{stats}Dex: 3{/}, {stats}Vit: -1{/}");
}

TEST(BuffsTest, StatsTimedBuffCompAddsTheDuration) {
  rogue::StatsTimedBuffComp A;
  A.Bonus.Dex = 4;
  A.TicksLeft = 20;
  EXPECT_EQ(A.getDescription(), "{stats}Dex: 4{/} for 20 ticks");
}

TEST(BuffsTest, StatsBuffPerHitCompTagsTheStatsPerStackAndInTotal) {
  rogue::StatsBuffPerHitComp A;
  A.SBC.Bonus.Str = 1;
  A.TickPeriod = 5;
  A.MaxStacks = 3;
  EXPECT_EQ(A.getDescription(),
            "Upon hit: {stats}Str: 1{/} for 5 ticks,  max stacks 3");

  // Two hits stack the bonus twice
  A.Stacks = 2;
  A.TicksLeft = 4;
  EXPECT_EQ(A.getDescription(),
            "Upon hit: {stats}Str: 1{/} for 5 ticks,  max stacks 3 (2);\n"
            "    ({stats}Str: 2{/}) 4 ticks left");
}

TEST(BuffsTest, ArmorBuffCompText) {
  rogue::ArmorBuffComp A;
  A.PhysArmor = 5;
  A.MagicArmor = 10;
  EXPECT_EQ(A.getName(), "Armor Buff");
  EXPECT_EQ(A.getDescription(),
            "{defense}5 Armor{/}, {defense}10 Magic Armor{/}");
  A.PhysArmor = 5;
  A.MagicArmor = 0;
  EXPECT_EQ(A.getDescription(), "{defense}5 Armor{/}");
  A.PhysArmor = 0;
  A.MagicArmor = 5;
  EXPECT_EQ(A.getDescription(), "{defense}5 Magic Armor{/}");
  A.PhysArmor = 0;
  A.MagicArmor = 0;
  EXPECT_EQ(A.getDescription(), "Nothing");
}

TEST(BuffsTest, ArmorBuffCompAddRemove) {
  // Test that both physical armor and magic armor can be added by adding the
  // armor values and increasing the source count, removing reduces the armor
  // and the source count as well.
  //
  // Check that removing a buff with a source count of 0 causes an exception.
  rogue::ArmorBuffComp A, B;
  ASSERT_EQ(A.SourceCount, 1);

  A.PhysArmor = 5;
  A.MagicArmor = 10;
  B.PhysArmor = 3;
  B.MagicArmor = 7;

  A.add(B);
  EXPECT_EQ(A.PhysArmor, 8);
  EXPECT_EQ(A.MagicArmor, 17);
  EXPECT_EQ(A.SourceCount, 2);
  EXPECT_EQ(B.PhysArmor, 3);
  EXPECT_EQ(B.MagicArmor, 7);

  EXPECT_FALSE(A.remove(B));
  EXPECT_EQ(A.PhysArmor, 5);
  EXPECT_EQ(A.MagicArmor, 10);
  EXPECT_EQ(A.SourceCount, 1);
  EXPECT_EQ(B.PhysArmor, 3);
  EXPECT_EQ(B.MagicArmor, 7);

  EXPECT_TRUE(A.remove(A));
  EXPECT_EQ(A.PhysArmor, 0);
  EXPECT_EQ(A.MagicArmor, 0);
  EXPECT_EQ(A.SourceCount, 0);

  // Remove with source count 0 has no effect
  B.SourceCount = 0;
  EXPECT_TRUE(A.remove(B));
  EXPECT_EQ(A.PhysArmor, 0);
  EXPECT_EQ(A.MagicArmor, 0);
  EXPECT_EQ(A.SourceCount, 0);
  B.SourceCount = 1;

  EXPECT_THROW(A.remove(B), std::runtime_error);
}

TEST(BuffsTest, BlockBuffCompText) {
  rogue::BlockBuffComp A;
  A.BlockChance = 5.f;
  EXPECT_EQ(A.getName(), "Chance to block");
  EXPECT_EQ(A.getDescription(), "Chance to block {defense}5%{/}");
}

TEST(BuffsTest, BlockBuffCompEffectiveChanceDoublesAgainstBlindedAttackers) {
  struct Case {
    rogue::StatValue BlockChance;
    bool AttackerBlinded;
    rogue::StatValue Expected;
  };
  const Case Cases[] = {
      {5, false, 5},   {5, true, 10},   {0, true, 0},
      {50, true, 100}, {60, true, 100}, {120, false, 100},
  };
  for (const auto &C : Cases) {
    rogue::BlockBuffComp BC;
    BC.BlockChance = C.BlockChance;
    EXPECT_EQ(BC.getEffectiveBlockChance(C.AttackerBlinded), C.Expected)
        << "BlockChance " << C.BlockChance << ", attacker blinded "
        << C.AttackerBlinded;
  }
}

TEST(BuffsTest, BlockBuffCompAddRemove) {
  // Test that block chance can be added by adding the block chance values and
  // increasing the source count, removing reduces the block chance and the
  // source count as well.
  //
  // Check that removing a buff with a source count of 0 causes an exception.

  rogue::BlockBuffComp A, B;

  A.BlockChance = 5.f;
  B.BlockChance = 3.f;

  A.add(B);
  EXPECT_EQ(A.BlockChance, 8.f);
  EXPECT_EQ(A.SourceCount, 2);
  EXPECT_EQ(B.BlockChance, 3.f);

  EXPECT_FALSE(A.remove(B));
  EXPECT_EQ(A.BlockChance, 5.f);
  EXPECT_EQ(A.SourceCount, 1);
  EXPECT_EQ(B.BlockChance, 3.f);

  EXPECT_TRUE(A.remove(A));
  EXPECT_EQ(A.BlockChance, 0.f);
  EXPECT_EQ(A.SourceCount, 0);

  // Remove with source count 0 has no effect
  B.SourceCount = 0;
  EXPECT_TRUE(A.remove(B));
  EXPECT_EQ(A.BlockChance, 0.f);
  EXPECT_EQ(A.SourceCount, 0);
  B.SourceCount = 1;

  EXPECT_THROW(A.remove(B), std::runtime_error);
}

TEST(BuffsTest, BlindedDebuffCompText) {
  rogue::BlindedDebuffComp A;
  A.TicksLeft = 100;
  EXPECT_EQ(A.getName(), "Blinded");
  EXPECT_EQ(A.getDescription(), "Blinded for 100 ticks");
}

TEST(BuffsTest, BlindedDebuffCompAddRemove) {
  rogue::BlindedDebuffComp A, B;

  A.TicksLeft = 3;
  B.TicksLeft = 5;

  A.add(B);
  EXPECT_EQ(A.TicksLeft, 5);
  EXPECT_EQ(B.TicksLeft, 5);

  EXPECT_FALSE(A.remove(B));
  EXPECT_EQ(A.TicksLeft, 5);
  EXPECT_EQ(B.TicksLeft, 5);
}

TEST(BuffsTest, MindVisionBuffCompText) {
  rogue::MindVisionBuffComp A;
  A.Range = 100;
  A.TicksLeft = 10;
  EXPECT_EQ(A.getName(), "Mind Vision");
  EXPECT_EQ(A.getDescription(),
            "Can see minds of entities in a 100 tile radius for 10 ticks");
}

TEST(BuffsTest, MindVisionBuffCompAddRemove) {
  rogue::MindVisionBuffComp A, B;

  A.TicksLeft = 1;
  A.Range = 2;
  B.TicksLeft = 3;
  B.Range = 4;

  // Adding causes replacement of current buff
  A.add(B);
  EXPECT_EQ(A.TicksLeft, 3);
  EXPECT_EQ(A.Range, 4);
  EXPECT_EQ(B.TicksLeft, 3);
  EXPECT_EQ(B.Range, 4);

  EXPECT_FALSE(A.remove(B));
}

TEST(BuffsTest, InvisibilityBuffCompText) {
  rogue::InvisibilityBuffComp A;
  A.TicksLeft = 100;
  EXPECT_EQ(A.getName(), "Invisibility");
  EXPECT_EQ(A.getDescription(), "Invisible for 100 ticks");
}

TEST(BuffsTest, InvisibilityBuffCompAddRemove) {
  rogue::InvisibilityBuffComp A, B;

  A.TicksLeft = 3;
  B.TicksLeft = 5;

  A.add(B);
  EXPECT_EQ(A.TicksLeft, 5);
  EXPECT_EQ(B.TicksLeft, 5);

  EXPECT_FALSE(A.remove(B));
  EXPECT_EQ(A.TicksLeft, 5);
  EXPECT_EQ(B.TicksLeft, 5);
}

TEST(BuffsTest, ValueGenBuffsTagTheAmountByMeaning) {
  rogue::PoisonDebuffComp Poison;
  Poison.init(0.5, 10.0, 2);
  EXPECT_EQ(Poison.getDescription(),
            "Poison reduces health by {damage}0.5 "
            "HP{/} every 2 ticks, for 10 ticks (2.5HP)");
  rogue::BleedingDebuffComp Bleeding;
  Bleeding.init(0.5, 10.0, 2);
  EXPECT_EQ(Bleeding.getDescription(),
            "Bleeding reduces health by {damage}0.5 HP{/} every 2 ticks, for "
            "10 ticks (2.5HP)");
  rogue::HealthRegenBuffComp Health;
  Health.init(0.5, 10.0, 2);
  EXPECT_EQ(Health.getDescription(), "Health increased by {heal}0.5 HP{/} "
                                     "every 2 ticks, for 10 ticks (2.5HP)");
  rogue::ManaRegenBuffComp Mana;
  Mana.init(0.5, 10.0, 2);
  EXPECT_EQ(Mana.getDescription(), "Mana increased by {mana}0.5 MP{/} every 2 "
                                   "ticks, for 10 ticks (2.5MP)");
}

TEST(BuffsTest, ApplyTextsStayPlainForTheHistory) {
  rogue::PoisonDebuffComp Poison;
  Poison.init(0.5, 10.0, 2);
  EXPECT_EQ(Poison.getApplyDesc(), "Poison damage taken 0.5 HP");
}

TEST(BuffsTest, LifeStealTagsWhatItHeals) {
  rogue::LifeStealBuffComp A;
  A.Percent = 10;
  A.BonusHP = 5;
  EXPECT_EQ(A.getDescription(),
            "Life steal {heal}10%{/} of damage {heal}+5 HP{/}");
  A.BonusHP = 0;
  EXPECT_EQ(A.getDescription(), "Life steal {heal}10%{/} of damage");
}

} // namespace
