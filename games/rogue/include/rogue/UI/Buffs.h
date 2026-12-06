#ifndef ROGUE_UI_BUFFS_H
#define ROGUE_UI_BUFFS_H

#include <entt/entt.hpp>
#include <rogue/UI/Decorator.h>
#include <string>

namespace rogue::ui {
class TextBox;
} // namespace rogue::ui

namespace rogue::ui {

/// Returns the buffs and attacks of the entity, tagged as in TextMarkup.h: a
/// line per buff, marked "+" for buffs and "-" for debuffs, then a line per
/// attack
std::string getBuffsText(const entt::registry &Reg, entt::entity Entity);

class BuffsInfo : public Decorator {
public:
  BuffsInfo() = delete;
  BuffsInfo(entt::entity Entity, entt::registry &Reg);

  void update() final;
  void draw(cxxg::Screen &Scr) const final;

private:
  entt::entity Entity;
  entt::registry &Reg;
  std::shared_ptr<TextBox> TB;
};

} // namespace rogue::ui

#endif // #ifndef ROGUE_UI_BUFFS_H
