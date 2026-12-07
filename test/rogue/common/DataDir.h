#ifndef ROGUE_TEST_DATA_DIR_H
#define ROGUE_TEST_DATA_DIR_H

#include <filesystem>

namespace rogue::test {

/// The game's data in the build directory, generated from games/rogue/data.
/// Only integration tests read it; unit tests build their own inputs.
std::filesystem::path getDataDir();

} // namespace rogue::test

#endif // #ifndef ROGUE_TEST_DATA_DIR_H
