#include <gtest/gtest.h>
#include <rogue/Components/Buffs.h>
#include <rogue/Components/Combat.h>
#include <rogue/Components/Stats.h>
#include <rogue/EventHub.h>
#include <rogue/Random.h>
#include <rogue/Systems/CombatSystem.h>

namespace {

constexpr rogue::StatValue TargetHealth = 1000000;

class CombatSystemTest : public ::testing::Test {
public:
  void SetUp() override {
    rogue::random::seed(42);
    Attacker = Reg.create();
    Reg.emplace<rogue::MeleeAttackComp>(
        Attacker, rogue::MeleeAttackComp{/*PhysDamage=*/1,
                                         /*MagicDamage=*/0,
                                         /*APCost=*/10,
                                         /*ManaCost=*/0});
    Target = Reg.create();
    auto &HC = Reg.emplace<rogue::HealthComp>(Target);
    HC.Value = TargetHealth;
    HC.MaxValue = TargetHealth;
  }

  void setBlockChance(rogue::StatValue BlockChance) {
    rogue::BlockBuffComp BC;
    BC.BlockChance = BlockChance;
    Reg.emplace<rogue::BlockBuffComp>(Target, BC);
  }

  /// Attacks the target the given number of times, returns how many attacks
  /// were blocked. Each attack that is not blocked deals 1 damage.
  int countBlockedAttacks(int Attacks) {
    for (int Idx = 0; Idx < Attacks; ++Idx) {
      rogue::CombatSystem::handleMeleeAttack(Reg, Attacker, Target, EHC);
    }
    const auto Hits = TargetHealth - Reg.get<rogue::HealthComp>(Target).Value;
    return Attacks - static_cast<int>(Hits);
  }

protected:
  entt::registry Reg;
  rogue::EventHubConnector EHC;
  entt::entity Attacker = entt::null;
  entt::entity Target = entt::null;
};

TEST_F(CombatSystemTest, WithoutBlockEveryAttackHits) {
  EXPECT_EQ(countBlockedAttacks(100), 0);
}

TEST_F(CombatSystemTest, ZeroBlockChanceNeverBlocksEvenBlindedAttackers) {
  setBlockChance(0);
  Reg.emplace<rogue::BlindedDebuffComp>(Attacker);
  EXPECT_EQ(countBlockedAttacks(100), 0);
}

TEST_F(CombatSystemTest, BlindedAttackerIsBlockedTwiceAsOften) {
  // 50% doubled is 100%, so every attack of a blinded attacker is blocked
  setBlockChance(50);
  Reg.emplace<rogue::BlindedDebuffComp>(Attacker);
  EXPECT_EQ(countBlockedAttacks(100), 100);
}

TEST_F(CombatSystemTest, BlockChanceIsThePercentShownToThePlayer) {
  // 25% of 2000 attacks are 500 blocks on average, the bounds are more than
  // five standard deviations (19.4) away
  setBlockChance(25);
  const int Blocked = countBlockedAttacks(2000);
  EXPECT_GE(Blocked, 400);
  EXPECT_LE(Blocked, 600);
}

} // namespace
