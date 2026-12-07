#include <cxxg/Screen.h>
#include <rogue/LevelDatabase.h>
#include <rogue/TextMarkup.h>
#include <rogue/UI/Controller.h>
#include <rogue/UI/GameWon.h>
#include <rogue/UI/Tooltip.h>

#include <sstream>

namespace rogue::ui {

std::string getLeaveQuestion() {
  return "Leave through the gate? Your journey ends here.";
}

YesNoDialog &askToLeave(Controller &Ctrl, std::function<void()> OnLeave) {
  return Ctrl.createYesNoDialog(getLeaveQuestion(),
                                [OnLeave = std::move(OnLeave)](bool Yes) {
                                  if (Yes) {
                                    OnLeave();
                                  }
                                });
}

std::string getGameWonText(const LevelDatabase &LevelDb,
                           const std::set<std::string> &Cleared) {
  std::size_t NumCleared = 0;
  for (const auto &Id : Cleared) {
    NumCleared += LevelDb.hasDungeon(Id) ? 1 : 0;
  }
  std::ostringstream SS;
  SS << "You step through the gate and leave the dungeons behind you.\n\n"
     << markup::tagged(markup::Tag::Header, "Dungeons cleared:") << " "
     << NumCleared << " of " << LevelDb.getDungeons().size() << "\n\n"
     << "Press any key to start a new game.";
  return SS.str();
}

void drawGameWon(cxxg::Screen &Scr, const std::string &Text) {
  const cxxg::types::Size Size{50, 10};
  const auto ScrSize = Scr.getSize();
  const cxxg::types::Position Pos{static_cast<int>((ScrSize.X - Size.X) / 2),
                                  static_cast<int>((ScrSize.Y - Size.Y) / 2)};
  Tooltip(Pos, Size, Text, "You Won").draw(Scr);
}

} // namespace rogue::ui
