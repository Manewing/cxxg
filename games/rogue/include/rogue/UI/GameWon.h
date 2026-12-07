#ifndef ROGUE_UI_GAME_WON_H
#define ROGUE_UI_GAME_WON_H

#include <functional>
#include <set>
#include <string>

namespace cxxg {
class Screen;
} // namespace cxxg

namespace rogue {
class LevelDatabase;
} // namespace rogue

namespace rogue::ui {
class Controller;
class YesNoDialog;

/// The question asked before the player leaves through the final gate
std::string getLeaveQuestion();

/// Asks the player whether to leave, calls \p OnLeave on yes
YesNoDialog &askToLeave(Controller &Ctrl, std::function<void()> OnLeave);

/// The text of the win screen: how many of the dungeons in \p LevelDb the
/// player cleared, ids of \p Cleared that \p LevelDb does not know don't count
std::string getGameWonText(const LevelDatabase &LevelDb,
                           const std::set<std::string> &Cleared);

/// Draws the win screen showing \p Text in the middle of \p Scr
void drawGameWon(cxxg::Screen &Scr, const std::string &Text);

} // namespace rogue::ui

#endif // #ifndef ROGUE_UI_GAME_WON_H
