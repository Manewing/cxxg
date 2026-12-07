#include "Common.h"
#include <cxxg/Game.h>
#include <cxxg/Screen.h>

#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {

/// A game that only shows notifications
class NotifyGame : public cxxg::Game {
public:
  using cxxg::Game::Game;
  using cxxg::Game::MaxNotifications;
  using cxxg::Game::NotificationLifetime;
  bool handleInput(int) override { return false; }
};

/// A 10x3 screen and a game on it
class NotificationsTest : public ::testing::Test {
public:
  /// Shows the notifications on a cleared screen, returns its rows
  std::vector<std::string> show(bool Age) {
    Scr.clear();
    Game.handleShowNotifications(Age);
    std::vector<std::string> Rows;
    for (int Y = 0; Y < 3; Y++) {
      Rows.push_back(std::as_const(Scr)[Y].getBuffer());
    }
    return Rows;
  }

  std::stringstream Out;
  cxxg::Screen Scr{cxxg::types::Size{10, 3}, Out, false};
  NotifyGame Game{Scr};
};

using Rows = std::vector<std::string>;
const std::string Blank(10, ' ');

TEST_F(NotificationsTest, ByDefaultANotificationIsShownOnce) {
  Game.notify() << "hello";

  EXPECT_EQ(show(true), (Rows{Blank, Blank, "hello     "}));
  EXPECT_EQ(show(true), (Rows{Blank, Blank, Blank}));
}

TEST_F(NotificationsTest, ALifetimeKeepsANotificationForThatManyShowings) {
  Game.NotificationLifetime = 3;
  Game.notify() << "hello";

  for (int Showing = 1; Showing <= 3; ++Showing) {
    EXPECT_EQ(show(true), (Rows{Blank, Blank, "hello     "}))
        << "Showing " << Showing;
  }
  EXPECT_EQ(show(true), (Rows{Blank, Blank, Blank}));
}

TEST_F(NotificationsTest, ShowingWithoutAgingKeepsTheNotification) {
  Game.notify() << "hello";

  EXPECT_EQ(show(false), (Rows{Blank, Blank, "hello     "}));
  EXPECT_EQ(show(false), (Rows{Blank, Blank, "hello     "}));
  EXPECT_EQ(show(true), (Rows{Blank, Blank, "hello     "}));
  EXPECT_EQ(show(true), (Rows{Blank, Blank, Blank}));
}

TEST_F(NotificationsTest, EachNotificationAgesFromWhenItWasAdded) {
  Game.NotificationLifetime = 2;
  Game.notify() << "old";
  show(true);
  Game.notify() << "new";

  // Newer notifications show below older ones
  EXPECT_EQ(show(true), (Rows{Blank, "old       ", "new       "}));
  EXPECT_EQ(show(true), (Rows{Blank, Blank, "new       "}));
  EXPECT_EQ(show(true), (Rows{Blank, Blank, Blank}));
}

TEST_F(NotificationsTest, MaxNotificationsDropsTheOldest) {
  Game.MaxNotifications = 2;
  Game.NotificationLifetime = 5;
  Game.notify() << "one";
  Game.notify() << "two";
  Game.notify() << "three";

  EXPECT_EQ(show(true), (Rows{Blank, "two       ", "three     "}));
  EXPECT_EQ(show(true), (Rows{Blank, "two       ", "three     "}));
}

} // namespace
