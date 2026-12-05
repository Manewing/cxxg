#include <gtest/gtest.h>
#include <rogue/Components/Buffs.h>
#include <rogue/Components/Stats.h>
#include <rogue/Systems/RegenSystem.h>

namespace {

using UpdateType = rogue::System::UpdateType;

/// Adds a regeneration component with the given value that regenerates
/// \p RegenAmount every \p TickPeriod ticks
template <typename RegenComp>
RegenComp &addRegenComp(entt::registry &Reg, entt::entity Entity,
                        rogue::StatValue Value, rogue::StatValue RegenAmount,
                        unsigned TickPeriod) {
  auto &Comp = Reg.emplace<RegenComp>(Entity);
  Comp.Value = Value;
  Comp.MaxValue = 100;
  Comp.RegenAmount = RegenAmount;
  Comp.TickPeriod = TickPeriod;
  Comp.TicksLeft = TickPeriod;
  return Comp;
}

TEST(RegenSystemTest, RegeneratesEveryTickPeriod) {
  entt::registry Reg;
  rogue::RegenSystem RegenSystem(Reg);
  auto Entity = Reg.create();

  auto &Health = addRegenComp<rogue::HealthComp>(Reg, Entity, /*Value=*/50,
                                                 /*RegenAmount=*/5,
                                                 /*TickPeriod=*/2);
  auto &Mana = addRegenComp<rogue::ManaComp>(Reg, Entity, /*Value=*/10,
                                             /*RegenAmount=*/3,
                                             /*TickPeriod=*/1);

  RegenSystem.update(UpdateType::Tick);
  EXPECT_DOUBLE_EQ(Health.Value, 50);
  EXPECT_DOUBLE_EQ(Mana.Value, 13);

  RegenSystem.update(UpdateType::Tick);
  EXPECT_DOUBLE_EQ(Health.Value, 55);
  EXPECT_DOUBLE_EQ(Mana.Value, 16);

  RegenSystem.update(UpdateType::Tick);
  EXPECT_DOUBLE_EQ(Health.Value, 55);
  EXPECT_DOUBLE_EQ(Mana.Value, 19);

  RegenSystem.update(UpdateType::Tick);
  EXPECT_DOUBLE_EQ(Health.Value, 60);
  EXPECT_DOUBLE_EQ(Mana.Value, 22);
}

TEST(RegenSystemTest, DoesNotRegenerateAboveMaxValue) {
  entt::registry Reg;
  rogue::RegenSystem RegenSystem(Reg);
  auto Entity = Reg.create();

  auto &Health = addRegenComp<rogue::HealthComp>(Reg, Entity, /*Value=*/98,
                                                 /*RegenAmount=*/5,
                                                 /*TickPeriod=*/1);

  RegenSystem.update(UpdateType::Tick);
  EXPECT_DOUBLE_EQ(Health.Value, 100);

  RegenSystem.update(UpdateType::Tick);
  EXPECT_DOUBLE_EQ(Health.Value, 100);
}

TEST(RegenSystemTest, UpdateWithoutTickDoesNothing) {
  entt::registry Reg;
  rogue::RegenSystem RegenSystem(Reg);
  auto Entity = Reg.create();

  auto &Health = addRegenComp<rogue::HealthComp>(Reg, Entity, /*Value=*/50,
                                                 /*RegenAmount=*/5,
                                                 /*TickPeriod=*/1);
  auto &Poison = Reg.emplace<rogue::PoisonDebuffComp>(Entity);
  Poison.init(/*TickAmount=*/4, /*Duration=*/2, /*TickPeriod=*/1);

  RegenSystem.update(UpdateType::NoTick);
  RegenSystem.update(UpdateType::NoTick);

  EXPECT_DOUBLE_EQ(Health.Value, 50);
  EXPECT_EQ(Health.TicksLeft, 1u);
  ASSERT_TRUE(Reg.any_of<rogue::PoisonDebuffComp>(Entity));
  EXPECT_EQ(Poison.TickPeriodsLeft, 2u);
}

TEST(RegenSystemTest, PoisonReducesHealthUntilItExpires) {
  entt::registry Reg;
  rogue::RegenSystem RegenSystem(Reg);
  auto Entity = Reg.create();

  auto &Health = addRegenComp<rogue::HealthComp>(Reg, Entity, /*Value=*/50,
                                                 /*RegenAmount=*/0,
                                                 /*TickPeriod=*/1);
  Reg.emplace<rogue::PoisonDebuffComp>(Entity).init(
      /*TickAmount=*/4, /*Duration=*/2, /*TickPeriod=*/1);

  RegenSystem.update(UpdateType::Tick);
  EXPECT_DOUBLE_EQ(Health.Value, 46);
  EXPECT_TRUE(Reg.any_of<rogue::PoisonDebuffComp>(Entity));

  RegenSystem.update(UpdateType::Tick);
  EXPECT_DOUBLE_EQ(Health.Value, 42);
  EXPECT_TRUE(Reg.any_of<rogue::PoisonDebuffComp>(Entity));

  // The debuff is removed in the first tick after its last period
  RegenSystem.update(UpdateType::Tick);
  EXPECT_DOUBLE_EQ(Health.Value, 42);
  EXPECT_FALSE(Reg.any_of<rogue::PoisonDebuffComp>(Entity));
}

TEST(RegenSystemTest, RegenBuffsRestoreUntilTheyExpire) {
  entt::registry Reg;
  rogue::RegenSystem RegenSystem(Reg);
  auto Entity = Reg.create();

  auto &Health = addRegenComp<rogue::HealthComp>(Reg, Entity, /*Value=*/50,
                                                 /*RegenAmount=*/0,
                                                 /*TickPeriod=*/1);
  auto &Mana = addRegenComp<rogue::ManaComp>(Reg, Entity, /*Value=*/50,
                                             /*RegenAmount=*/0,
                                             /*TickPeriod=*/1);
  Reg.emplace<rogue::HealthRegenBuffComp>(Entity).init(
      /*TickAmount=*/4, /*Duration=*/2, /*TickPeriod=*/1);
  Reg.emplace<rogue::ManaRegenBuffComp>(Entity).init(
      /*TickAmount=*/6, /*Duration=*/1, /*TickPeriod=*/1);

  RegenSystem.update(UpdateType::Tick);
  EXPECT_DOUBLE_EQ(Health.Value, 54);
  EXPECT_DOUBLE_EQ(Mana.Value, 56);

  RegenSystem.update(UpdateType::Tick);
  EXPECT_DOUBLE_EQ(Health.Value, 58);
  EXPECT_DOUBLE_EQ(Mana.Value, 56);
  EXPECT_FALSE(Reg.any_of<rogue::ManaRegenBuffComp>(Entity));

  RegenSystem.update(UpdateType::Tick);
  EXPECT_DOUBLE_EQ(Health.Value, 58);
  EXPECT_FALSE(Reg.any_of<rogue::HealthRegenBuffComp>(Entity));
}

} // namespace
