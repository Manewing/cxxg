#include <gtest/gtest.h>
#include <rogue/Context.h>
#include <rogue/CraftingHandler.h>
#include <rogue/EntityDatabase.h>
#include <rogue/GameWorld.h>
#include <rogue/ItemDatabase.h>
#include <rogue/Level.h>
#include <rogue/LevelDatabase.h>
#include <rogue/LevelGenerator.h>
#include <rogue/TextMarkup.h>

#include <set>
#include <string>
#include <vector>

namespace {

class GameWorldTest : public ::testing::Test {
public:
  void SetUp() override {
    EvHub = rogue::EventHub();
    ItemDb = rogue::ItemDatabase();
    EntityDb = rogue::EntityDatabase();
    LevelDb = rogue::LevelDatabase();
    CraftingDb = rogue::CraftingDatabase();
    Crafter = rogue::CraftingHandler(ItemDb);
  }

  rogue::EventHub EvHub;
  rogue::ItemDatabase ItemDb;
  rogue::EntityDatabase EntityDb;
  rogue::LevelDatabase LevelDb;
  rogue::CraftingDatabase CraftingDb;
  rogue::CraftingHandler Crafter;
  rogue::GameContext Ctx{EvHub, ItemDb, EntityDb, LevelDb, CraftingDb, Crafter};
};

TEST_F(GameWorldTest, MultiLevelDungeonEmpty) {
  rogue::EmptyLevelGenerator LvlGen(Ctx, "", {{1, 1}});
  rogue::MultiLevelDungeon MLD(LvlGen);

  EXPECT_EQ(MLD.getCurrentLevelIdx(), 0);
  EXPECT_EQ(MLD.getCurrentLevel(), nullptr);
  EXPECT_THROW(MLD.getCurrentLevelOrFail(), std::runtime_error);

  const auto &MLDConst = MLD;
  EXPECT_EQ(MLDConst.getCurrentLevel(), nullptr);
  EXPECT_THROW(MLDConst.getCurrentLevelOrFail(), std::runtime_error);
}

TEST_F(GameWorldTest, MultiLevelDungeonSwitchLevel) {
  rogue::EmptyLevelGenerator LvlGen(Ctx, "", {{1, 1}});
  rogue::MultiLevelDungeon MLD(LvlGen);

  EXPECT_EQ(MLD.getCurrentLevel(), nullptr);

  MLD.switchLevel(0, true);
  ASSERT_NE(MLD.getCurrentLevel(), nullptr);
  EXPECT_EQ(MLD.getCurrentLevelOrFail().getLevelId(), 0);
  EXPECT_EQ(MLD.getCurrentLevelIdx(), 0);

  MLD.switchLevel(1, true);
  ASSERT_NE(MLD.getCurrentLevel(), nullptr);
  EXPECT_EQ(MLD.getCurrentLevelOrFail().getLevelId(), 1);
  EXPECT_EQ(MLD.getCurrentLevelIdx(), 1);

  // No gaps in levels are allowed when advancing
  EXPECT_THROW(MLD.switchLevel(3, true), std::runtime_error);
  EXPECT_EQ(MLD.getCurrentLevelIdx(), 1);
}

/// a and d are open from the start; a opens b and d and reveals the work
/// bench, b opens c and reveals the work bench as well, c unlocks nothing
rogue::LevelDatabase makeClearDb() {
  rogue::LevelDatabase Db;
  rogue::DungeonInfo A;
  A.DisplayName = "A";
  A.StartUnlocked = true;
  A.Unlocks = {{"entrance", {"b", "d"}}, {"hub", {"work_bench"}}};
  Db.addDungeon("a", A);
  rogue::DungeonInfo B;
  B.DisplayName = "B";
  B.Unlocks = {{"entrance", {"c"}}, {"hub", {"work_bench"}}};
  Db.addDungeon("b", B);
  rogue::DungeonInfo C;
  C.DisplayName = "C";
  Db.addDungeon("c", C);
  rogue::DungeonInfo D;
  D.DisplayName = "D";
  D.StartUnlocked = true;
  Db.addDungeon("d", D);
  return Db;
}

TEST(ClearMessagesTest, TellTheClearAndOnlyWhatItNewlyUnlocks) {
  const auto Db = makeClearDb();
  struct Case {
    std::string DungeonId;
    std::set<std::string> Cleared;
    std::vector<std::string> Expected;
  };
  const std::vector<Case> Cases = {
      // d is open from the start, the clear does not mention it
      {"a",
       {},
       {"You cleared the A.", "The seal on the entrance to the B fades.",
        "Something has changed in the hub."}},
      // a revealed the work bench already
      {"b",
       {"a"},
       {"You cleared the B.", "The seal on the entrance to the C fades."}},
      {"c", {"a", "b"}, {"You cleared the C."}},
      {"d", {}, {"You cleared the D."}},
      // A dungeon cleared again tells nothing
      {"a", {"a"}, {}},
      {"c", {"a", "b", "c"}, {}},
  };
  for (const auto &C : Cases) {
    std::string Cleared;
    for (const auto &Id : C.Cleared) {
      Cleared += Id + " ";
    }
    EXPECT_EQ(rogue::getClearMessages(Db, C.DungeonId, C.Cleared), C.Expected)
        << "Clearing " << C.DungeonId << " after clearing: " << Cleared;
  }
}

TEST(ClearMessagesTest, ShowNamesAsWritten) {
  rogue::LevelDatabase Db;
  rogue::DungeonInfo Den;
  Den.DisplayName = "{heal} Den";
  Db.addDungeon("den", Den);
  rogue::DungeonInfo Other;
  Other.DisplayName = "Other";
  Other.Unlocks = {{"entrance", {"den"}}};
  Db.addDungeon("other", Other);

  std::vector<std::string> Plain;
  for (const auto &Message : rogue::getClearMessages(Db, "other", {})) {
    Plain.push_back(rogue::markup::toPlainText(Message));
  }
  EXPECT_EQ(Plain, (std::vector<std::string>{
                       "You cleared the Other.",
                       "The seal on the entrance to the {heal} Den fades.",
                   }));
}

TEST(ClearMessagesTest, UnknownDungeonThrows) {
  const auto Db = makeClearDb();
  EXPECT_THROW(rogue::getClearMessages(Db, "unknown", {}), std::out_of_range);
}

} // namespace
