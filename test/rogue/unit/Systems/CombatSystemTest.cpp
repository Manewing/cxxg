#include <gtest/gtest.h>
#include <rogue/Components/Buffs.h>
#include <rogue/Components/Combat.h>
#include <rogue/Components/RaceFaction.h>
#include <rogue/Components/Stats.h>
#include <rogue/Components/Transform.h>
#include <rogue/EventHub.h>
#include <rogue/Random.h>
#include <rogue/Systems/CombatSystem.h>

#include <set>
#include <string>
#include <vector>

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

TEST_F(CombatSystemTest, DamageHitsOnlyItsTargetGroups) {
  using rogue::TargetGroup;
  struct Case {
    TargetGroup Targets;
    std::set<std::string> Hit;
  };
  const std::vector<Case> Cases = {
      {TargetGroup::Others, {"other", "without faction"}},
      {TargetGroup::Self, {"self"}},
      {TargetGroup::Allies, {"ally"}},
      {TargetGroup::Self | TargetGroup::Allies, {"self", "ally"}},
      {TargetGroup::All, {"self", "ally", "other", "without faction"}},
      {TargetGroup::None, {}},
  };
  for (const auto &C : Cases) {
    // All stand on the tile the damage is on
    entt::registry Reg;
    std::vector<std::pair<std::string, entt::entity>> Entities;
    auto Create = [&Reg, &Entities](const std::string &Name,
                                    std::optional<rogue::FactionKind> Fac) {
      const auto Et = Reg.create();
      Reg.emplace<rogue::PositionComp>(Et, ymir::Point2d<int>{1, 1});
      auto &HC = Reg.emplace<rogue::HealthComp>(Et);
      HC.Value = HC.MaxValue = 100;
      if (Fac) {
        Reg.emplace<rogue::FactionComp>(Et, rogue::FactionComp{*Fac});
      }
      Entities.emplace_back(Name, Et);
      return Et;
    };
    const auto Self = Create("self", rogue::FactionKind::Enemy);
    Create("ally", rogue::FactionKind::Enemy);
    Create("other", rogue::FactionKind::Player);
    Create("without faction", std::nullopt);

    rogue::DamageComp DC;
    DC.Source = Self;
    DC.SourceFaction = rogue::FactionKind::Enemy;
    DC.PhysDamage = 10;
    DC.Hits = 10;
    DC.Targets = C.Targets;
    const auto DcEt = Reg.create();
    Reg.emplace<rogue::DamageComp>(DcEt, DC);
    Reg.emplace<rogue::PositionComp>(DcEt, ymir::Point2d<int>{1, 1});

    rogue::CombatSystem(Reg).update(rogue::System::UpdateType::Tick);

    std::set<std::string> Hit;
    for (const auto &[Name, Et] : Entities) {
      if (Reg.get<rogue::HealthComp>(Et).Value < 100) {
        Hit.insert(Name);
      }
    }
    EXPECT_EQ(Hit, C.Hit) << "targets " << static_cast<unsigned>(C.Targets);
  }
}

} // namespace
