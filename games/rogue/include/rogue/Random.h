#ifndef ROGUE_RANDOM_H
#define ROGUE_RANDOM_H

#include <random>

namespace rogue::random {

/// Random engine type used for all game logic
using Engine = std::mt19937;

/// Returns the random engine shared by all game logic. All random decisions
/// of the game need to use this engine, so that a game seed reproduces a run.
Engine &getEngine();

/// Seeds the shared random engine
void seed(unsigned Seed);

/// Returns a uniformly distributed integer in the range [Min, Max]
template <typename T> T uniformInt(T Min, T Max) {
  std::uniform_int_distribution<T> Dist(Min, Max);
  return Dist(getEngine());
}

} // namespace rogue::random

#endif // #ifndef ROGUE_RANDOM_H
