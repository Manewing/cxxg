#include <cxxg/Utils.h>
#include <gtest/gtest.h>

#ifndef _WIN32

#include <fcntl.h>
#include <unistd.h>

namespace {

/// Redirects stdin to the given file for the lifetime of the object
class StdinRedirect {
public:
  explicit StdinRedirect(const char *Path) {
    SavedStdin = dup(STDIN_FILENO);
    int Fd = open(Path, O_RDONLY);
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

TEST(Utils, GetCharReturnsInvalidAtEndOfInput) {
  StdinRedirect Redirect("/dev/null");
  EXPECT_EQ(cxxg::utils::getChar(/*Blocking=*/true), cxxg::utils::KEY_INVALID);
  EXPECT_EQ(cxxg::utils::getChar(/*Blocking=*/false), cxxg::utils::KEY_INVALID);
}

} // namespace

#endif // #ifndef _WIN32
