#include <cxxg/Screen.h>
#include <gtest/gtest.h>
#include <rogue/LevelDatabase.h>
#include <rogue/TextMarkup.h>
#include <rogue/UI/Controller.h>
#include <rogue/UI/Controls.h>
#include <rogue/UI/EnterDungeon.h>
#include <rogue/UI/Tooltip.h>

#include <sstream>
#include <string>
#include <utility>

namespace {

using rogue::ui::Controls;

rogue::DungeonInfo makeDungeon(std::string Name, bool HasBoss) {
  rogue::DungeonInfo Dungeon;
  Dungeon.DisplayName = std::move(Name);
  Dungeon.HasBoss = HasBoss;
  return Dungeon;
}

TEST(EnterDungeonTest, QuestionWarnsThereIsNoWayBack) {
  EXPECT_EQ(rogue::ui::getEnterDungeonQuestion(makeDungeon("Rat Pit", false)),
            "Enter the Rat Pit? There is no way back until its end.");
}

TEST(EnterDungeonTest, QuestionTellsABossWaitsButNotWhich) {
  EXPECT_EQ(rogue::ui::getEnterDungeonQuestion(makeDungeon("Sewers", true)),
            "Enter the Sewers? A boss waits at its end. There is no way back "
            "until then.");
}

TEST(EnterDungeonTest, QuestionShowsTheNameAsWritten) {
  const auto Question =
      rogue::ui::getEnterDungeonQuestion(makeDungeon("Pit of {heal}", false));
  EXPECT_EQ(rogue::markup::toPlainText(Question),
            "Enter the Pit of {heal}? There is no way back until its end.");
}

/// The dialog on an 80x24 screen, counting how often the player entered
class EnterDungeonDialogTest : public ::testing::Test {
public:
  void SetUp() override {
    rogue::ui::askToEnterDungeon(Ctrl, makeDungeon("Sewers", true),
                                 [this]() { Entered++; });
  }

  /// The rows of the screen as the player sees them
  std::string drawScreen() {
    Ctrl.update();
    Scr.clear();
    if (const auto *Dialog = Ctrl.getWindowOfType<rogue::ui::YesNoDialog>()) {
      Dialog->draw(Scr);
    }
    std::string Text;
    for (int Y = 0; Y < 24; Y++) {
      Text += std::as_const(Scr)[Y].getBuffer() + "\n";
    }
    return Text;
  }

  bool isOpen() const {
    return Ctrl.getWindowOfType<rogue::ui::YesNoDialog>() != nullptr;
  }

  std::stringstream Out;
  cxxg::Screen Scr{cxxg::types::Size{80, 24}, Out, false};
  rogue::ui::Controller Ctrl{Scr};
  int Entered = 0;
};

TEST_F(EnterDungeonDialogTest, ShowsTheWholeQuestion) {
  const auto Text = drawScreen();
  for (const auto *Line :
       {"| Enter the Sewers? A boss waits at ",
        "| its end. There is no way back until", "| then. "}) {
    EXPECT_NE(Text.find(Line), std::string::npos) << Line << "\n" << Text;
  }
}

TEST_F(EnterDungeonDialogTest, YesEntersOnce) {
  Ctrl.handleInput(Controls::MoveLeft.Char);
  Ctrl.handleInput(Controls::Interact.Char);
  EXPECT_EQ(Entered, 1);
  EXPECT_FALSE(isOpen());
}

TEST_F(EnterDungeonDialogTest, NoDoesNotEnter) {
  Ctrl.handleInput(Controls::MoveLeft.Char);
  Ctrl.handleInput(Controls::MoveRight.Char);
  Ctrl.handleInput(Controls::Interact.Char);
  EXPECT_EQ(Entered, 0);
  EXPECT_FALSE(isOpen());
}

TEST_F(EnterDungeonDialogTest, InteractingAgainRightAwayDoesNotEnter) {
  // The player opened the dialog with [e], a second [e] must not enter: the
  // dialog starts on No
  Ctrl.handleInput(Controls::Interact.Char);
  EXPECT_EQ(Entered, 0);
  EXPECT_FALSE(isOpen());
}

TEST_F(EnterDungeonDialogTest, ClosingDoesNotEnter) {
  Ctrl.handleInput(Controls::CloseWindow.Char);
  EXPECT_EQ(Entered, 0);
  EXPECT_FALSE(isOpen());
}

} // namespace
