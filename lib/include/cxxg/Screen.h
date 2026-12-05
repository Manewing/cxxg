#ifndef CXXG_SCREEN_H
#define CXXG_SCREEN_H

#include <cxxg/Row.h>
#include <cxxg/Types.h>
#include <functional>
#include <iostream>
#include <string>
#include <vector>

namespace cxxg {

class Screen {
public:
  /// String for moving the cursor to the top left corner of the terminal. The
  /// screen is not cleared, update() overwrites every row.
  static auto constexpr CursorHomeStr = "\033[1;1H";

  /// String for turning off cursor in terminal
  static auto constexpr HideCursorStr = "\033[?25l";

  /// String for turning on cursor in terminal
  static auto constexpr ShowCursorStr = "\033[?25h";

public:
  /// Returns the current terminal size
  /// @return The current terminal size in columns and rows
  static types::Size getTerminalSize();

public:
  /// Constructs new screen with given size and output stream
  /// @param[in] Size - Size of the screen in rows and columns
  /// @param[in] Out  - Output stream (default = ::std::cout)
  /// @param[in] SetupTerminal - If true, sets up the terminal (default = true)
  Screen(types::Size Size, ::std::ostream &Out = ::std::cout,
         bool SetupTerminal = true);

  /// Removes the handler for terminal resizes if this screen registered it
  ~Screen();

  // The terminal resize handler refers to this object
  Screen(const Screen &) = delete;
  Screen &operator=(const Screen &) = delete;

  /// Resets the screen to the new size
  /// @param[in] Size - New size of the screen
  void resize(types::Size Size);

  /// Returns the size of the screen
  inline types::Size getSize() const { return Size; }

  /// Returns the given row based on the Y-position
  /// @param[in] Y - The column/Y-position
  Row &operator[](int Y);

  /// Returns the given row based on the Y-position
  /// @param[in] Y - The column/Y-position
  Row const &operator[](int Y) const;

  /// Returns a row accessor based on the given position
  /// @param[in] Pos - Position to get the row accessor for
  inline RowAccessor operator[](types::Position const Pos) {
    return operator[](Pos.Y)[Pos.X];
  }

  /// Sets the color for the rectangle defined by Top and Bottom to the given
  /// color. Note that the rows [Top.Y, Bottom.Y] include the bottom row, while
  /// the columns [Top.X, Bottom.X) exclude the bottom column, see
  /// Row::setColor.
  /// @param[in] Top    - Top left corner of the rectangle (included)
  /// @param[in] Bottom - Bottom right corner of the rectangle (row included,
  ///                     column excluded)
  /// @param[in] Cl     - Color to set
  void setColor(types::Position Top, types::Position Bottom,
                types::TermColor Cl);

  /// Updates the screen by writing buffer to output stream
  void update() const;

  /// Clears internal buffers. Note for emptying the screen an update
  /// needs to follow.
  void clear();

  /// Register a handler for screen resize events
  /// @param[in] Handler - Handler to register
  void
  registerResizeHandler(::std::function<void(const Screen &)> const &Handler);

private:
  /// The output stream to write to
  ::std::ostream &Out;

  /// Rows of the screen
  ::std::vector<Row> Rows;

  /// Dummy row for out of range accesses
  Row DummyRow;

  /// The screen size
  types::Size Size;

  /// Handler for screen resize events
  ::std::function<void(const Screen &)> ResizeHandler;

  /// True if this screen is resized together with the terminal
  bool HandlesTerminalResize = false;
};

} // namespace cxxg

#endif // #ifndef CXXG_SCREEN_H
