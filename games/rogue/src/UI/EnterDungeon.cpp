#include <rogue/LevelDatabase.h>
#include <rogue/TextMarkup.h>
#include <rogue/UI/Controller.h>
#include <rogue/UI/EnterDungeon.h>
#include <rogue/UI/Tooltip.h>

namespace rogue::ui {

std::string getEnterDungeonQuestion(const DungeonInfo &Dungeon) {
  std::string Text = "Enter the " + markup::escape(Dungeon.DisplayName) + "?";
  if (Dungeon.HasBoss) {
    return Text + " A boss waits at its end. There is no way back until then.";
  }
  return Text + " There is no way back until its end.";
}

YesNoDialog &askToEnterDungeon(Controller &Ctrl, const DungeonInfo &Dungeon,
                               std::function<void()> OnEnter) {
  return Ctrl.createYesNoDialog(getEnterDungeonQuestion(Dungeon),
                                [OnEnter = std::move(OnEnter)](bool Yes) {
                                  if (Yes) {
                                    OnEnter();
                                  }
                                });
}

} // namespace rogue::ui
