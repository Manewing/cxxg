#include <cxxg/Screen.h>
#include <gtest/gtest.h>
#include <rogue/LevelDatabase.h>
#include <rogue/TextMarkup.h>
#include <rogue/UI/Controller.h>
#include <rogue/UI/Controls.h>
#include <rogue/UI/GameWon.h>
#include <rogue/UI/Tooltip.h>

#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {

using rogue::ui::Controls;

/// Three dungeons, no matter which
rogue::LevelDatabase makeLevelDb() {
  rogue::LevelDatabase Db;
  Db.addDungeon("a", {});
  Db.addDungeon("b", {});
  Db.addDungeon("c", {});
  return Db;
}

std::string getPlainWonText(const std::set<std::string> &Cleared) {
  return rogue::markup::toPlainText(
      rogue::ui::getGameWonText(makeLevelDb(), Cleared));
}

TEST(GameWonTest, QuestionTellsTheJourneyEnds) {
  EXPECT_EQ(rogue::ui::getLeaveQuestion(),
            "Leave through the gate? Your journey ends here.");
}

TEST(GameWonTest, TextCountsTheClearedDungeonsOfAll) {
  EXPECT_EQ(getPlainWonText({"a", "c"}),
            "You step through the gate and leave the dungeons behind you.\n\n"
            "Dungeons cleared: 2 of 3\n\n"
            "Press any key to start a new game.");
}

TEST(GameWonTest, TextCountsOnlyKnownDungeons) {
  EXPECT_NE(getPlainWonText({"a", "removed"}).find("Dungeons cleared: 1 of 3"),
            std::string::npos);
}

TEST(GameWonTest, ScreenShowsTheWholeTextInTheMiddleOf80x24) {
  std::stringstream Out;
  cxxg::Screen Scr{cxxg::types::Size{80, 24}, Out, false};

  rogue::ui::drawGameWon(
      Scr, rogue::ui::getGameWonText(makeLevelDb(), {"a", "b", "c"}));

  // A 50x10 window, 15 columns and 7 rows from the top left
  const std::string Margin(15, ' ');
  const std::vector<std::string> Expected = {
      "+-------------------[You Won]--------------------+",
      "| You step through the gate and leave the        |",
      "| dungeons behind you.                           |",
      "|                                                |",
      "| Dungeons cleared: 3 of 3                       |",
      "|                                                |",
      "| Press any key to start a new game.             |",
      "|                                                |",
      "|                                                |",
      "+------------------------------------------------+",
  };
  std::vector<std::string> Rows;
  for (int Y = 0; Y < 24; Y++) {
    Rows.push_back(std::as_const(Scr)[Y].getBuffer());
  }
  for (int Y = 0; Y < 24; Y++) {
    const bool InWindow = Y >= 7 && Y < 17;
    const std::string Row =
        InWindow ? Margin + Expected.at(Y - 7) + Margin : std::string(80, ' ');
    EXPECT_EQ(Rows.at(Y), Row) << "Row " << Y;
  }
}

/// The dialog on an 80x24 screen, counting how often the player left
class LeaveDialogTest : public ::testing::Test {
public:
  void SetUp() override {
    rogue::ui::askToLeave(Ctrl, [this]() { Left++; });
  }

  bool isOpen() const {
    return Ctrl.getWindowOfType<rogue::ui::YesNoDialog>() != nullptr;
  }

  std::stringstream Out;
  cxxg::Screen Scr{cxxg::types::Size{80, 24}, Out, false};
  rogue::ui::Controller Ctrl{Scr};
  int Left = 0;
};

TEST_F(LeaveDialogTest, YesLeavesOnce) {
  Ctrl.handleInput(Controls::MoveLeft.Char);
  Ctrl.handleInput(Controls::Interact.Char);
  EXPECT_EQ(Left, 1);
  EXPECT_FALSE(isOpen());
}

TEST_F(LeaveDialogTest, NoStays) {
  Ctrl.handleInput(Controls::MoveLeft.Char);
  Ctrl.handleInput(Controls::MoveRight.Char);
  Ctrl.handleInput(Controls::Interact.Char);
  EXPECT_EQ(Left, 0);
  EXPECT_FALSE(isOpen());
}

TEST_F(LeaveDialogTest, InteractingAgainRightAwayStays) {
  // The player opened the dialog with [e] at the gate, it starts on No
  Ctrl.handleInput(Controls::Interact.Char);
  EXPECT_EQ(Left, 0);
  EXPECT_FALSE(isOpen());
}

} // namespace
