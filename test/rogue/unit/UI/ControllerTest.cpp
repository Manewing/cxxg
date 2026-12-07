#include <cxxg/Screen.h>
#include <gtest/gtest.h>
#include <optional>
#include <rogue/UI/Controller.h>
#include <rogue/UI/Decorator.h>
#include <rogue/UI/Widget.h>
#include <sstream>

namespace {

class CountingWindow : public rogue::ui::BaseRect {
public:
  CountingWindow() : BaseRect({1, 2}, {10, 5}) {}
  void update() override { Updates++; }
  unsigned Updates = 0;
};

class ControllerTest : public ::testing::Test {
public:
  std::stringstream Out;
  cxxg::Screen Scr{cxxg::types::Size{80, 24}, Out, false};
  rogue::ui::Controller Ctrl{Scr};
};

TEST_F(ControllerTest, UpdateReachesEveryWindow) {
  auto Plain = std::make_shared<CountingWindow>();
  auto Decorated = std::make_shared<CountingWindow>();
  Ctrl.addWindow(Plain);
  Ctrl.addWindow(std::make_shared<rogue::ui::MoveDecorator>(Decorated));

  Ctrl.update();
  EXPECT_EQ(Plain->Updates, 1);
  EXPECT_EQ(Decorated->Updates, 1)
      << "Expect decorators to forward the update to the window";
}

TEST_F(ControllerTest, DrawUpdatesTheWindowsFirst) {
  auto Window = std::make_shared<CountingWindow>();
  Ctrl.addWindow(Window);

  const rogue::ui::Controller::PlayerInfo PI{10, 10, 5, 5, "", {}};
  Ctrl.draw(0, PI, std::nullopt);
  EXPECT_EQ(Window->Updates, 1);
}

/// Closes every window when it handles a key, as a dialog whose answer
/// switches the level does. Reports through references to the test's own
/// variables, so it touches none of its members after closing.
class ClosingWindow : public rogue::ui::BaseRect {
public:
  ClosingWindow(rogue::ui::Controller &Ctrl, bool &Destroyed,
                std::optional<bool> &DestroyedWhileHandling,
                std::optional<bool> &OpenAfterClosing)
      : BaseRect({1, 2}, {10, 5}), Ctrl(Ctrl), Destroyed(Destroyed),
        DestroyedWhileHandling(DestroyedWhileHandling),
        OpenAfterClosing(OpenAfterClosing) {}
  ~ClosingWindow() override { Destroyed = true; }

  bool handleInput(int) override {
    auto &C = Ctrl;
    auto &D = Destroyed;
    auto &DWH = DestroyedWhileHandling;
    auto &OAC = OpenAfterClosing;
    C.closeAll();
    DWH = D;
    OAC = C.isUIActive();
    return true;
  }

private:
  rogue::ui::Controller &Ctrl;
  bool &Destroyed;
  std::optional<bool> &DestroyedWhileHandling;
  std::optional<bool> &OpenAfterClosing;
};

TEST_F(ControllerTest, WindowClosedWhileHandlingAKeyLivesUntilTheKeyIsHandled) {
  bool Destroyed = false;
  std::optional<bool> DestroyedWhileHandling;
  std::optional<bool> OpenAfterClosing;
  Ctrl.addWindow(std::make_shared<ClosingWindow>(
      Ctrl, Destroyed, DestroyedWhileHandling, OpenAfterClosing));

  Ctrl.handleInput('x');

  EXPECT_EQ(OpenAfterClosing, false)
      << "Expect the window to be closed as soon as it closes all windows";
  EXPECT_EQ(DestroyedWhileHandling, false)
      << "Expect the window to live while its own code still runs";
  EXPECT_TRUE(Destroyed) << "Expect the window gone once the key is handled";
  EXPECT_FALSE(Ctrl.isUIActive());
}

} // namespace
