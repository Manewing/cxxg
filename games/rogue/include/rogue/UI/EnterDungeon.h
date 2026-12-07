#ifndef ROGUE_UI_ENTER_DUNGEON_H
#define ROGUE_UI_ENTER_DUNGEON_H

#include <functional>
#include <string>

namespace rogue {
struct DungeonInfo;
} // namespace rogue

namespace rogue::ui {
class Controller;
class YesNoDialog;

/// The question asked before entering \p Dungeon: there is no way back before
/// its end, and whether a boss waits there, never which
std::string getEnterDungeonQuestion(const DungeonInfo &Dungeon);

/// Asks the player whether to enter \p Dungeon, calls \p OnEnter on yes
YesNoDialog &askToEnterDungeon(Controller &Ctrl, const DungeonInfo &Dungeon,
                               std::function<void()> OnEnter);

} // namespace rogue::ui

#endif // #ifndef ROGUE_UI_ENTER_DUNGEON_H
