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

} // namespace
