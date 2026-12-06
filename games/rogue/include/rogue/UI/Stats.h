#ifndef ROGUE_UI_STATS_H
#define ROGUE_UI_STATS_H

#include <entt/entt.hpp>
#include <rogue/Components/Stats.h>
#include <rogue/UI/Decorator.h>
#include <string>
#include <string_view>

namespace rogue::ui {
class Controller;
class ItemSelect;
} // namespace rogue::ui

namespace rogue::ui {

/// Returns what the stat ("Str", "Dex", "Int" or "Vit") does, tagged as in
/// TextMarkup.h, empty for any other name
std::string getStatDescription(std::string_view Stat);

class StatsController : public BaseRectDecorator {
public:
  StatsController() = delete;
  StatsController(Controller &Ctrl, StatsComp &Stats, entt::entity Entity,
                  entt::registry &Reg);
  bool handleInput(int Char) final;
  std::string getInteractMsg() const final;

  /// Shows the current stats, items and buffs change them
  void update() final;
  void draw(cxxg::Screen &Scr) const final;

protected:
  Controller &Ctrl;
  StatsComp &Stats;
  entt::entity Entity;
  entt::registry &Reg;
  std::shared_ptr<ItemSelect> ItSel;
};

} // namespace rogue::ui

#endif // #define ROGUE_UI_STATS_H
