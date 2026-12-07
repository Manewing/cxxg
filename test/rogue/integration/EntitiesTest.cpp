#include "DataDir.h"
#include "EventRecorder.h"
#include <gtest/gtest.h>
#include <rogue/Components/Items.h>
#include <rogue/Components/LOS.h>
#include <rogue/Components/Level.h>
#include <rogue/Components/Player.h>
#include <rogue/Components/Transform.h>
#include <rogue/Components/Visual.h>
#include <rogue/Context.h>
#include <rogue/EntityDatabase.h>
#include <rogue/EventHub.h>
#include <rogue/ItemDatabase.h>
#include <rogue/LevelDatabase.h>

#include <filesystem>
#include <set>
#include <string>
#include <tuple>
#include <vector>

namespace {

const std::filesystem::path DataDir = rogue::test::getDataDir();

/// Entities created from the game's own data
class EntitiesTest : public ::testing::Test {
public:
  void SetUp() override {
    ItemDb = rogue::ItemDatabase::load(DataDir / "item_db.json");
    EntityDb = rogue::EntityDatabase::load(ItemDb, DataDir / "entity_db.json");
    LevelDb = rogue::LevelDatabase::load(DataDir / "level_db.json");
    // Entrances take their name from the level database
    rogue::setService<const rogue::LevelDatabase>(Reg, LevelDb);
  }

  entt::entity create(const std::string &Name) {
    rogue::EntityFactory Factory(Reg, EntityDb);
    return Factory.createEntity(EntityDb.getEntityTemplateId(Name));
  }

  /// Runs what interacting with \p Entity runs, returns the messages
  std::vector<std::string> interact(entt::entity Entity, entt::entity Player) {
    rogue::EventHub Hub;
    rogue::test::MessageRecorder Listener;
    Hub.subscribe(Listener,
                  &rogue::test::MessageRecorder::onPlayerInfoMessageEvent);
    rogue::EventHubConnector EHC;
    EHC.setEventHub(&Hub);

    auto &ITC = Reg.get<rogue::InteractableComp>(Entity);
    for (auto &PreFn : ITC.PreActionExecuteFns) {
      PreFn(EHC, Player, Reg);
    }
    ITC.Actions.at(0).Execute(EHC, Player, Reg);
    return Listener.Messages;
  }

  rogue::ItemDatabase ItemDb;
  rogue::EntityDatabase EntityDb;
  rogue::LevelDatabase LevelDb;
  entt::registry Reg;
};

/// What a template's unlock assembler gives: kind, id and replacement
using UnlockInfo = std::tuple<std::string, std::string, std::string>;

UnlockInfo getUnlock(const rogue::UnlockComp &UC) {
  return {UC.Kind, UC.Id, UC.Replacement};
}

TEST_F(EntitiesTest, DecorSkeletalRemainsOnlyShowAMessage) {
  const auto Bones = create("decor_skeletal_remains");
  const auto Player = Reg.create();

  const auto &ITC = Reg.get<rogue::InteractableComp>(Bones);
  ASSERT_EQ(ITC.Actions.size(), 1);
  EXPECT_EQ(ITC.Actions.at(0).Msg, "Search bones");
  EXPECT_TRUE(ITC.PreActionExecuteFns.empty()) << "A ghost could spawn";
  EXPECT_FALSE(Reg.any_of<rogue::InventoryComp>(Bones)) << "Has loot";
  EXPECT_FALSE(Reg.any_of<rogue::LootInteractComp>(Bones)) << "Has loot";

  EXPECT_EQ(interact(Bones, Player),
            std::vector<std::string>{"Nothing but old bones."});
  EXPECT_EQ(Reg.alive(), 2) << "Nothing may spawn";
}

TEST_F(EntitiesTest, EveryDungeonHasASealThatLeavesADoorAndAnEntrance) {
  for (const auto &[Id, Dungeon] : LevelDb.getDungeons()) {
    const auto Seal = create("seal_" + Id);
    EXPECT_EQ(getUnlock(Reg.get<rogue::UnlockComp>(Seal)),
              (UnlockInfo{"entrance", Id, "closed_door"}));
    EXPECT_EQ(Reg.get<rogue::NameComp>(Seal).Name, "Sealed Arch");

    const auto Entrance = create("entrance_" + Id);
    EXPECT_EQ(Reg.get<rogue::WorldEntryComp>(Entrance).DungeonId, Id);
    EXPECT_EQ(Reg.get<rogue::NameComp>(Entrance).Name, Dungeon.DisplayName);
  }
}

TEST_F(EntitiesTest, SealsOnlyShowAMessage) {
  const auto Seal = create("seal_arachnoth_nest");
  const auto Player = Reg.create();

  const auto &ITC = Reg.get<rogue::InteractableComp>(Seal);
  ASSERT_EQ(ITC.Actions.size(), 1);
  EXPECT_EQ(ITC.Actions.at(0).Msg, "Touch seal");
  EXPECT_EQ(interact(Seal, Player),
            std::vector<std::string>{"The arch is sealed by a spell."});
}

TEST_F(EntitiesTest, HubSpotsCanBeWalkedOverUntilTheirUnlock) {
  for (const std::string Id : {"healer", "shop", "work_bench"}) {
    const auto Spot = create("spot_" + Id);
    EXPECT_EQ(Reg.get<rogue::NameComp>(Spot).Name, "Empty Spot");
    EXPECT_FALSE(Reg.any_of<rogue::CollisionComp>(Spot)) << Id;
    EXPECT_EQ(getUnlock(Reg.get<rogue::UnlockComp>(Spot)),
              (UnlockInfo{"hub", Id, Id}));
  }
}

TEST_F(EntitiesTest, TheSealedGateBlocksTheWayUntilItsUnlock) {
  const auto Gate = create("sealed_final_gate");
  const auto Player = Reg.create();

  EXPECT_EQ(Reg.get<rogue::NameComp>(Gate).Name, "Sealed Gate");
  EXPECT_TRUE(Reg.any_of<rogue::CollisionComp>(Gate));
  EXPECT_TRUE(Reg.any_of<rogue::BlocksLOS>(Gate));
  EXPECT_EQ(interact(Gate, Player),
            std::vector<std::string>{"The gate is sealed by a strong spell."});
  EXPECT_EQ(getUnlock(Reg.get<rogue::UnlockComp>(Gate)),
            (UnlockInfo{"hub", "final_gate", "final_gate"}));
}

TEST_F(EntitiesTest, TheOpenGateAsksToLeaveTheGame) {
  const auto Gate = create("final_gate");
  const auto Player = Reg.create();
  EXPECT_EQ(Reg.get<rogue::NameComp>(Gate).Name, "Open Gate");
  const auto &ITC = Reg.get<rogue::InteractableComp>(Gate);
  ASSERT_EQ(ITC.Actions.size(), 1);
  EXPECT_EQ(ITC.Actions.at(0).Msg, "Leave through the gate");

  rogue::EventHub Hub;
  rogue::test::EventRecorder<rogue::ExitGameEvent> Rec;
  Hub.subscribe(Rec,
                &rogue::test::EventRecorder<rogue::ExitGameEvent>::onEvent);
  rogue::EventHubConnector EHC;
  EHC.setEventHub(&Hub);
  ITC.Actions.at(0).Execute(EHC, Player, Reg);

  ASSERT_EQ(Rec.Events.size(), 1);
  EXPECT_EQ(Rec.Events.at(0).TriggerEt, Player);
}

TEST_F(EntitiesTest, StandInsUnlockKnownThingsAndKeepNoSavedState) {
  // Stand-ins and replacements are created anew with the hub and on unlock,
  // a save id would make loading fail or lose the saved state
  std::set<std::string> HubUnlocks;
  for (const auto &[Id, Dungeon] : LevelDb.getDungeons()) {
    if (auto It = Dungeon.Unlocks.find("hub"); It != Dungeon.Unlocks.end()) {
      HubUnlocks.insert(It->second.begin(), It->second.end());
    }
  }

  std::size_t StandIns = 0;
  for (std::size_t Idx = 0; Idx < EntityDb.size(); ++Idx) {
    const auto &Tmpl = EntityDb.getEntityTemplate(rogue::EntityTemplateId(Idx));
    if (!Tmpl.Assemblers.count("unlock")) {
      continue;
    }
    ++StandIns;
    EXPECT_FALSE(Tmpl.Assemblers.count("serialization_id")) << Tmpl.Name;

    const auto StandIn = Reg.create();
    Tmpl.Assemblers.at("unlock")->assemble(Reg, StandIn);
    const auto &UC = Reg.get<rogue::UnlockComp>(StandIn);
    ASSERT_TRUE(EntityDb.hasEntityTemplate(UC.Replacement)) << Tmpl.Name;
    const auto &Replacement = EntityDb.getEntityTemplate(
        EntityDb.getEntityTemplateId(UC.Replacement));
    EXPECT_FALSE(Replacement.Assemblers.count("serialization_id"))
        << UC.Replacement;

    if (UC.Kind == "entrance") {
      EXPECT_TRUE(LevelDb.hasDungeon(UC.Id)) << Tmpl.Name;
    } else {
      EXPECT_EQ(UC.Kind, "hub") << Tmpl.Name;
      EXPECT_TRUE(HubUnlocks.count(UC.Id))
          << Tmpl.Name << ": no dungeon unlocks " << UC.Id;
    }
  }
  EXPECT_GE(StandIns, LevelDb.getDungeons().size()) << "One seal per dungeon";
}

} // namespace
