#include "EventRecorder.h"
#include <gtest/gtest.h>
#include <rogue/Components/Level.h>
#include <rogue/Components/Player.h>
#include <rogue/Components/Visual.h>
#include <rogue/Context.h>
#include <rogue/EntityAssemblers.h>
#include <rogue/EventHub.h>
#include <rogue/LevelDatabase.h>

namespace {

/// An entrance assembled in a registry that knows the dungeon "sewers"
class WorldEntryAssemblerTest : public ::testing::Test {
public:
  void SetUp() override {
    rogue::DungeonInfo Sewers;
    Sewers.DisplayName = "Sewers";
    Sewers.Description = "The deep sewers.";
    LevelDb.addDungeon("sewers", Sewers);
    rogue::setService<const rogue::LevelDatabase>(Reg, LevelDb);
    Entrance = Reg.create();
  }

  rogue::LevelDatabase LevelDb;
  entt::registry Reg;
  entt::entity Entrance = entt::null;
};

TEST_F(WorldEntryAssemblerTest, EntranceTakesNameAndDescriptionOfItsDungeon) {
  // The factory names the entity after its template before assembling it
  Reg.emplace<rogue::NameComp>(Entrance, "Entrance", "From the template");

  rogue::WorldEntryInteractableCompAssembler("sewers").assemble(Reg, Entrance);

  EXPECT_EQ(Reg.get<rogue::WorldEntryComp>(Entrance).DungeonId, "sewers");
  const auto &NC = Reg.get<rogue::NameComp>(Entrance);
  EXPECT_EQ(NC.Name, "Sewers");
  EXPECT_EQ(NC.Description, "The deep sewers.");
}

TEST_F(WorldEntryAssemblerTest, EnteringSwitchesToTheDungeon) {
  rogue::WorldEntryInteractableCompAssembler("sewers").assemble(Reg, Entrance);
  const auto Player = Reg.create();

  const auto &ITC = Reg.get<rogue::InteractableComp>(Entrance);
  ASSERT_EQ(ITC.Actions.size(), 1);
  EXPECT_EQ(ITC.Actions.at(0).Msg, "Enter Sewers");

  rogue::EventHub Hub;
  rogue::test::EventRecorder<rogue::SwitchGameWorldEvent> Switches;
  Hub.subscribe(
      Switches,
      &rogue::test::EventRecorder<rogue::SwitchGameWorldEvent>::onEvent);
  rogue::EventHubConnector EHC;
  EHC.setEventHub(&Hub);
  ITC.Actions.at(0).Execute(EHC, Player, Reg);

  ASSERT_EQ(Switches.Events.size(), 1);
  EXPECT_EQ(Switches.Events.at(0).DungeonId, "sewers");
  EXPECT_EQ(Switches.Events.at(0).TriggerEt, Player);
  EXPECT_EQ(Switches.Events.at(0).SwitchEt, Entrance);
}

TEST_F(WorldEntryAssemblerTest, EntranceToAnUnknownDungeonThrows) {
  EXPECT_THROW(rogue::WorldEntryInteractableCompAssembler("cave").assemble(
                   Reg, Entrance),
               std::out_of_range);
}

} // namespace
