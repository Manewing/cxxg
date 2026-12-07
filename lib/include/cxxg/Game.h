#ifndef CXXG_GAME_H
#define CXXG_GAME_H

#include <cxxg/Screen.h>

#include <memory>
#include <optional>
#include <random>
#include <string>
#include <vector>

namespace cxxg {

/// Base class for console games, provides game loop, screen to draw, a random
/// number engine and messaging to user.
class Game {
public:
  /// Creates new game instance, uses current terminal size for screen size,
  /// and initilizes random engine with current time stamp. The Flag
  // 'GameRunning' is set to true.
  explicit Game(Screen &Scr);

  /// Restores the terminal input to its original state.
  virtual ~Game();

  /// Initializes environment and configures the input type to the requested
  /// one.
  /// @param[in] BufferedInput - If to use buffered input, i.e. a '\n' needs
  ///   to follow after input, otherwise uses un-buffered.
  virtual void initialize(bool BufferedInput = false, unsigned TickDelayUs = 0);

  /// Game loop, while flag 'GameRunning' is true calls 'handleInput'
  /// and 'handleDraw' continuously.
  virtual void run(bool Blocking = true);

  /// Callback for handling new character input, called from game loop.
  /// @param[in] Char - The new character input
  /// @return Returns true if game needs to draw
  virtual bool handleInput(int Char) = 0;

  /// Callback for handling drawing to the game screen, called from game loop.
  virtual void handleDraw();

  /// Shows the notifications at the bottom of the screen, called from the
  /// game loop.
  /// @param[in] AgeNotifications - If true, each notification ages by one
  ///   showing; those that reach the end of their lifetime are removed after
  ///   this showing, see NotificationLifetime
  virtual void handleShowNotifications(bool AgeNotifications);

  /// Handles game exit, restores environment to its original state. The
  /// terminal input is also restored when the game is destroyed or the program
  /// exits, so this does not need to be called on every exit path.
  virtual void handleExit();

  /// Creates a notification and returns a writable accessor to it.
  RowAccessor notify();

  /// Creates an info notification and returns a writable accessor to it.
  /// Format: INFO: <message>
  RowAccessor info();

  /// Creates a warning notification and returns a writable accessor to it.
  /// Format: WARNING: <message>
  RowAccessor warn();

  /// Creates a error notification and returns a writable accessor to it.
  /// Format: ERROR: <message>
  RowAccessor error();

  /// Checks if the screen size is sufficient for the required game size.
  /// @param[in] GameSize - The required game size to check the screen size for
  /// @throws ::std::out_of_range if screen size is insufficient
  /// TODO rename to assertSize and make add function checkSize return bool
  void checkSize(types::Size GameSize) const;

  /// Calculates the offset into the game screen for the required game size
  /// such that the game is positioned central.
  /// @param[in] GameSize - The game size to get the offset for
  /// @throws ::std::out_of_range if screen size is insufficient for game size
  types::Size getOffset(types::Size GameSize) const;

  /// Sets the seed for the random number generator
  /// @param[in] Seed - The seed to set
  void setRandomSeed(size_t Seed);

protected:
  /// Callback for handling resize events of the screen
  virtual void handleResize(types::Size GameSize);

protected:
  /// Screen on which the game will be displayed
  Screen &Scr;

  /// Flag for game loop determining whether the game is running
  bool GameRunning = false;

  unsigned TickDelayUs = 0;

  /// Maximum number of notifications to display, before cutting off (default:
  /// no limit)
  std::optional<std::size_t> MaxNotifications;

  /// Number of aging showings a new notification stays for (default: 1, it is
  /// removed after the first showing that ages it)
  std::size_t NotificationLifetime = 1;

  /// Random engine for generating random numbers in games
  ::std::default_random_engine RndEngine;

private:
  struct Notification {
    Row Text;
    /// Aging showings left before the notification is removed
    std::size_t ShowingsLeft;
  };

  /// Buffer for warnings to display
  ::std::vector<Notification> Notifications;
};

} // namespace cxxg

#endif // #ifndef CXXG_GAME_H
