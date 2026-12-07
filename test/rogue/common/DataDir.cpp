#include "DataDir.h"

#ifndef ROGUE_DATA_DIR
#error "ROGUE_DATA_DIR must point to the build data directory of rogue"
#endif

namespace rogue::test {

std::filesystem::path getDataDir() { return ROGUE_DATA_DIR; }

} // namespace rogue::test
