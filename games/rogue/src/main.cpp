#include <ctime>
#include <cxxg/Screen.h>
#include <cxxg/Utils.h>
#include <filesystem>
#include <iostream>
#include <limits>
#include <optional>
#include <rogue/Game.h>
#include <rogue/GameConfig.h>
#include <stdexcept>
#include <string>
#include <string_view>

#ifndef WIN32

#include <execinfo.h>
#include <signal.h>
#include <unistd.h>

void handler(int) {
  void *StackFrames[40];
  size_t NumFrames = 0;
  std::cerr << "SEGFAULT" << std::endl;
  NumFrames = backtrace(StackFrames, 40);
  backtrace_symbols_fd(StackFrames, NumFrames, STDERR_FILENO);
  exit(139);
}

void setup_main() { signal(SIGSEGV, handler); }

#else

void setup_main() {}

#endif

int run_game(cxxg::Screen &Scr, const rogue::GameConfig &Cfg) {
  rogue::Game GameInstance(Scr, Cfg);
  try {
    GameInstance.initialize();
    GameInstance.run();
  } catch (std::exception const &E) {
    std::cerr << "ERROR: Running game:" << E.what() << std::endl;
    return 1;
  }
  return 0;
}

struct Options {
  /// Show the usage and exit
  bool ShowHelp = false;

  /// Path to the game configuration, empty for the installed default
  std::filesystem::path CfgFile;

  /// Seed for the game, if not set a new seed is used for every game
  std::optional<unsigned> Seed;
};

void dump_usage(std::ostream &Out, const char *Argv0) {
  Out << "Usage: " << Argv0 << " [<game_config.json>] [--seed <value>]"
      << std::endl;
}

unsigned parse_seed(const std::string &Value) {
  std::size_t Pos = 0;
  unsigned long long Seed = 0;
  try {
    Seed = std::stoull(Value, &Pos);
  } catch (const std::exception &) {
    Pos = 0;
  }
  const bool IsNumber = Pos != 0 && Pos == Value.size() && Value[0] != '-';
  if (!IsNumber || Seed > std::numeric_limits<unsigned>::max()) {
    throw std::invalid_argument("Invalid value for --seed: '" + Value + "'");
  }
  return static_cast<unsigned>(Seed);
}

Options parse_options(int Argc, char *Argv[]) {
  Options Opts;
  for (int Idx = 1; Idx < Argc; ++Idx) {
    const std::string Arg = Argv[Idx];
    if (Arg == "--help" || Arg == "-h") {
      Opts.ShowHelp = true;
    } else if (Arg == "--seed") {
      if (++Idx >= Argc) {
        throw std::invalid_argument("Missing value for --seed");
      }
      Opts.Seed = parse_seed(Argv[Idx]);
    } else if (!Arg.empty() && Arg[0] == '-') {
      throw std::invalid_argument("Unknown option: '" + Arg + "'");
    } else if (Opts.CfgFile.empty()) {
      Opts.CfgFile = Arg;
    } else {
      throw std::invalid_argument("Unexpected argument: '" + Arg + "'");
    }
  }
  return Opts;
}

unsigned get_seed(const Options &Opts) {
  if (Opts.Seed) {
    return *Opts.Seed;
  }
  return static_cast<unsigned>(std::time(nullptr));
}

int wrapped_main(int Argc, char *Argv[]) {
  Options Opts;
  try {
    Opts = parse_options(Argc, Argv);
  } catch (const std::invalid_argument &E) {
    std::cerr << "ERROR: " << E.what() << std::endl;
    dump_usage(std::cerr, Argv[0]);
    return 1;
  }
  if (Opts.ShowHelp) {
    dump_usage(std::cout, Argv[0]);
    return 0;
  }

  auto CfgFile = Opts.CfgFile;
  if (CfgFile.empty()) {
    CfgFile = std::filesystem::path(Argv[0]).parent_path() / ".." / "shared" /
              "data" / "game_config.json";
  }
  auto Cfg = rogue::GameConfig::load(CfgFile);
  Cfg.Seed = get_seed(Opts);

  // Dump the game configuration and clear the screen
  std::cout << Cfg << "\033[2J";

  cxxg::Screen Scr(cxxg::Screen::getTerminalSize());
  cxxg::utils::registerSigintHandler([]() { exit(0); });

  int Ret = 0;
  while (!Ret) {
    try {
      Ret = run_game(Scr, Cfg);
    } catch (const rogue::GameOverException &) {
    }
    // A seed given on the command line is kept when the game restarts
    Cfg.Seed = get_seed(Opts);
  }

  return 0;
}

int main(int Argc, char *Argv[]) {
  setup_main();
  try {
    return wrapped_main(Argc, Argv);
  } catch (std::exception const &E) {
    std::cerr << "ERROR: " << E.what() << std::endl;
    return 1;
  } catch (...) {
    std::cerr << "ERROR: Unknown exception" << std::endl;
    return 1;
  }
  return 0;
}
