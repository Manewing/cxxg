#include "DataDir.h"
#include <gtest/gtest.h>
#include <rogue/Components/AI.h>
#include <rogue/Components/Buffs.h>
#include <rogue/Components/Items.h>
#include <rogue/Components/RaceFaction.h>
#include <rogue/EntityDatabase.h>
#include <rogue/Equipment.h>
#include <rogue/Inventory.h>
#include <rogue/ItemDatabase.h>
#include <rogue/Random.h>

#include <map>
#include <set>
#include <string>

namespace {

const std::filesystem::path DataDir = rogue::test::getDataDir();

/// The constructs of the Rune Forge, created from the game's own data
class ForgeEntitiesTest : public ::testing::Test {
public:
  void SetUp() override {
    rogue::random::seed(42);
    ItemDb = rogue::ItemDatabase::load(DataDir / "item_db.json");
    EntityDb = rogue::EntityDatabase::load(ItemDb, DataDir / "entity_db.json");
  }

  entt::entity create(const std::string &Name) {
    rogue::EntityFactory Factory(Reg, EntityDb);
    return Factory.createEntity(EntityDb.getEntityTemplateId(Name));
  }

  /// Names of the equipped items
  std::set<std::string> getEquipped(entt::entity Entity) {
    std::set<std::string> Names;
    for (const auto *Slot : Reg.get<rogue::EquipmentComp>(Entity).Equip.all()) {
      if (Slot->It) {
        Names.insert(Slot->It->getName());
      }
    }
    return Names;
  }

  /// Item counts in the inventory, by name
  std::map<std::string, unsigned> getInventory(entt::entity Entity) {
    std::map<std::string, unsigned> Counts;
    for (const auto &It :
         Reg.get<rogue::InventoryComp>(Entity).Inv.getItems()) {
      Counts[It.getName()] += It.StackSize;
    }
    return Counts;
  }

  rogue::ItemDatabase ItemDb;
  rogue::EntityDatabase EntityDb;
  entt::registry Reg;
};

const char *const Constructs[] = {"spark_wisp", "sentry_turret",
                                  "dormant_sentinel", "repair_drone",
                                  "forge_golem"};

TEST(RaceTest, ConstructIsARaceOfItsOwn) {
  EXPECT_EQ(rogue::getRace("construct"), rogue::RaceKind::Construct);
}

TEST_F(ForgeEntitiesTest, ConstructsAreEnemiesOfTheConstructRace) {
  for (const auto *Name : Constructs) {
    const auto Entity = create(Name);
    EXPECT_EQ(Reg.get<rogue::RaceComp>(Entity).Kind, rogue::RaceKind::Construct)
        << Name;
    EXPECT_EQ(Reg.get<rogue::FactionComp>(Entity).Faction,
              rogue::FactionKind::Enemy)
        << Name;
    EXPECT_FALSE(Reg.all_of<rogue::DropEquipmentComp>(Entity)) << Name;
  }
}

TEST_F(ForgeEntitiesTest, ConstructsEquipTheirBuiltInItems) {
  const std::map<std::string, std::set<std::string>> Expected = {
      {"spark_wisp", {"Wisp Spark"}},
      {"sentry_turret", {"Turret Bolter", "Construct Plating"}},
      {"dormant_sentinel", {"Sentinel Fists", "Construct Plating"}},
      {"repair_drone", {"Construct Plating"}},
      {"forge_golem", {"Golem Fists", "Construct Plating"}},
  };
  for (const auto &[Name, Items] : Expected) {
    EXPECT_EQ(getEquipped(create(Name)), Items) << Name;
  }
}

TEST_F(ForgeEntitiesTest, PlatingArmorsAgainstPhysicalDamageOnly) {
  const auto &Sentinel =
      Reg.get<rogue::ArmorBuffComp>(create("dormant_sentinel"));
  EXPECT_EQ(Sentinel.PhysArmor, 50);
  EXPECT_EQ(Sentinel.MagicArmor, 0);
  const auto &Golem = Reg.get<rogue::ArmorBuffComp>(create("forge_golem"));
  EXPECT_EQ(Golem.PhysArmor, 50);
  EXPECT_EQ(Golem.MagicArmor, 0);
}

TEST_F(ForgeEntitiesTest, TurretNeitherWandersNorSearches) {
  const auto Turret = create("sentry_turret");
  EXPECT_FALSE(Reg.all_of<rogue::WanderAIComp>(Turret));
  EXPECT_FALSE(Reg.all_of<rogue::SearchAIComp>(Turret));
  EXPECT_TRUE(Reg.all_of<rogue::AttackAIComp>(Turret));
}

TEST_F(ForgeEntitiesTest, SentinelWaitsUntilItSeesTheIntruder) {
  const auto Sentinel = create("dormant_sentinel");
  EXPECT_FALSE(Reg.all_of<rogue::WanderAIComp>(Sentinel));
  EXPECT_TRUE(Reg.all_of<rogue::SearchAIComp>(Sentinel));
  EXPECT_TRUE(Reg.all_of<rogue::AttackAIComp>(Sentinel));
}

TEST_F(ForgeEntitiesTest, DroneAndGolemActOnTheirOwn) {
  EXPECT_EQ(
      Reg.get<rogue::EffectExecutorComp>(create("repair_drone")).Effects.size(),
      1);
  // Slam, slam, call a wisp
  EXPECT_EQ(
      Reg.get<rogue::EffectExecutorComp>(create("forge_golem")).Effects.size(),
      3);
}

TEST_F(ForgeEntitiesTest, GolemAlwaysCarriesOneRuneAStoneAndIngots) {
  const std::set<std::string> Runes = {"Striking I", "Restoration I",
                                       "Spikes I", "Shield Flare I"};
  for (int Idx = 0; Idx < 20; ++Idx) {
    auto Inv = getInventory(create("forge_golem"));
    unsigned RuneCount = 0;
    for (const auto &Rune : Runes) {
      RuneCount += Inv[Rune];
      Inv.erase(Rune);
    }
    EXPECT_EQ(RuneCount, 1u);
    EXPECT_EQ(Inv["Rune Stone"], 1u);
    EXPECT_GE(Inv["Iron Ingot"], 2u);
    EXPECT_LE(Inv["Iron Ingot"], 3u);
    // Nothing else, the fists and plating are equipped
    EXPECT_EQ(Inv.size(), 2u);
  }
}

TEST_F(ForgeEntitiesTest, SparkWispsCarryNothingToLoot) {
  // The golem calls new wisps, they must not be a source of loot
  for (int Idx = 0; Idx < 20; ++Idx) {
    EXPECT_TRUE(getInventory(create("spark_wisp")).empty());
  }
}

} // namespace
