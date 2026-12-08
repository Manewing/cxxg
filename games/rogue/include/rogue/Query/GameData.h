#ifndef ROGUE_QUERY_GAME_DATA_H
#define ROGUE_QUERY_GAME_DATA_H

#include <rogue/CraftingDatabase.h>
#include <rogue/EntityDatabase.h>
#include <rogue/ItemDatabase.h>
#include <rogue/LevelDatabase.h>
#include <rogue/Query/DataPaths.h>

namespace rogue::query {

/// All databases of the game, loaded and checked against their schemas
class GameData {
public:
  explicit GameData(const DataPaths &Paths);
  GameData(const GameData &) = delete;
  GameData &operator=(const GameData &) = delete;

  /// The entity database refers to the item database, so neither moves
  const DataPaths Paths;
  ItemDatabase ItemDb;
  EntityDatabase EntityDb;
  LevelDatabase LevelDb;
  CraftingDatabase CraftingDb;
};

} // namespace rogue::query

#endif // #ifndef ROGUE_QUERY_GAME_DATA_H
