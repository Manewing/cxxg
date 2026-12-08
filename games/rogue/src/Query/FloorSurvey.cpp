#include <algorithm>
#include <rogue/Components/AI.h>
#include <rogue/Components/Items.h>
#include <rogue/Components/Stats.h>
#include <rogue/Context.h>
#include <rogue/EntityAssemblers.h>
#include <rogue/EntityDatabase.h>
#include <rogue/ItemEffectImpl.h>
#include <rogue/Level.h>
#include <rogue/LevelDatabase.h>
#include <rogue/LevelGenerator.h>
#include <rogue/Query/FloorSurvey.h>
#include <rogue/Random.h>
#include <rogue/Systems/DeathSystem.h>

namespace rogue::query {

std::set<std::string> getSpawnedEntities(const EntityTemplateInfo &Info) {
  std::set<std::string> Spawned;
  if (const auto *Spawn = Info.getOrNull<SpawnEntityPostInteractionAssembler>(
          "spawn_entity_post_interaction")) {
    Spawned.insert(Spawn->getEntityName());
  }
  if (const auto *Exec =
          Info.getOrNull<EffectExecutorCompAssembler>("effect_executor")) {
    for (const auto &EffInfo : Exec->getExecutor().Effects) {
      if (const auto *Spawn =
              dynamic_cast<const SpawnEntityEffect *>(EffInfo.Effect.get())) {
        Spawned.insert(Spawn->getEntityName());
      }
    }
  }
  return Spawned;
}

namespace {

template <typename K>
void addCounts(std::map<K, unsigned> &To, const std::map<K, unsigned> &From) {
  for (const auto &[Key, Count] : From) {
    To[Key] += Count;
  }
}

void addItems(std::map<ItemProtoId, unsigned> &To, const Inventory &Inv) {
  for (const auto &It : Inv.getItems()) {
    To[It.getId()] += static_cast<unsigned>(It.StackSize);
  }
}

template <typename K>
std::map<K, CountSummary>
summarizeKey(const std::vector<FloorCounts> &Runs,
             std::map<K, unsigned> FloorCounts::*Member) {
  std::set<K> Keys;
  for (const auto &Run : Runs) {
    for (const auto &[Key, Count] : Run.*Member) {
      Keys.insert(Key);
    }
  }
  std::map<K, CountSummary> Summaries;
  for (const auto &Key : Keys) {
    std::vector<unsigned> Counts;
    for (const auto &Run : Runs) {
      const auto It = (Run.*Member).find(Key);
      Counts.push_back(It == (Run.*Member).end() ? 0 : It->second);
    }
    auto &Summary = Summaries[Key];
    unsigned Sum = 0;
    for (const auto Count : Counts) {
      Sum += Count;
    }
    Summary.Mean = static_cast<double>(Sum) / Counts.size();
    Summary.Min = *std::min_element(Counts.begin(), Counts.end());
    Summary.Max = *std::max_element(Counts.begin(), Counts.end());
  }
  return Summaries;
}

} // namespace

FloorCounts &FloorCounts::operator+=(const FloorCounts &Other) {
  addCounts(Entities, Other.Entities);
  Kinds.insert(Other.Kinds.begin(), Other.Kinds.end());
  addCounts(ContainerItems, Other.ContainerItems);
  addCounts(CreatureItems, Other.CreatureItems);
  addCounts(BreakableItems, Other.BreakableItems);
  for (const auto &[Spawner, Spawned] : Other.Spawners) {
    Spawners[Spawner].insert(Spawned.begin(), Spawned.end());
  }
  return *this;
}

FloorCounts countFloor(Level &L, const EntityDatabase &EntityDb) {
  FloorCounts Counts;
  // Collect first, taking a creature's drop changes the registry
  std::vector<std::pair<entt::entity, EntityTemplateId>> Entities;
  for (const auto &[Entity, ETC] : L.Reg.view<EntityTemplateComp>().each()) {
    Entities.emplace_back(Entity, ETC.Id);
  }
  for (const auto &[Entity, Id] : Entities) {
    const auto &Info = EntityDb.getEntityTemplate(Id);
    ++Counts.Entities[Info.Name];
    if (const auto Spawned = getSpawnedEntities(Info); !Spawned.empty()) {
      Counts.Spawners[Info.Name] = Spawned;
    }

    auto Kind = LootSourceKind::Other;
    if (L.Reg.all_of<LootInteractComp>(Entity)) {
      Kind = LootSourceKind::Container;
      if (const auto *IC = L.Reg.try_get<InventoryComp>(Entity)) {
        addItems(Counts.ContainerItems, IC->Inv);
      }
    } else if (L.Reg.all_of<HealthComp>(Entity)) {
      // Trees, rubble and cocoons have health but do not act; the player
      // breaks some of them, so their items are counted apart
      const bool Acts =
          L.Reg.any_of<AttackAIComp, SearchAIComp, WanderAIComp>(Entity);
      Kind = Acts ? LootSourceKind::Creature : LootSourceKind::Breakable;
      addItems(Acts ? Counts.CreatureItems : Counts.BreakableItems,
               takeDropInventory(L.Reg, Entity));
    }
    Counts.Kinds[Info.Name] = Kind;
  }
  return Counts;
}

SurveySummary summarize(const std::vector<FloorCounts> &Runs) {
  SurveySummary Summary;
  Summary.Runs = static_cast<unsigned>(Runs.size());
  Summary.Entities = summarizeKey(Runs, &FloorCounts::Entities);
  Summary.ContainerItems = summarizeKey(Runs, &FloorCounts::ContainerItems);
  Summary.CreatureItems = summarizeKey(Runs, &FloorCounts::CreatureItems);
  Summary.BreakableItems = summarizeKey(Runs, &FloorCounts::BreakableItems);
  for (const auto &Run : Runs) {
    Summary.Kinds.insert(Run.Kinds.begin(), Run.Kinds.end());
    for (const auto &[Spawner, Spawned] : Run.Spawners) {
      Summary.Spawners[Spawner].insert(Spawned.begin(), Spawned.end());
    }
  }
  return Summary;
}

std::map<ItemProtoId, double> getItemsPerRun(const SurveySummary &Run,
                                             bool WithBreakables) {
  std::map<ItemProtoId, double> Items;
  for (const auto *Source :
       {&Run.ContainerItems, &Run.CreatureItems, &Run.BreakableItems}) {
    if (Source == &Run.BreakableItems && !WithBreakables) {
      continue;
    }
    for (const auto &[Id, Count] : *Source) {
      Items[Id] += Count.Mean;
    }
  }
  return Items;
}

unsigned getRunSeed(unsigned FirstSeed, unsigned Run) {
  // Floor N of a run is generated with the run's seed + N, so consecutive
  // run seeds would share floors
  return FirstSeed + Run * 0x9E3779B9u;
}

DungeonSurvey surveyDungeon(const GameContext &Ctx,
                            const std::filesystem::path &LevelDataDir,
                            const std::string &DungeonId, unsigned Runs,
                            unsigned FirstSeed) {
  const auto &Config = Ctx.LevelDb.getDungeon(DungeonId).Level.LevelConfig;
  DungeonSurvey Survey;
  std::vector<std::vector<FloorCounts>> PerFloor;
  std::vector<FloorCounts> PerRun;
  for (unsigned Run = 0; Run < Runs; ++Run) {
    const auto Seed = getRunSeed(FirstSeed, Run);
    Survey.Seeds.push_back(Seed);
    random::seed(Seed);
    const auto Generator =
        LevelGeneratorLoader(Ctx, LevelDataDir).load(Seed, Config);
    // As entering a dungeon does: a composite config has its floors, any
    // other config one floor
    std::size_t Floors = 1;
    if (const auto *Composite =
            dynamic_cast<const CompositeMultiLevelGenerator *>(
                Generator.get())) {
      Floors = Composite->getMaxLevelIdx();
    }
    PerFloor.resize(std::max(PerFloor.size(), Floors));
    FloorCounts RunCounts;
    for (std::size_t Floor = 0; Floor < Floors; ++Floor) {
      const auto L = Generator->generateLevel(static_cast<int>(Floor));
      const auto Counts = countFloor(*L, Ctx.EntityDb);
      PerFloor.at(Floor).push_back(Counts);
      RunCounts += Counts;
    }
    PerRun.push_back(RunCounts);
  }
  for (const auto &Floor : PerFloor) {
    Survey.Floors.push_back(summarize(Floor));
  }
  Survey.Run = summarize(PerRun);
  return Survey;
}

} // namespace rogue::query
