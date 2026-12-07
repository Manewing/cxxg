#include "DataDir.h"
#include <cxxg/Screen.h>
#include <gtest/gtest.h>
#include <rogue/LevelDatabase.h>
#include <rogue/TextMarkup.h>
#include <rogue/UI/Controller.h>
#include <rogue/UI/EnterDungeon.h>
#include <rogue/UI/Tooltip.h>

#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {

/// The words of \p Text, without the scroll arrows of a text box
std::vector<std::string> getWords(const std::string &Text) {
  std::vector<std::string> Words;
  std::stringstream SS(Text);
  std::string Word;
  while (SS >> Word) {
    while (!Word.empty() &&
           std::string("|^v").find(Word.back()) != std::string::npos) {
      Word.pop_back();
    }
    if (!Word.empty()) {
      Words.push_back(Word);
    }
  }
  return Words;
}

/// The words the open dialog shows between its title and its buttons
std::vector<std::string> getVisibleWords(cxxg::Screen &Scr) {
  std::string Text;
  bool InDialog = false;
  for (int Y = 0; Y < 24; Y++) {
    const auto &Row = std::as_const(Scr)[Y].getBuffer();
    if (Row.find("[Confirm]") != std::string::npos) {
      InDialog = true;
      continue;
    }
    if (Row.find("| Yes No") != std::string::npos) {
      break;
    }
    if (InDialog) {
      const auto Left = Row.find('|');
      const auto Right = Row.rfind('|');
      Text += Row.substr(Left + 1, Right - Left - 1) + " ";
    }
  }
  return getWords(Text);
}

TEST(EnterDungeonUITest, EveryDungeonsQuestionFitsTheDialog) {
  const auto LevelDb =
      rogue::LevelDatabase::load(rogue::test::getDataDir() / "level_db.json");
  for (const auto &[Id, Dungeon] : LevelDb.getDungeons()) {
    std::stringstream Out;
    cxxg::Screen Scr{cxxg::types::Size{80, 24}, Out, false};
    rogue::ui::Controller Ctrl{Scr};
    rogue::ui::askToEnterDungeon(Ctrl, Dungeon, []() {});
    Ctrl.update();
    Ctrl.getWindowOfType<rogue::ui::YesNoDialog>()->draw(Scr);

    const auto Question =
        rogue::markup::toPlainText(rogue::ui::getEnterDungeonQuestion(Dungeon));
    EXPECT_EQ(getVisibleWords(Scr), getWords(Question)) << Id;
  }
}

} // namespace
