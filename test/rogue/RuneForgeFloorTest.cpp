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

const std::filesystem::path DataDir = ROGUE_DATA_DIR;

/// Generates the halls of the Rune Forge from the game's own data
class RuneForgeFloorTest : public ::testing::Test {
public:
  void SetUp() override { rogue::random::seed(42); }

  /// Counts the entities of a generated floor by their name
  std::map<std::string, int> generate(unsigned Seed) {
    rogue::LevelGeneratorLoader Loader(Ctx, DataDir);
    const auto Gen =
        Loader.load(Seed, DataDir / "levels/rune_forge/forge_halls.json");
    const auto Lvl = Gen->generateLevel(0);
    std::map<std::string, int> Counts;
    for (const auto &[Entity, NC] : Lvl->Reg.view<rogue::NameComp>().each()) {
      Counts[NC.Name]++;
    }
    return Counts;
  }

  /// The name an entity of the template is shown with
  std::string getName(const std::string &Template) {
    entt::registry Reg;
    rogue::EntityFactory Factory(Reg, EntityDb);
    const auto Entity =
        Factory.createEntity(EntityDb.getEntityTemplateId(Template));
    return Reg.get<rogue::NameComp>(Entity).Name;
  }

  rogue::EventHub Hub;
  rogue::ItemDatabase ItemDb =
      rogue::ItemDatabase::load(DataDir / "item_db.json");
  rogue::EntityDatabase EntityDb =
      rogue::EntityDatabase::load(ItemDb, DataDir / "entity_db.json");
  rogue::LevelDatabase LevelDb;
  rogue::CraftingDatabase CraftingDb;
  rogue::CraftingHandler Crafter{ItemDb};
  rogue::GameContext Ctx{Hub, ItemDb, EntityDb, LevelDb, CraftingDb, Crafter};
};

TEST_F(RuneForgeFloorTest, EveryFloorHasOneEntryAndOneExit) {
  for (unsigned Seed = 0; Seed < 20; ++Seed) {
    auto Counts = generate(Seed);
    EXPECT_EQ(Counts["Level Entry"], 1) << "seed " << Seed;
    EXPECT_EQ(Counts["Level Exit"], 1) << "seed " << Seed;
  }
}

TEST_F(RuneForgeFloorTest, FloorHoldsConstructsBenchesAndChestsOnly) {
  const std::set<std::string> Expected = {
      "Level Entry",  "Level Exit",           "Work Bench",
      "Spark Wisp",   "Sentry Turret",        "Dormant Sentinel",
      "Repair Drone", getName("common_chest")};
  int Constructs = 0;
  for (unsigned Seed = 0; Seed < 20; ++Seed) {
    for (const auto &[Name, Count] : generate(Seed)) {
      EXPECT_EQ(Expected.count(Name), 1u) << Name << ", seed " << Seed;
      if (Name == "Spark Wisp" || Name == "Sentry Turret" ||
          Name == "Dormant Sentinel" || Name == "Repair Drone") {
        Constructs += Count;
      }
    }
  }
  // About 9 constructs per floor
  EXPECT_GT(Constructs, 20 * 4);
}

} // namespace
