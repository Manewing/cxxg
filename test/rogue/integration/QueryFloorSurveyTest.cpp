#include "DataDir.h"
#include <gtest/gtest.h>
#include <rogue/Context.h>
#include <rogue/CraftingHandler.h>
#include <rogue/EventHub.h>
#include <rogue/Query/FloorSurvey.h>
#include <rogue/Query/GameData.h>

namespace {

/// Surveys of the game's dungeons
class QueryFloorSurveyTest : public ::testing::Test {
public:
  static void SetUpTestSuite() {
    rogue::query::DataPathOptions Opts;
    Opts.DataDir = rogue::test::getDataDir();
    Data = std::make_unique<rogue::query::GameData>(
        rogue::query::resolveDataPaths(Opts));
  }
  static void TearDownTestSuite() { Data.reset(); }

  rogue::query::DungeonSurvey survey(const std::string &Dungeon, unsigned Runs,
                                     unsigned Seed) {
    rogue::EventHub Hub;
    rogue::CraftingHandler Crafter(Data->ItemDb);
    const rogue::GameContext Ctx{
        Hub,           Data->ItemDb,     Data->EntityDb,
        Data->LevelDb, Data->CraftingDb, Crafter};
    return rogue::query::surveyDungeon(Ctx, rogue::test::getDataDir(), Dungeon,
                                       Runs, Seed);
  }

  static std::unique_ptr<rogue::query::GameData> Data;
};

std::unique_ptr<rogue::query::GameData> QueryFloorSurveyTest::Data;

TEST_F(QueryFloorSurveyTest, OldSewersIsOneFloorWithRatsAndVases) {
  const auto Survey = survey("old_sewers", 5, 1);
  EXPECT_EQ(Survey.Seeds.size(), 5u);
  ASSERT_EQ(Survey.Floors.size(), 1u);
  const auto &Floor = Survey.Floors.at(0);
  EXPECT_EQ(Floor.Runs, 5u);
  EXPECT_EQ(Floor.Kinds.at("sewer_rat"),
            rogue::query::LootSourceKind::Creature);
  EXPECT_EQ(Floor.Kinds.at("common_vase"),
            rogue::query::LootSourceKind::Container);
  EXPECT_GE(Floor.Entities.at("sewer_rat").Min, 1u);
  // Every rat leaves Sewer Meat or Leather Scrap
  EXPECT_FALSE(Floor.CreatureItems.empty());
}

TEST_F(QueryFloorSurveyTest, SameSeedGivesTheSameSurvey) {
  const auto A = survey("old_sewers", 3, 42);
  const auto B = survey("old_sewers", 3, 42);
  ASSERT_EQ(A.Floors.size(), B.Floors.size());
  auto Means = [](const auto &Summaries) {
    std::map<std::string, double> M;
    for (const auto &[Key, Summary] : Summaries) {
      M[std::to_string(static_cast<int>(Key))] = Summary.Mean;
    }
    return M;
  };
  EXPECT_EQ(Means(A.Run.ContainerItems), Means(B.Run.ContainerItems));
  EXPECT_EQ(Means(A.Run.CreatureItems), Means(B.Run.CreatureItems));
  EXPECT_EQ(A.Seeds, B.Seeds);
}

TEST_F(QueryFloorSurveyTest, RunIsTheSumOfItsFloors) {
  const auto Survey = survey("arachnoth_brood", 3, 5);
  ASSERT_EQ(Survey.Floors.size(), 3u);
  for (const auto &[Name, RunCount] : Survey.Run.Entities) {
    double FloorMeans = 0.0;
    for (const auto &Floor : Survey.Floors) {
      if (const auto It = Floor.Entities.find(Name);
          It != Floor.Entities.end()) {
        FloorMeans += It->second.Mean;
      }
    }
    EXPECT_NEAR(RunCount.Mean, FloorMeans, 1e-9) << Name;
  }
  // Large silk cocoons hatch spiders during play
  EXPECT_EQ(Survey.Run.Spawners.at("large_silk_cocoon"),
            std::set<std::string>{"arachnoth_hatchling"});
}

TEST_F(QueryFloorSurveyTest, TreesAndCocoonsAreBreakablesSpidersCreatures) {
  using rogue::query::LootSourceKind;
  const auto Brood = survey("arachnoth_brood", 1, 5);
  EXPECT_EQ(Brood.Run.Kinds.at("silk_cocoon"), LootSourceKind::Breakable);
  EXPECT_EQ(Brood.Run.Kinds.at("large_silk_cocoon"), LootSourceKind::Breakable);
  EXPECT_EQ(Brood.Run.Kinds.at("arachnoth_broodguard"),
            LootSourceKind::Creature);
  const auto Grove = survey("grove_heart", 1, 5);
  EXPECT_EQ(Grove.Run.Kinds.at("pine_tree"), LootSourceKind::Breakable);
  EXPECT_EQ(Grove.Run.Kinds.at("grove_guardian"), LootSourceKind::Creature);
  // The trees' logs are counted apart from what the creatures drop
  EXPECT_FALSE(Grove.Run.BreakableItems.empty());
}

} // namespace
