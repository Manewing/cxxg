#include <cxxg/Utils.h>
#include <signal.h>
#define WIN32_LEAN_AND_MEAN
#define VC_EXTRALEAN
#include <windows.h>

namespace cxxg::utils {

namespace {

bool BufferedInputEnabled = true;
DWORD ConsoleModeOld = 0;
::std::function<void()> SigintHandler;
::std::function<void(cxxg::types::Size)> WindowResizeHandler;

void handleSigint(int) { SigintHandler(); }

int getCharNonBlocking() {
  INPUT_RECORD InputRecord = {0};
  DWORD NumRead = 0;

  int Char = KEY_INVALID;
  auto Handle = GetStdHandle(STD_INPUT_HANDLE);
  if (Handle == INVALID_HANDLE_VALUE) {
    return KEY_INVALID;
  }

  if (GetNumberOfConsoleInputEvents(Handle, &NumRead) == FALSE ||
      NumRead == 0) {
    return KEY_INVALID;
  }

  if (ReadConsoleInput(Handle, &InputRecord, 1, &NumRead) == FALSE) {
    return KEY_INVALID;
  }

  if (InputRecord.EventType == WINDOW_BUFFER_SIZE_EVENT &&
      WindowResizeHandler) {
    auto Size = ::cxxg::utils::getTerminalSize();
    WindowResizeHandler(Size);
    return KEY_INVALID;
  }

  if (InputRecord.EventType != KEY_EVENT ||
      InputRecord.Event.KeyEvent.bKeyDown == FALSE) {
    return KEY_INVALID;
  }

  if (InputRecord.Event.KeyEvent.wVirtualKeyCode == VK_ESCAPE) {
    return KEY_ESC;
  }
  if (InputRecord.Event.KeyEvent.wVirtualKeyCode == VK_UP) {
    return KEY_UP;
  }
  if (InputRecord.Event.KeyEvent.wVirtualKeyCode == VK_DOWN) {
    return KEY_DOWN;
  }
  if (InputRecord.Event.KeyEvent.wVirtualKeyCode == VK_LEFT) {
    return KEY_LEFT;
  }
  if (InputRecord.Event.KeyEvent.wVirtualKeyCode == VK_RIGHT) {
    return KEY_RIGHT;
  }
  if (InputRecord.Event.KeyEvent.wVirtualKeyCode == VK_DELETE) {
    return KEY_DEL_C;
  }
  if (InputRecord.Event.KeyEvent.wVirtualKeyCode == VK_RETURN) {
    return KEY_ENTER;
  }
  if (InputRecord.Event.KeyEvent.wVirtualKeyCode == VK_BACK) {
    return KEY_DEL;
  }

  if (InputRecord.Event.KeyEvent.uChar.AsciiChar == 0) {
    return KEY_INVALID;
  }
  return InputRecord.Event.KeyEvent.uChar.AsciiChar;
}

int getCharBlocking() {
  // Wait for input
  if (WaitForSingleObject(GetStdHandle(STD_INPUT_HANDLE), INFINITE) !=
      WAIT_OBJECT_0) {
    return KEY_INVALID;
  }
  int Char = getCharNonBlocking();
  while (Char == KEY_INVALID) {
    Char = getCharNonBlocking();
  }
  return Char;
}

} // namespace

void setupTerminal() {
  auto Handle = GetStdHandle(STD_OUTPUT_HANDLE);
  DWORD Mode = 0;
  GetConsoleMode(Handle, &Mode);
  Mode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
  SetConsoleMode(Handle, Mode);
}

void registerSigintHandler(::std::function<void()> const &Handler) {
  SigintHandler = Handler;
  signal(SIGINT, handleSigint);
}

void registerWindowResizeHandler(
    const ::std::function<void(cxxg::types::Size)> &Handler) {
  WindowResizeHandler = Handler;
}

bool handlePendingSignals() {
  // The handlers are executed directly when the event occurs
  return false;
}

int getChar(bool Blocking) {
  if (Blocking) {
    return getCharBlocking();
  }
  return getCharNonBlocking();
}

void clearStdin() {
  while (getchar() != EOF) {
  }
}

bool hasBufferedInput() { return BufferedInputEnabled; }

void switchBufferedInput() {
  auto Handle = GetStdHandle(STD_INPUT_HANDLE);
  if (BufferedInputEnabled) {
    // Keep the original console mode untouched, it is restored when switching
    // back to buffered input
    BufferedInputEnabled = false;
    GetConsoleMode(Handle, &ConsoleModeOld);
    const DWORD ConsoleModeNew =
        ConsoleModeOld & ~(ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT);
    SetConsoleMode(Handle, ConsoleModeNew);
  } else {
    BufferedInputEnabled = true;
    SetConsoleMode(Handle, ConsoleModeOld);
  }
}

std::filesystem::path getHomeDir() {
  if (const char *HomeDir = getenv("USERPROFILE")) {
    return HomeDir;
  }
  return "";
}

void sleep(size_t MicroSeconds) { Sleep(MicroSeconds / 1000); }

cxxg::types::Size getTerminalSize() {
  CONSOLE_SCREEN_BUFFER_INFO CSBI;
  GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &CSBI);
  return {static_cast<cxxg::types::Size::ValueType>(CSBI.srWindow.Right -
                                                    CSBI.srWindow.Left + 1),
          static_cast<cxxg::types::Size::ValueType>(CSBI.srWindow.Bottom -
                                                    CSBI.srWindow.Top + 1)};
}

} // namespace cxxg::utils
