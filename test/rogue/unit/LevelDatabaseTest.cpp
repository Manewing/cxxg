#include <fstream>
#include <gtest/gtest.h>
#include <rogue/LevelDatabase.h>
#include <rogue/Random.h>

#include <filesystem>
#include <set>
#include <string>

namespace {

TEST(LevelDatabaseTest, LevelInstanceGetInfo) {
  rogue::LevelInstance LI("world_type", "level_cfg.json");
  auto LIInfo = LI.getLevelInfo();
  EXPECT_EQ(LIInfo.WorldType, "world_type");
  EXPECT_EQ(LIInfo.LevelConfig, "level_cfg.json");
}

TEST(LevelDatabaseTest, EmptyLevelTable) {
  rogue::LevelTable LTB;
  EXPECT_THROW(LTB.getLevelInfo(), std::runtime_error);
}

TEST(LevelDatabaseTest, LevelTableGetSlotForRoll) {
  rogue::LevelTable LTB({
      {std::make_shared<rogue::LevelInstance>("a", "b"), 5},
      {std::make_shared<rogue::LevelInstance>("c", "d"), 10},
      {std::make_shared<rogue::LevelInstance>("e", "f"), 20},
  });

  // Sum of weight: 35
  // Rnd Weight: 0-35
  EXPECT_EQ(LTB.getSlotForRoll(0, LTB.getSlots()), 0);
  EXPECT_EQ(LTB.getSlotForRoll(5, LTB.getSlots()), 1);
  EXPECT_EQ(LTB.getSlotForRoll(6, LTB.getSlots()), 1);
  EXPECT_EQ(LTB.getSlotForRoll(12, LTB.getSlots()), 1);
  EXPECT_EQ(LTB.getSlotForRoll(15, LTB.getSlots()), 2);
  EXPECT_EQ(LTB.getSlotForRoll(30, LTB.getSlots()), 2);

  rogue::random::seed(0);
  auto LI = LTB.getLevelInfo();
  (void)LI;
}

TEST(LevelDatabaseTest, LevelDatabaseEmpty) {
  rogue::LevelDatabase Db;
  EXPECT_THROW(Db.getLevelInfo("foo"), std::out_of_range);
}

TEST(LevelDatabaseTest, LevelDatabaseAddLevelInstance) {
  rogue::LevelDatabase Db;
  auto LTB = std::make_shared<rogue::LevelTable>();
  LTB->reset({
      {std::make_shared<rogue::LevelInstance>("a", "b"), 5},
  });
  Db.addLevelTable("l1", LTB);
  auto LI = Db.getLevelInfo("l1");
  EXPECT_EQ(LI.WorldType, "a");
  EXPECT_EQ(LI.LevelConfig, "b");
  EXPECT_THROW(Db.addLevelTable("l1", LTB), std::out_of_range);
}

TEST(LevelDatabaseTest, LevelDatabaseLoad) {
  std::filesystem::path LevelDbConfig = "level_db.json";
  std::ofstream OutStream(LevelDbConfig);
  ASSERT_TRUE(OutStream.is_open());
  OutStream << R"(
  {
    "level_tables": {
      "level_1": {
        "slots": [
          {
            "type": "level",
            "game_world": "multi_level_dungeon",
            "level_config": "levels/sewers.json",
            "weight": 5
          }
        ]
      },
      "level_2": {
        "slots": [
          {
            "type": "table",
            "ref": "level_1",
            "weight": 5
          },
          {
            "type": "level",
            "game_world": "multi_level_dungeon",
            "level_config": "levels/rat_pit.json",
            "weight": 50
          }
        ]
      }
    }
  }
  )";
  OutStream.close();

  rogue::LevelDatabase Db = rogue::LevelDatabase::load(LevelDbConfig);
  rogue::random::seed(0);
  auto LI = Db.getLevelInfo("level_1");
  EXPECT_EQ(LI.WorldType, "multi_level_dungeon");
  EXPECT_EQ(LI.LevelConfig, "levels/sewers.json");
  LI = Db.getLevelInfo("level_2");
  EXPECT_EQ(LI.WorldType, "multi_level_dungeon");
  EXPECT_EQ(LI.LevelConfig, "levels/rat_pit.json");
}

/// Writes \p Json to \p Path, to load it as a level database
void writeLevelDb(const std::filesystem::path &Path, const std::string &Json) {
  std::ofstream Out(Path);
  ASSERT_TRUE(Out.is_open());
  Out << Json;
}

TEST(LevelDatabaseTest, LoadDungeonsWithAllFieldsAndDefaults) {
  writeLevelDb("dungeons_db.json", R"({
    "level_tables": {},
    "dungeons": {
      "sewers": {
        "display_name": "Sewers",
        "description": "Something big lives here.",
        "has_boss": true,
        "game_world": "multi_level_dungeon",
        "level_config": "levels/sewers.json",
        "start_unlocked": true,
        "unlocks": [
          { "type": "entrance", "id": "cave" },
          { "type": "hub", "id": "work_bench" },
          { "type": "hub", "id": "healer" }
        ]
      },
      "cave": {
        "display_name": "Cave",
        "description": "A cave.",
        "game_world": "multi_level_dungeon",
        "level_config": "levels/cave.json"
      }
    }
  })");

  const auto Db = rogue::LevelDatabase::load("dungeons_db.json");

  const auto &Sewers = Db.getDungeon("sewers");
  EXPECT_EQ(Sewers.DisplayName, "Sewers");
  EXPECT_EQ(Sewers.Description, "Something big lives here.");
  EXPECT_TRUE(Sewers.HasBoss);
  EXPECT_EQ(Sewers.Level.WorldType, "multi_level_dungeon");
  EXPECT_EQ(Sewers.Level.LevelConfig, "levels/sewers.json");
  EXPECT_TRUE(Sewers.StartUnlocked);
  EXPECT_EQ(Sewers.Unlocks, (rogue::UnlockMap{
                                {"entrance", {"cave"}},
                                {"hub", {"healer", "work_bench"}},
                            }));

  const auto &Cave = Db.getDungeon("cave");
  EXPECT_EQ(Cave.DisplayName, "Cave");
  EXPECT_FALSE(Cave.HasBoss);
  EXPECT_FALSE(Cave.StartUnlocked);
  EXPECT_TRUE(Cave.Unlocks.empty());
}

TEST(LevelDatabaseTest, EntranceUnlockOfUnknownDungeonFailsToLoad) {
  writeLevelDb("dungeons_bad_entrance_db.json", R"({
    "level_tables": {},
    "dungeons": {
      "sewers": {
        "display_name": "Sewers",
        "description": "Sewers.",
        "game_world": "multi_level_dungeon",
        "level_config": "levels/sewers.json",
        "unlocks": [ { "type": "entrance", "id": "nowhere" } ]
      }
    }
  })");

  try {
    rogue::LevelDatabase::load("dungeons_bad_entrance_db.json");
    FAIL() << "Expected the unknown dungeon to fail the load";
  } catch (const std::runtime_error &E) {
    EXPECT_STREQ(E.what(), "LevelDatabase: dungeon sewers unlocks the "
                           "entrance of unknown dungeon nowhere");
  }
}

TEST(LevelDatabaseTest, HubUnlocksAreNotDungeons) {
  writeLevelDb("dungeons_hub_db.json", R"({
    "level_tables": {},
    "dungeons": {
      "sewers": {
        "display_name": "Sewers",
        "description": "Sewers.",
        "game_world": "multi_level_dungeon",
        "level_config": "levels/sewers.json",
        "unlocks": [ { "type": "hub", "id": "work_bench" } ]
      }
    }
  })");

  const auto Db = rogue::LevelDatabase::load("dungeons_hub_db.json");
  EXPECT_EQ(Db.getDungeon("sewers").Unlocks,
            (rogue::UnlockMap{{"hub", {"work_bench"}}}));
}

TEST(LevelDatabaseTest, UnknownDungeon) {
  rogue::LevelDatabase Db;
  Db.addDungeon("sewers", {});

  EXPECT_TRUE(Db.hasDungeon("sewers"));
  EXPECT_FALSE(Db.hasDungeon("cave"));
  EXPECT_THROW(Db.getDungeon("cave"), std::out_of_range);
}

TEST(LevelDatabaseTest, AddingADungeonTwiceThrows) {
  rogue::LevelDatabase Db;
  rogue::DungeonInfo First;
  First.DisplayName = "First";
  Db.addDungeon("sewers", First);

  EXPECT_THROW(Db.addDungeon("sewers", {}), std::out_of_range);
  EXPECT_EQ(Db.getDungeon("sewers").DisplayName, "First");
}

TEST(LevelDatabaseTest, NoDungeonsUnlockNothing) {
  const rogue::LevelDatabase Db;
  EXPECT_TRUE(Db.getUnlocked({}).empty());
  EXPECT_TRUE(Db.getUnlocked({"sewers"}).empty());
}

TEST(LevelDatabaseTest, UnlockedAfterClearingDungeons) {
  // a and d are open from the start; a opens b, b opens c, both reveal the
  // work bench
  rogue::LevelDatabase Db;
  rogue::DungeonInfo A;
  A.StartUnlocked = true;
  A.Unlocks = {{"entrance", {"b"}}, {"hub", {"work_bench"}}};
  Db.addDungeon("a", A);
  rogue::DungeonInfo B;
  B.Unlocks = {{"entrance", {"c"}}, {"hub", {"work_bench"}}};
  Db.addDungeon("b", B);
  Db.addDungeon("c", {});
  rogue::DungeonInfo D;
  D.StartUnlocked = true;
  Db.addDungeon("d", D);

  const struct {
    std::set<std::string> Cleared;
    rogue::UnlockMap Unlocked;
  } Cases[] = {
      {{}, {{"entrance", {"a", "d"}}}},
      {{"a"}, {{"entrance", {"a", "b", "d"}}, {"hub", {"work_bench"}}}},
      {{"a", "b"},
       {{"entrance", {"a", "b", "c", "d"}}, {"hub", {"work_bench"}}}},
      {{"c", "d"}, {{"entrance", {"a", "d"}}}},
      {{"gone"}, {{"entrance", {"a", "d"}}}},
      {{"a", "gone"}, {{"entrance", {"a", "b", "d"}}, {"hub", {"work_bench"}}}},
  };
  for (const auto &Case : Cases) {
    std::string Cleared;
    for (const auto &Id : Case.Cleared) {
      Cleared += Id + " ";
    }
    EXPECT_EQ(Db.getUnlocked(Case.Cleared), Case.Unlocked)
        << "Cleared: " << Cleared;
  }
}

} // namespace
