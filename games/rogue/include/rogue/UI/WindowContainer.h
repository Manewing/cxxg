#ifndef ROGUE_UI_WINDOW_CONTAINER_H
#define ROGUE_UI_WINDOW_CONTAINER_H

#include <memory>
#include <optional>
#include <rogue/UI/Decorator.h>
#include <rogue/UI/Widget.h>
#include <vector>

namespace rogue::ui {

class WindowContainer : public Widget {
public:
  struct WindowInfo {
    cxxg::types::Position Pos{};
    cxxg::types::Size Size{};
    std::size_t Area = 0;
    Widget *Wdw = nullptr;

    static std::optional<WindowInfo> getWindowInfo(Widget *Wdw);
  };

public:
  static constexpr auto ActiveColor = cxxg::types::RgbColor{90, 130, 175};

public:
  WindowContainer(cxxg::types::Position Pos, cxxg::types::Size Size);

  void setSize(cxxg::types::Size Size);

  bool handleInput(int Char) override;
  std::string getInteractMsg() const override;
  void update() override;
  void draw(cxxg::Screen &Scr) const override;

  bool hasActiveWindow() const;

  template <typename T> T *getWindowOfType() const {
    for (const auto &Wdw : Windows) {
      if (auto *TWdw = dynamic_cast<T *>(Wdw.get())) {
        return TWdw;
      }
    }
    return nullptr;
  }

  template <typename T> bool hasWindowOfType() const {
    return getWindowOfType<T>() != nullptr;
  }

  Widget &getActiveWindow();

  const Widget &getActiveWindow() const;

  std::shared_ptr<Widget> &getActiveWindowPtr();

  /// @brief Closes the active window if there is one. A window closed while
  /// the container handles a key is gone from the container at once, but
  /// lives until the key is handled: a window may close itself, or all
  /// windows, from its own code, e.g. a dialog's callback.
  /// @return True if there is still is a window left, otherwise false
  bool closeWindow(std::size_t Idx);
  bool closeWindow(Widget *Wdw);
  bool closeActiveWindow();

  Widget &addWindow(std::shared_ptr<Widget> Window);

  template <typename T, typename... Args> Widget &addWindow(Args &&...Arg) {
    return addWindow(std::make_shared<T>(Arg...));
  }

  void selectWindow(std::size_t Idx);
  void selectNextWindow();
  void selectPrevWindow();

  void centerWindow(Widget &Wdw);
  void centerSingleWindow();
  void autoLayoutWindows();
  void autoLayoutWindows(cxxg::types::Position StartPos,
                         cxxg::types::Size Size);

protected:
  /// Handles \p Char, called by handleInput() while it keeps closed windows
  bool handleKey(int Char);

  bool exitMoveActiveWindow();
  bool enterMoveActiveWindow();
  void switchMoveActiveWindow(bool IsMoving);

private:
  cxxg::types::Size Size;
  std::size_t FocusIdx = 0;
  std::size_t PrevFocusIdx = 0;
  std::shared_ptr<MoveDecorator> MoveDeco = nullptr;
  std::vector<std::shared_ptr<Widget>> Windows;

  /// Nesting depth of handleInput(), windows closed above 0 are kept
  unsigned InputDepth = 0;
  /// Windows closed while handling a key, released once it is handled
  std::vector<std::shared_ptr<Widget>> ClosedWhileHandling;
};

} // namespace rogue::ui

#endif // #ifndef ROGUE_UI_WINDOW_CONTAINER_H
