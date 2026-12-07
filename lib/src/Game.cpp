#include <cxxg/Game.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cxxg/Utils.h>

namespace cxxg {

Game::Game(Screen &Scr)
    : Scr(Scr), GameRunning(true), RndEngine(utils::getTimeStamp()) {
  Scr.registerResizeHandler(
      [this](const auto &Scr) { handleResize(Scr.getSize()); });
}

Game::~Game() { utils::restoreBufferedInput(); }

void Game::initialize(bool BufferedInput, unsigned TDU) {
  // Make sure the terminal is restored when the program exits without
  // destroying the game, e.g. by calling exit() from a signal handler.
  static const int AtExitRegistered = std::atexit(utils::restoreBufferedInput);
  (void)AtExitRegistered;

  // switch input if requested input type buffered/un-buffered does not match
  // the current one
  if (BufferedInput != utils::hasBufferedInput()) {
    utils::switchBufferedInput();
  }

  TickDelayUs = TDU;
}

void Game::run(bool Blocking) {
  while (GameRunning) {
    int Char = cxxg::utils::getChar(Blocking);
    if (handleInput(Char)) {
      handleDraw();
    }

    if (TickDelayUs) {
      cxxg::utils::sleep(TickDelayUs);
    }
  }
}

void Game::handleDraw() {
  handleShowNotifications(true);
  Scr.update();
  Scr.clear();
}

void Game::handleShowNotifications(bool AgeNotifications) {
  if (MaxNotifications && Notifications.size() > *MaxNotifications) {
    Notifications.erase(Notifications.begin(),
                        Notifications.end() - *MaxNotifications);
  }
  for (size_t L = 0; L < Notifications.size(); L++) {
    // get position for warning
    auto Y = Scr.getSize().Y - Notifications.size() + L;

    // print warning
    Scr[Y] = Notifications.at(L).Text;
  }
  if (!AgeNotifications) {
    return;
  }
  for (auto &N : Notifications) {
    N.ShowingsLeft -= N.ShowingsLeft > 0 ? 1 : 0;
  }
  Notifications.erase(
      std::remove_if(Notifications.begin(), Notifications.end(),
                     [](const Notification &N) { return N.ShowingsLeft == 0; }),
      Notifications.end());
}

void Game::handleExit() {
  // set input back to buffered input
  utils::restoreBufferedInput();
}

RowAccessor Game::notify() {
  Notifications.push_back({Row(Scr.getSize().X), NotificationLifetime});
  return Notifications.back().Text[0];
}

RowAccessor Game::info() {
  return std::move(notify() << ::cxxg::types::Color::NONE << "INFO: ");
}

RowAccessor Game::warn() {
  return std::move(notify() << ::cxxg::types::Color::YELLOW << "WARNING: ");
}

RowAccessor Game::error() {
  return std::move(notify() << ::cxxg::types::Color::RED << "ERROR: ");
}

void Game::checkSize(types::Size GameSize) const {
  // get screen size
  auto const Size = Scr.getSize();

  // check that screen size is sufficient
  if (Size.X < GameSize.X || Size.Y < GameSize.Y) {
    ::std::stringstream SS;
    SS << "Screen size { " << Size.X << ", " << Size.Y << " } is to small for {"
       << GameSize.X << ", " << GameSize.Y << "}";
    throw ::std::out_of_range(SS.str());
  }
}

types::Size Game::getOffset(types::Size GameSize) const {
  // get screen size and check game size
  auto const Size = Scr.getSize();
  checkSize(GameSize);
  return {(Size.X - GameSize.X) / 2, (Size.Y - GameSize.Y) / 2};
}

void Game::setRandomSeed(size_t Seed) {
  RndEngine = ::std::default_random_engine(Seed);
}

void Game::handleResize(types::Size) { handleDraw(); }

} // namespace cxxg
