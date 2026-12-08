#include "ItemsCommon.h"
#include <gtest/gtest.h>
#include <rogue/Components/Items.h>
#include <rogue/EntityAssemblers.h>
#include <rogue/EntityDatabase.h>
#include <rogue/ItemDatabase.h>
#include <rogue/ItemEffectImpl.h>
#include <rogue/Level.h>
#include <rogue/Query/FloorSurvey.h>

namespace {

using rogue::ItemProtoId;
using rogue::LootItem;
using rogue::query::CountSummary;
using rogue::query::FloorCounts;
using rogue::query::LootSourceKind;

/// A floor with chests, rats, trees and a door; a chest holds a helmet, a rat
/// drops a sword and keeps its equipped helmet, a tree drops a helmet
class FloorSurveyTest : public ::testing::Test {
public:
  void SetUp() override {
    ItemDb = Items.createItemDatabase();
    auto Helmet = std::make_shared<LootItem>(Items.HelmetA.ItemId, 1, 1);
    auto Sword = std::make_shared<LootItem>(Items.Sword.ItemId, 2, 2);
    ItemDb.addLootTable("chest").reset(0, {{Helmet, -1}});
    ItemDb.addLootTable("rat").reset(0, {{Helmet, -1}, {Sword, -1}});

    add("chest", {{"inventory", inventory("chest")}});
    ItemDb.addLootTable("tree").reset(0, {{Helmet, -1}});
    add("rat",
        {{"inventory", inventory("rat")},
         {"attack_ai", std::make_shared<rogue::AttackAICompAssembler>()},
         {"health", std::make_shared<rogue::HealthCompAssembler>()},
         {"equipment", std::make_shared<rogue::EquipmentCompAssembler>()},
         {"auto_equip", std::make_shared<rogue::AutoEquipAssembler>()}});
    add("tree", {{"inventory", inventory("tree")},
                 {"health", std::make_shared<rogue::HealthCompAssembler>()}});
    add("door", {});
    add("grave", {{"spawn_entity_post_interaction",
                   std::make_shared<rogue::SpawnEntityPostInteractionAssembler>(
                       "ghost", 0.0, 1)}});
  }

  std::shared_ptr<rogue::EntityAssembler> inventory(const std::string &Table) {
    return std::make_shared<rogue::InventoryCompAssembler>(ItemDb, Table, 0);
  }

  void add(const std::string &Name,
           std::map<std::string, std::shared_ptr<rogue::EntityAssembler>>
               Assemblers) {
    rogue::EntityTemplateInfo Info;
    Info.Name = Name;
    Info.Assemblers = std::move(Assemblers);
    EntityDb.addEntityTemplate(Info);
  }

  void spawn(rogue::Level &L, const std::string &Name) {
    rogue::EntityFactory Factory(L.Reg, EntityDb);
    const auto Et = Factory.createEntity(EntityDb.getEntityTemplateId(Name));
    if (Name == "chest") {
      L.Reg.emplace<rogue::LootInteractComp>(Et);
    }
  }

  rogue::test::DummyItems Items;
  rogue::ItemDatabase ItemDb;
  rogue::EntityDatabase EntityDb;
};

TEST_F(FloorSurveyTest, CountsEntitiesAndTheItemsTheyLeave) {
  rogue::Level L(0, {5, 5});
  spawn(L, "chest");
  spawn(L, "chest");
  spawn(L, "rat");
  spawn(L, "door");

  const auto Counts = rogue::query::countFloor(L, EntityDb);
  EXPECT_EQ(Counts.Entities, (std::map<std::string, unsigned>{
                                 {"chest", 2}, {"rat", 1}, {"door", 1}}));
  EXPECT_EQ(Counts.Kinds, (std::map<std::string, LootSourceKind>{
                              {"chest", LootSourceKind::Container},
                              {"rat", LootSourceKind::Creature},
                              {"door", LootSourceKind::Other}}));
  EXPECT_EQ(Counts.ContainerItems,
            (std::map<ItemProtoId, unsigned>{{Items.HelmetA.ItemId, 2}}));
  // The sword cannot be equipped, the helmet stays on the rat
  EXPECT_EQ(Counts.CreatureItems,
            (std::map<ItemProtoId, unsigned>{{Items.Sword.ItemId, 2}}));
  EXPECT_TRUE(Counts.BreakableItems.empty());
  EXPECT_TRUE(Counts.Spawners.empty());
}

TEST_F(FloorSurveyTest, EntityWithHealthButNoAIIsABreakable) {
  rogue::Level L(0, {5, 5});
  spawn(L, "tree");
  spawn(L, "tree");
  const auto Counts = rogue::query::countFloor(L, EntityDb);
  EXPECT_EQ(Counts.Kinds, (std::map<std::string, LootSourceKind>{
                              {"tree", LootSourceKind::Breakable}}));
  EXPECT_EQ(Counts.BreakableItems,
            (std::map<ItemProtoId, unsigned>{{Items.HelmetA.ItemId, 2}}));
  EXPECT_TRUE(Counts.CreatureItems.empty());
}

TEST_F(FloorSurveyTest, AnyAIMakesACreature) {
  // A turret only attacks, a fairy only wanders
  rogue::Level L(0, {5, 5});
  add("turret",
      {{"health", std::make_shared<rogue::HealthCompAssembler>()},
       {"attack_ai", std::make_shared<rogue::AttackAICompAssembler>()}});
  add("seeker",
      {{"health", std::make_shared<rogue::HealthCompAssembler>()},
       {"search_ai", std::make_shared<rogue::SearchAICompAssembler>()}});
  add("fairy",
      {{"health", std::make_shared<rogue::HealthCompAssembler>()},
       {"wander_ai", std::make_shared<rogue::WanderAICompAssembler>()}});
  spawn(L, "turret");
  spawn(L, "seeker");
  spawn(L, "fairy");
  const auto Counts = rogue::query::countFloor(L, EntityDb);
  EXPECT_EQ(Counts.Kinds, (std::map<std::string, LootSourceKind>{
                              {"turret", LootSourceKind::Creature},
                              {"seeker", LootSourceKind::Creature},
                              {"fairy", LootSourceKind::Creature}}));
}

TEST_F(FloorSurveyTest, SpawnersAreListedWithWhatTheySpawn) {
  rogue::Level L(0, {5, 5});
  spawn(L, "grave");
  const auto Counts = rogue::query::countFloor(L, EntityDb);
  EXPECT_EQ(Counts.Spawners, (std::map<std::string, std::set<std::string>>{
                                 {"grave", {"ghost"}}}));
}

TEST(FloorSurveySpawnTest, EffectExecutorWithASpawnEffectSpawns) {
  rogue::EffectExecutorComp Exec;
  Exec.Effects.push_back(
      {std::make_shared<rogue::SpawnEntityEffect>("hatchling", 0.5), {}});
  Exec.Effects.push_back({std::make_shared<rogue::NullEffect>(), {}});
  rogue::EntityTemplateInfo Nest;
  Nest.Assemblers["effect_executor"] =
      std::make_shared<rogue::EffectExecutorCompAssembler>(Exec);
  EXPECT_EQ(rogue::query::getSpawnedEntities(Nest),
            std::set<std::string>{"hatchling"});
  EXPECT_TRUE(
      rogue::query::getSpawnedEntities(rogue::EntityTemplateInfo{}).empty());
}

TEST(FloorSurveySummaryTest, RunWithoutAnEntityCountsAsZero) {
  FloorCounts A, B, C;
  A.Entities = {{"chest", 2}, {"rat", 1}};
  B.Entities = {{"chest", 4}};
  C.Entities = {{"chest", 3}, {"rat", 5}};
  A.ContainerItems = {{ItemProtoId(1), 6}};
  const auto Summary = rogue::query::summarize({A, B, C});
  EXPECT_EQ(Summary.Runs, 3u);
  ASSERT_EQ(Summary.Entities.size(), 2u);
  EXPECT_DOUBLE_EQ(Summary.Entities.at("chest").Mean, 3.0);
  EXPECT_EQ(Summary.Entities.at("chest").Min, 2u);
  EXPECT_EQ(Summary.Entities.at("chest").Max, 4u);
  EXPECT_DOUBLE_EQ(Summary.Entities.at("rat").Mean, 2.0);
  EXPECT_EQ(Summary.Entities.at("rat").Min, 0u);
  EXPECT_EQ(Summary.Entities.at("rat").Max, 5u);
  EXPECT_DOUBLE_EQ(Summary.ContainerItems.at(ItemProtoId(1)).Mean, 2.0);
  EXPECT_EQ(Summary.ContainerItems.at(ItemProtoId(1)).Min, 0u);
  EXPECT_TRUE(Summary.CreatureItems.empty());
}

TEST(FloorSurveySummaryTest, NoRunsGiveAnEmptySummary) {
  const auto Summary = rogue::query::summarize({});
  EXPECT_EQ(Summary.Runs, 0u);
  EXPECT_TRUE(Summary.Entities.empty());
}

TEST(FloorSurveySummaryTest, AddingFloorsAddsTheirCounts) {
  FloorCounts Run, Floor1, Floor2;
  Floor1.Entities = {{"chest", 2}};
  Floor1.CreatureItems = {{ItemProtoId(1), 1}};
  Floor1.Spawners = {{"grave", {"ghost"}}};
  Floor2.Entities = {{"chest", 1}, {"rat", 3}};
  Floor2.CreatureItems = {{ItemProtoId(1), 2}};
  Floor2.BreakableItems = {{ItemProtoId(2), 5}};
  Floor2.Spawners = {{"nest", {"spider"}}};
  Run += Floor1;
  Run += Floor2;
  EXPECT_EQ(Run.Entities,
            (std::map<std::string, unsigned>{{"chest", 3}, {"rat", 3}}));
  EXPECT_EQ(Run.CreatureItems,
            (std::map<ItemProtoId, unsigned>{{ItemProtoId(1), 3}}));
  EXPECT_EQ(Run.BreakableItems,
            (std::map<ItemProtoId, unsigned>{{ItemProtoId(2), 5}}));
  EXPECT_EQ(Run.Spawners, (std::map<std::string, std::set<std::string>>{
                              {"grave", {"ghost"}}, {"nest", {"spider"}}}));
}

TEST(FloorSurveySeedTest, RunsShareNoFloors) {
  // Floor N of a run uses the run's seed + N; no dungeon has 100 floors
  EXPECT_EQ(rogue::query::getRunSeed(7, 0), 7u);
  std::set<unsigned> FloorSeeds;
  for (unsigned Run = 0; Run < 100; ++Run) {
    for (unsigned Floor = 0; Floor < 100; ++Floor) {
      FloorSeeds.insert(rogue::query::getRunSeed(7, Run) + Floor);
    }
  }
  EXPECT_EQ(FloorSeeds.size(), 100u * 100u);
}

TEST(FloorSurveySummaryTest, ItemsPerRunAddContainersAndCreatures) {
  rogue::query::SurveySummary Run;
  Run.ContainerItems = {{ItemProtoId(1), {1.5, 0, 3}},
                        {ItemProtoId(2), {0.25, 0, 1}}};
  Run.CreatureItems = {{ItemProtoId(1), {2.0, 1, 3}}};
  Run.BreakableItems = {{ItemProtoId(1), {10.0, 5, 15}},
                        {ItemProtoId(3), {4.0, 0, 8}}};
  EXPECT_EQ(rogue::query::getItemsPerRun(Run, false),
            (std::map<ItemProtoId, double>{{ItemProtoId(1), 3.5},
                                           {ItemProtoId(2), 0.25}}));
}

TEST(FloorSurveySummaryTest, ItemsPerRunWithBreakablesAddTheirItems) {
  rogue::query::SurveySummary Run;
  Run.ContainerItems = {{ItemProtoId(1), {1.5, 0, 3}}};
  Run.CreatureItems = {{ItemProtoId(1), {2.0, 1, 3}}};
  Run.BreakableItems = {{ItemProtoId(1), {10.0, 5, 15}},
                        {ItemProtoId(3), {4.0, 0, 8}}};
  EXPECT_EQ(rogue::query::getItemsPerRun(Run, true),
            (std::map<ItemProtoId, double>{{ItemProtoId(1), 13.5},
                                           {ItemProtoId(3), 4.0}}));
}

} // namespace
