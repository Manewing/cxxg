#include <cxxg/Utils.h>

#include <cerrno>
#include <chrono>
#include <csignal>
#include <fcntl.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <termios.h>
#include <unistd.h>

namespace cxxg::utils {

namespace {

bool BufferedInputEnabled = true;
termios TermAttrOld;

::std::function<void()> SigintHandler;
::std::function<void(cxxg::types::Size)> WindowResizeHandler;

// Signals that were received, but not yet processed by handlePendingSignals()
volatile std::sig_atomic_t SigintPending = 0;
volatile std::sig_atomic_t WindowResizePending = 0;

// The signal handlers only record the signal. The registered handlers access
// the game state, draw to the screen and allocate memory, none of which is
// allowed in a signal context. They are executed by handlePendingSignals().
void handleSigint(int) {
  if (SigintPending) {
    // Second interrupt before the first one was processed, the program does not
    // read any input. Restore the terminal and force the exit.
    if (!BufferedInputEnabled) {
      tcsetattr(STDIN_FILENO, TCSANOW, &TermAttrOld);
    }
    _exit(130);
  }
  SigintPending = 1;
}

void handleWindowResize(int) { WindowResizePending = 1; }

void installSignalHandler(int Signal, void (*Handler)(int)) {
  struct sigaction Action = {};
  Action.sa_handler = Handler;
  sigemptyset(&Action.sa_mask);
  // Restart interrupted system calls, e.g. writing to the terminal. Waiting
  // for input with select() is always interrupted.
  Action.sa_flags = SA_RESTART;
  sigaction(Signal, &Action, nullptr);
}

/// Waits until input is available on stdin. Signals interrupt the wait in order
/// to execute their handlers.
void waitForInput() {
  for (;;) {
    fd_set ReadFds;
    FD_ZERO(&ReadFds);
    FD_SET(STDIN_FILENO, &ReadFds);
    if (select(STDIN_FILENO + 1, &ReadFds, nullptr, nullptr, nullptr) >= 0 ||
        errno != EINTR) {
      return;
    }
    handlePendingSignals();
  }
}

bool setStdinBlocking(bool Enabled) {
  int Flags = fcntl(STDIN_FILENO, F_GETFL, 0);
  if (Enabled) {
    Flags &= ~O_NONBLOCK;
    return fcntl(STDIN_FILENO, F_SETFL, Flags) == 0;
  } else {
    Flags |= O_NONBLOCK;
    return fcntl(STDIN_FILENO, F_SETFL, Flags) == 0;
  }
}

int readChar() {
  unsigned char Char = 0;
  // read() returns 0 at the end of the input and -1 on errors or if no input
  // is available in non-blocking mode, in all cases no character was read
  if (read(STDIN_FILENO, &Char, sizeof(Char)) <= 0) {
    return KEY_INVALID;
  }
  return Char;
}

// up - "\033[A"
// down - "\033[B"
// left - "\033[D"
// right - "\033[C"
int decodeEscape(int CharA, int CharB) {
  if (CharA != static_cast<int>('[')) {
    return KEY_ESC;
  }
  switch (CharB) {
  case 'A':
    return KEY_UP;
  case 'B':
    return KEY_DOWN;
  case 'D':
    return KEY_LEFT;
  case 'C':
    return KEY_RIGHT;
  case '3':
    readChar();
    return KEY_DEL_C;
  default:
    return CharB;
  }
  return KEY_INVALID;
}

int getCharNonBlockHandleEscape() {
  int Char = readChar();
  if (Char != KEY_ESC) {
    return Char;
  }
  int CharA = readChar();
  int CharB = readChar();
  return decodeEscape(CharA, CharB);
}

int getCharBlockHandleEscape() {
  int Char = readChar();
  if (Char != KEY_ESC) {
    return Char;
  }
  setStdinBlocking(false);
  int CharA = readChar();
  int CharB = readChar();
  setStdinBlocking(true);
  return decodeEscape(CharA, CharB);
}

} // namespace

void setupTerminal() {
  if (isatty(STDIN_FILENO) == 0 || isatty(STDOUT_FILENO) == 0) {
    THROW_CXXG_ERROR("Start this program from a terminal");
  }
}

void registerSigintHandler(::std::function<void()> const &Handler) {
  SigintHandler = Handler;
  installSignalHandler(SIGINT, handleSigint);
}

void registerWindowResizeHandler(
    ::std::function<void(cxxg::types::Size)> const &Handler) {
  WindowResizeHandler = Handler;
  installSignalHandler(SIGWINCH, handleWindowResize);
}

bool handlePendingSignals() {
  bool Handled = false;
  if (WindowResizePending) {
    WindowResizePending = 0;
    if (WindowResizeHandler) {
      WindowResizeHandler(getTerminalSize());
    }
    Handled = true;
  }
  if (SigintPending) {
    SigintPending = 0;
    if (SigintHandler) {
      SigintHandler();
    }
    Handled = true;
  }
  return Handled;
}

int getChar(bool Blocking) {
  handlePendingSignals();
  if (Blocking) {
    waitForInput();
    return getCharBlockHandleEscape();
  }
  setStdinBlocking(false);
  int Char = getCharNonBlockHandleEscape();
  clearStdin();
  setStdinBlocking(true);
  return Char;
}

void clearStdin() {
  while (getchar() != EOF) {
  }
}

bool hasBufferedInput() {
  // TODO this should not be a flag, this should be read from the
  // attributes
  return BufferedInputEnabled;
}

void switchBufferedInput() {
  if (BufferedInputEnabled) {
    // disable buffered input
    TermAttrOld = termios{};
    tcgetattr(STDIN_FILENO, &TermAttrOld);
    auto TermAttrNew = TermAttrOld;
    TermAttrNew.c_lflag &= (~ICANON & ~ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &TermAttrNew);
    BufferedInputEnabled = false;
  } else {
    tcsetattr(STDIN_FILENO, TCSANOW, &TermAttrOld);
    BufferedInputEnabled = true;
  }
}

std::filesystem::path getHomeDir() {
  if (auto HomeDir = getenv("HOME")) {
    return HomeDir;
  }
  return "";
}

void sleep(size_t MicroSeconds) { usleep(MicroSeconds); }

cxxg::types::Size getTerminalSize() {
  // Fall back to a default size if stdout is not a terminal
  winsize Ws = {};
  if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &Ws) != 0 || !Ws.ws_col || !Ws.ws_row) {
    return {80, 24};
  }
  return {Ws.ws_col, Ws.ws_row};
}

} // namespace cxxg::utils
