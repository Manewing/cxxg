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

/// Generates the halls of the Rune Forge from the game's own data
class RuneForgeFloorTest : public ::testing::Test {
public:
  void SetUp() override { rogue::random::seed(42); }

  /// Generates a level of the given level config
  std::shared_ptr<rogue::Level> generate(const std::string &Config,
                                         unsigned Seed, int LevelId = 0) {
    rogue::LevelGeneratorLoader Loader(Ctx, DataDir);
    return Loader.load(Seed, DataDir / "levels/rune_forge" / Config)
        ->generateLevel(LevelId);
  }

  /// Counts the entities of a generated halls floor by their name
  std::map<std::string, int> generate(unsigned Seed) {
    return countNames(*generate("forge_halls.json", Seed));
  }

  static std::map<std::string, int> countNames(const rogue::Level &Lvl) {
    std::map<std::string, int> Counts;
    for (const auto &[Entity, NC] : Lvl.Reg.view<rogue::NameComp>().each()) {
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

TEST_F(RuneForgeFloorTest, HeartHoldsTheGolemItsGuardsAndABench) {
  // The halls have a work bench only by chance, the heart always has one
  const auto Heart = generate("forge_heart.json", 0);
  const std::map<std::string, int> Expected = {
      {"Forge Golem", 1},  {"Level Entry", 1},   {"Level Exit", 1},
      {"Repair Drone", 1}, {"Sentry Turret", 2}, {"Work Bench", 1}};
  EXPECT_EQ(countNames(*Heart), Expected);
  EXPECT_EQ(Heart->Map.getSize(), ymir::Size2d<int>(48, 14));
}

TEST_F(RuneForgeFloorTest, HeartsMoltenChannelIsFloorThatCanBeCrossed) {
  // The channel is drawn as glowing ground; it looks like floor, so it must
  // neither block the way nor the view
  const auto Heart = generate("forge_heart.json", 0);
  std::vector<ymir::Point2d<int>> Channel;
  std::vector<ymir::Point2d<int>> Blocking;
  for (std::size_t Layer = 0; Layer < rogue::Level::LayerNames.size();
       ++Layer) {
    Heart->Map.get(Layer).forEach([&](auto Pos, const rogue::Tile &T) {
      if (T.kind() != '~') {
        return;
      }
      Channel.push_back(Pos);
      if (Heart->isBodyBlocked(Pos) || Heart->isLOSBlocked(Pos)) {
        Blocking.push_back(Pos);
      }
    });
  }
  EXPECT_FALSE(Channel.empty());
  EXPECT_EQ(Blocking, std::vector<ymir::Point2d<int>>{});
}

TEST_F(RuneForgeFloorTest, ForgeIsTwoLevelsOfHallsAndThenTheHeart) {
  for (int LevelId = 0; LevelId < 2; ++LevelId) {
    const auto Halls = generate("l1.json", 0, LevelId);
    EXPECT_EQ(Halls->Map.getSize(), ymir::Size2d<int>(80, 24)) << LevelId;
    EXPECT_EQ(countNames(*Halls).count("Forge Golem"), 0u) << LevelId;
  }
  EXPECT_EQ(countNames(*generate("l1.json", 0, 2))["Forge Golem"], 1);
}

TEST_F(RuneForgeFloorTest, ForgeIsADungeonWithABoss) {
  const auto LevelDb = rogue::LevelDatabase::load(DataDir / "level_db.json");
  const auto &Forge = LevelDb.getDungeon("rune_forge");
  // The database prefixes the paths with its own directory
  EXPECT_EQ(Forge.Level.LevelConfig, DataDir / "levels/rune_forge/l1.json");
  EXPECT_TRUE(Forge.HasBoss) << "The Forge Golem waits in the heart";
}

} // namespace
