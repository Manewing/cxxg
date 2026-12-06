#ifndef ROGUE_UI_WIDGET_H
#define ROGUE_UI_WIDGET_H

#include <cxxg/Types.h>
#include <string_view>

namespace cxxg {
class Screen;
}

namespace rogue::ui {

class Widget {
public:
  explicit Widget(cxxg::types::Position Pos) : Pos(Pos) {}
  virtual ~Widget() = default;

  cxxg::types::Position getPos() const { return Pos; }
  virtual void setPos(cxxg::types::Position P) { Pos = P; }

  virtual bool handleInput(int Char) = 0;

  /// Returns true if the widget handles \p Char itself, before the window
  /// container uses it, e.g. the key to select the next window
  virtual bool capturesKey(int Char) const {
    (void)Char;
    return false;
  }

  virtual std::string getInteractMsg() const = 0;

  /// Brings the widget in step with the game before it is drawn, e.g. rebuilds
  /// a list from an inventory that changed in another window. The controller
  /// updates all windows before drawing them, so draw() and the key handling
  /// work on the state the player sees.
  virtual void update() {}

  /// Draws the widget as prepared by update(), without changing it
  virtual void draw(cxxg::Screen &Scr) const = 0;

protected:
  cxxg::types::Position Pos;
};

class BaseRect : public Widget {
public:
  BaseRect(cxxg::types::Position Pos, cxxg::types::Size Size);

  cxxg::types::Size getSize() const { return Size; }
  virtual void setSize(cxxg::types::Size S) { Size = S; }

  bool handleInput(int) override { return false; }

  std::string getInteractMsg() const override { return ""; }

  void draw(cxxg::Screen &Scr) const override;

protected:
  cxxg::types::Size Size;
};

} // namespace rogue::ui

#endif // #ifndef ROGUE_UI_WIDGET_H
