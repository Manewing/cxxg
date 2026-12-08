#ifndef ROGUE_QUERY_FLOOR_SURVEY_H
#define ROGUE_QUERY_FLOOR_SURVEY_H

#include <filesystem>
#include <map>
#include <rogue/Types.h>
#include <set>
#include <string>
#include <vector>

namespace rogue {
class EntityDatabase;
class Level;
struct EntityTemplateInfo;
struct GameContext;
} // namespace rogue

namespace rogue::query {

/// How the player gets to an entity's items
enum class LootSourceKind {
  /// Opened, e.g. a chest or a vase (it has a LootInteractComp)
  Container,
  /// Killed, e.g. a rat: it has health and an AI that attacks, searches or
  /// wanders; it leaves what it drops on death
  Creature,
  /// Broken, e.g. a tree, rubble or a silk cocoon: it has health but no AI.
  /// It leaves what it drops like a creature, but a player breaks only some.
  Breakable,
  /// Neither, e.g. a door
  Other
};

/// The templates that \p Info spawns while the game runs, e.g. a nest that
/// hatches spiders or a grave that raises a ghost when it is opened
std::set<std::string> getSpawnedEntities(const EntityTemplateInfo &Info);

/// What one generated floor holds
struct FloorCounts {
  /// Entities by template name
  std::map<std::string, unsigned> Entities;
  std::map<std::string, LootSourceKind> Kinds;
  /// Items in the containers
  std::map<ItemProtoId, unsigned> ContainerItems;
  /// Items the creatures drop when killed, every creature killed
  std::map<ItemProtoId, unsigned> CreatureItems;
  /// Items the breakables drop, every breakable broken
  std::map<ItemProtoId, unsigned> BreakableItems;
  /// Templates on the floor that spawn entities during play, with what they
  /// spawn; neither those entities nor their loot are counted
  std::map<std::string, std::set<std::string>> Spawners;

  FloorCounts &operator+=(const FloorCounts &Other);
};

/// Counts the entities of \p L and the items they leave to the player. Takes
/// the creatures' drops as on their death, which unequips their equipment.
FloorCounts countFloor(Level &L, const EntityDatabase &EntityDb);

/// A count over many runs
struct CountSummary {
  double Mean = 0.0;
  unsigned Min = 0;
  unsigned Max = 0;
};

/// Summary of a floor, or of whole runs, over many runs
struct SurveySummary {
  unsigned Runs = 0;
  std::map<std::string, CountSummary> Entities;
  std::map<std::string, LootSourceKind> Kinds;
  std::map<ItemProtoId, CountSummary> ContainerItems;
  std::map<ItemProtoId, CountSummary> CreatureItems;
  std::map<ItemProtoId, CountSummary> BreakableItems;
  std::map<std::string, std::set<std::string>> Spawners;
};

/// Summarizes the counts of one floor over runs; a run without an entity or
/// item counts as zero of it
SurveySummary summarize(const std::vector<FloorCounts> &Runs);

/// Average count of each item per run, from containers and creatures, and
/// from breakables if \p WithBreakables
std::map<ItemProtoId, double> getItemsPerRun(const SurveySummary &Run,
                                             bool WithBreakables);

/// A dungeon generated over many runs
struct DungeonSurvey {
  std::vector<unsigned> Seeds;
  /// Each floor, by its index in the dungeon
  std::vector<SurveySummary> Floors;
  /// All floors of a run together
  SurveySummary Run;
};

/// The seed of run \p Run of a survey; the first run has \p FirstSeed. Runs
/// share no floors, a floor's seed is its run's seed plus its index.
unsigned getRunSeed(unsigned FirstSeed, unsigned Run);

/// Generates every floor of the dungeon \p DungeonId \p Runs times, with the
/// seeds of getRunSeed(), as entering the dungeon does. Each run seeds the
/// global random generator with its seed too, so the loot repeats.
/// \p LevelDataDir holds the "schemas" of the level configs.
DungeonSurvey surveyDungeon(const GameContext &Ctx,
                            const std::filesystem::path &LevelDataDir,
                            const std::string &DungeonId, unsigned Runs,
                            unsigned FirstSeed);

} // namespace rogue::query

#endif // #ifndef ROGUE_QUERY_FLOOR_SURVEY_H
