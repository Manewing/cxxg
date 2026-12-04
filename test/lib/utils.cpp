#include <cxxg/Utils.h>
#include <gtest/gtest.h>

TEST(Utils, GetCharTxt) {
  using namespace cxxg::utils;
  EXPECT_EQ(getCharTxt('a'), "'a'");
  EXPECT_EQ(getCharTxt(' '), "SPACE");
  EXPECT_EQ(getCharTxt(KEY_DEL), "KEY_DEL");
  EXPECT_EQ(getCharTxt(KEY_DEL_C), "KEY_DEL_C");
  EXPECT_EQ(getCharTxt(2000), "???");
}

#ifndef _WIN32

#include <atomic>
#include <chrono>
#include <csignal>
#include <fcntl.h>
#include <pthread.h>
#include <thread>
#include <unistd.h>

namespace {

/// Redirects stdin to the given file for the lifetime of the object
class StdinRedirect {
public:
  explicit StdinRedirect(const char *Path)
      : StdinRedirect(open(Path, O_RDONLY)) {}

  explicit StdinRedirect(int Fd) {
    SavedStdin = dup(STDIN_FILENO);
    dup2(Fd, STDIN_FILENO);
    close(Fd);
  }

  ~StdinRedirect() {
    dup2(SavedStdin, STDIN_FILENO);
    close(SavedStdin);
  }

private:
  int SavedStdin = -1;
};

/// Resets the signal handlers registered by a test when it ends
struct SignalHandlerReset {
  ~SignalHandlerReset() {
    cxxg::utils::registerSigintHandler({});
    cxxg::utils::registerWindowResizeHandler({});
    signal(SIGINT, SIG_DFL);
    signal(SIGWINCH, SIG_DFL);
  }
};

TEST(Utils, GetTerminalSizeFallsBackToDefaultWithoutTerminal) {
  // Redirect stdout to a file, which has no terminal size
  int SavedStdout = dup(STDOUT_FILENO);
  int Fd = open("/dev/null", O_WRONLY);
  ASSERT_GE(Fd, 0);
  dup2(Fd, STDOUT_FILENO);
  close(Fd);

  auto Size = cxxg::utils::getTerminalSize();

  dup2(SavedStdout, STDOUT_FILENO);
  close(SavedStdout);

  EXPECT_EQ(Size, (cxxg::types::Size{80, 24}));
}

TEST(Utils, GetCharReturnsInvalidAtEndOfInput) {
  StdinRedirect Redirect("/dev/null");
  EXPECT_EQ(cxxg::utils::getChar(/*Blocking=*/true), cxxg::utils::KEY_INVALID);
  EXPECT_EQ(cxxg::utils::getChar(/*Blocking=*/false), cxxg::utils::KEY_INVALID);
}

TEST(Utils, SignalHandlersAreDeferred) {
  SignalHandlerReset Reset;
  int SigintCount = 0;
  int ResizeCount = 0;
  cxxg::utils::registerSigintHandler([&SigintCount]() { SigintCount++; });
  cxxg::utils::registerWindowResizeHandler(
      [&ResizeCount](cxxg::types::Size) { ResizeCount++; });

  // Handlers must not be executed in the signal context
  raise(SIGINT);
  raise(SIGWINCH);
  EXPECT_EQ(SigintCount, 0);
  EXPECT_EQ(ResizeCount, 0);

  EXPECT_TRUE(cxxg::utils::handlePendingSignals());
  EXPECT_EQ(SigintCount, 1);
  EXPECT_EQ(ResizeCount, 1);

  // Nothing pending anymore
  EXPECT_FALSE(cxxg::utils::handlePendingSignals());
  EXPECT_EQ(SigintCount, 1);
  EXPECT_EQ(ResizeCount, 1);
}

TEST(Utils, SignalInterruptsBlockingGetChar) {
  SignalHandlerReset Reset;
  int PipeFds[2] = {-1, -1};
  ASSERT_EQ(pipe(PipeFds), 0);
  StdinRedirect Redirect(PipeFds[0]);

  std::atomic<bool> KeyWritten = false;
  bool HandledBeforeKey = false;
  cxxg::utils::registerSigintHandler(
      [&]() { HandledBeforeKey = !KeyWritten.load(); });

  // Interrupt the main thread while it waits for input, then send a key
  auto MainThread = pthread_self();
  std::thread Helper([&]() {
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    pthread_kill(MainThread, SIGINT);
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    KeyWritten = true;
    const char Key = 'x';
    EXPECT_EQ(write(PipeFds[1], &Key, 1), 1);
  });

  // The handler runs while waiting, the wait continues until the key arrives
  EXPECT_EQ(cxxg::utils::getChar(/*Blocking=*/true), 'x');
  EXPECT_TRUE(HandledBeforeKey);

  Helper.join();
  close(PipeFds[1]);
}

} // namespace

#endif // #ifndef _WIN32
