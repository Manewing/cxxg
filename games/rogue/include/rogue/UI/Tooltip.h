#ifndef ROGUE_UI_ITEM_TOOLTIP_H
#define ROGUE_UI_ITEM_TOOLTIP_H

#include <rogue/Item.h>
#include <rogue/UI/Decorator.h>
#include <rogue/UI/Widget.h>

namespace rogue::ui {
class Frame;
} // namespace rogue::ui

namespace rogue::ui {

class Tooltip : public Decorator {
public:
  Tooltip(cxxg::types::Position Pos, cxxg::types::Size Size, std::string Text,
          std::string Header = "");
  bool handleInput(int Char) override;
};

class YesNoDialog : public BaseRectDecorator {
public:
  YesNoDialog(cxxg::types::Position Pos, cxxg::types::Size Size,
              std::string Text, const std::function<void(bool)> &Cb);
  bool handleInput(int Char) override;

  /// Replaces the title "Confirm", e.g. with the name of the item asked about
  void setHeader(std::string Header, cxxg::types::TermColor Color);

  void setPos(cxxg::types::Position P) override;
  void draw(cxxg::Screen &Scr) const override;

private:
  std::shared_ptr<Widget> TB;
  std::shared_ptr<Frame> Frm;
};

class ItemTooltip : public Tooltip {
public:
  ItemTooltip(cxxg::types::Position Pos, cxxg::types::Size Size, const Item &It,
              bool Equipped);
};

} // namespace rogue::ui

#endif // #define ROGUE_UI_ITEM_TOOLTIP_H
