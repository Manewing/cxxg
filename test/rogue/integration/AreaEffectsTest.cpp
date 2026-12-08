#include "DataDir.h"
#include <fstream>
#include <gtest/gtest.h>
#include <rogue/Components/RaceFaction.h>
#include <rogue/Components/Stats.h>
#include <rogue/Components/Transform.h>
#include <rogue/Context.h>
#include <rogue/EventHub.h>
#include <rogue/ItemDatabase.h>
#include <rogue/ItemEffect.h>
#include <rogue/Level.h>
#include <rogue/Systems/CombatSystem.h>

namespace {

const std::filesystem::path DataDir = rogue::test::getDataDir();

/// Uses the area effects of the game's data on an empty level
class AreaEffectsTest : public ::testing::Test {
public:
  void SetUp() override {
    Lvl.Reg.ctx().emplace<rogue::Level *>(&Lvl);
    rogue::setService(Lvl.Reg, Hub);
  }

  entt::entity create(ymir::Point2d<int> Pos, rogue::FactionKind Faction,
                      rogue::StatValue Health) {
    const auto Et = Lvl.Reg.create();
    Lvl.Reg.emplace<rogue::PositionComp>(Et, Pos);
    Lvl.Reg.emplace<rogue::FactionComp>(Et, rogue::FactionComp{Faction});
    auto &HC = Lvl.Reg.emplace<rogue::HealthComp>(Et);
    HC.MaxValue = 100;
    HC.Value = Health;
    return Et;
  }

  /// Uses the effect as a skill uses it: from the user onto the user
  void use(const std::string &Effect, entt::entity User) {
    ItemDb.getItemEffect(Effect)->applyTo(User, User, Lvl.Reg);
    rogue::CombatSystem(Lvl.Reg).update(rogue::System::UpdateType::Tick);
  }

  rogue::StatValue health(entt::entity Et) const {
    return Lvl.Reg.get<rogue::HealthComp>(Et).Value;
  }

  rogue::EventHub Hub;
  rogue::ItemDatabase ItemDb =
      rogue::ItemDatabase::load(DataDir / "item_db.json");
  rogue::Level Lvl{0, {7, 7}};
};

TEST_F(AreaEffectsTest, StompHitsTheEnemiesButNotItsUser) {
  const auto User = create({3, 3}, rogue::FactionKind::Player, 100);
  const auto Enemy = create({3, 4}, rogue::FactionKind::Enemy, 100);
  use("stomp_i", User);
  EXPECT_EQ(health(User), 100);
  EXPECT_LT(health(Enemy), 100);
}

TEST_F(AreaEffectsTest, AreaHealHealsTheCasterAndItsAlliesOnly) {
  // As the Repair Drone uses its heal on the constructs around it
  const auto Caster = create({3, 3}, rogue::FactionKind::Enemy, 50);
  const auto Ally = create({3, 4}, rogue::FactionKind::Enemy, 50);
  const auto Foe = create({4, 3}, rogue::FactionKind::Player, 50);
  use("construct_repair_i", Caster);
  EXPECT_GT(health(Caster), 50);
  EXPECT_GT(health(Ally), 50);
  EXPECT_EQ(health(Foe), 50);
}

/// Writes an item database with an area heal, with or without its targets,
/// and loads it with the game's schema
rogue::ItemDatabase loadAreaHeal(const std::string &Targets) {
  const auto Dir =
      std::filesystem::path(::testing::TempDir()) / "rogue_area_effects";
  std::filesystem::create_directories(Dir);
  const auto File = Dir / "item_db.json";
  std::ofstream(File) << R"({
    "item_effects": {
      "heal_10": {"type": "health_item_effect", "health_value": 10},
      "nova": {
        "type": "disc_area_hit_effect", "name": "Nova", "radius": 2,
        "phys_damage": 0, "magic_damage": 0, "decrease_percent": 0,
        "effect_tile": {"char": "+", "color": "#ffffff"},
        "effect_name": "heal_10")"
                      << Targets << R"(
      }
    },
    "item_prototypes": [],
    "item_specializations": {}
  })";
  const auto Schema = DataDir / "schemas" / "item_db_schema.json";
  return rogue::ItemDatabase::load(File, &Schema);
}

TEST(AreaEffectsDataTest, AttachedEffectNeedsItsTargets) {
  // A heal and a curse need opposite targets, so there is no default
  EXPECT_THROW(loadAreaHeal(""), std::runtime_error);
  EXPECT_NO_THROW(loadAreaHeal(R"(, "effect_targets": ["self", "allies"])"));
}

} // namespace
