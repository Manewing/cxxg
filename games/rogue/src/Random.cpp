#include <rogue/Random.h>

namespace rogue::random {

Engine &getEngine() {
  static Engine RandomEngine;
  return RandomEngine;
}

void seed(unsigned Seed) { getEngine().seed(Seed); }

} // namespace rogue::random
