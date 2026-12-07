#include "DataDir.h"
#include <gtest/gtest.h>
#include <rogue/Components/Visual.h>
#include <rogue/Context.h>
#include <rogue/CraftingDatabase.h>
#include <rogue/CraftingHandler.h>
#include <rogue/EntityDatabase.h>
#include <rogue/EventHub.h>
#include <rogue/ItemDatabase.h>
#include <rogue/Level.h>
#include <rogue/LevelDatabase.h>
#include <rogue/LevelGenerator.h>
#include <rogue/Random.h>

#include <map>
#include <set>
#include <string>

namespace {

const std::filesystem::path DataDir = rogue::test::getDataDir();

/// The Old Sewers, the first dungeon: one easy floor without a boss
class OldSewersTest : public ::testing::Test {
public:
  void SetUp() override { rogue::random::seed(42); }

  /// Counts the entities of the dungeon's level by their name
  std::map<std::string, int> generate(unsigned Seed) {
    const auto Config =
        DataDir / LevelDb.getDungeon("old_sewers").Level.LevelConfig;
    auto Lvl = rogue::LevelGeneratorLoader(Ctx, DataDir)
                   .load(Seed, Config)
                   ->generateLevel(0);
    std::map<std::string, int> Counts;
    for (const auto &[Entity, NC] : Lvl->Reg.view<rogue::NameComp>().each()) {
      Counts[NC.Name]++;
    }
    return Counts;
  }

  rogue::EventHub Hub;
  rogue::ItemDatabase ItemDb =
      rogue::ItemDatabase::load(DataDir / "item_db.json");
  rogue::EntityDatabase EntityDb =
      rogue::EntityDatabase::load(ItemDb, DataDir / "entity_db.json");
  rogue::LevelDatabase LevelDb =
      rogue::LevelDatabase::load(DataDir / "level_db.json");
  rogue::CraftingDatabase CraftingDb;
  rogue::CraftingHandler Crafter{ItemDb};
  rogue::GameContext Ctx{Hub, ItemDb, EntityDb, LevelDb, CraftingDb, Crafter};
};

/// The name an entity of the template is shown with
std::string getName(const rogue::EntityDatabase &EntityDb,
                    const std::string &Template) {
  entt::registry Reg;
  rogue::EntityFactory Factory(Reg, EntityDb);
  const auto Entity =
      Factory.createEntity(EntityDb.getEntityTemplateId(Template));
  return Reg.get<rogue::NameComp>(Entity).Name;
}

TEST_F(OldSewersTest, IsOpenFromTheStartAndOpensTheArachnothNest) {
  const auto &Dungeon = LevelDb.getDungeon("old_sewers");
  EXPECT_EQ(Dungeon.DisplayName, "Old Sewers");
  EXPECT_FALSE(Dungeon.HasBoss);
  EXPECT_TRUE(Dungeon.StartUnlocked);
  EXPECT_EQ(Dungeon.Unlocks,
            (rogue::UnlockMap{{"entrance", {"arachnoth_nest"}}}));
}

TEST_F(OldSewersTest, IsOneFloorWithAWayInAndAWayOut) {
  for (unsigned Seed = 0; Seed < 20; ++Seed) {
    auto Counts = generate(Seed);
    // One floor: the level entry, the way down, leads out of the dungeon
    EXPECT_EQ(Counts["Level Entry"], 1) << "seed " << Seed;
    EXPECT_EQ(Counts["Level Exit"], 1) << "seed " << Seed;
  }
}

TEST_F(OldSewersTest, HoldsOnlyRatsVasesAndHarmlessBones) {
  // No toxic rats, no arcane workshops, and bones that wake no ghost
  const std::set<std::string> Allowed = {
      "Level Entry", "Level Exit", getName(EntityDb, "sewer_rat"),
      getName(EntityDb, "common_vase"),
      getName(EntityDb, "decor_skeletal_remains")};
  for (unsigned Seed = 0; Seed < 20; ++Seed) {
    for (const auto &[Name, Count] : generate(Seed)) {
      EXPECT_TRUE(Allowed.count(Name)) << Name << " in seed " << Seed;
    }
  }
}

TEST_F(OldSewersTest, HasAFewRatsOnEveryFloor) {
  // Measured over these 20 seeds: 1 to 8 rats, 3.95 on average; the sewers
  // have 5 to 16 rats, 9.6 on average, and a toxic rat
  const auto Rat = getName(EntityDb, "sewer_rat");
  int Total = 0;
  for (unsigned Seed = 0; Seed < 20; ++Seed) {
    const auto Rats = generate(Seed)[Rat];
    EXPECT_GE(Rats, 1) << "seed " << Seed;
    EXPECT_LE(Rats, 10) << "seed " << Seed;
    Total += Rats;
  }
  EXPECT_GE(Total, 2 * 20) << "Expect 2 to 6 rats per floor on average";
  EXPECT_LE(Total, 6 * 20) << "Expect 2 to 6 rats per floor on average";
}

} // namespace
