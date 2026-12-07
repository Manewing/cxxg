#include "EventRecorder.h"
#include <gtest/gtest.h>
#include <rogue/Components/Items.h>
#include <rogue/EntityAssemblers.h>
#include <rogue/Event.h>
#include <rogue/EventHub.h>

namespace {

TEST(GameExitAssemblerTest, OffersOneActionWithTheInteractText) {
  entt::registry Reg;
  const auto Gate = Reg.create();
  rogue::GameExitAssembler Asm("Leave through the gate");

  Asm.assemble(Reg, Gate);

  const auto &ITC = Reg.get<rogue::InteractableComp>(Gate);
  ASSERT_EQ(ITC.Actions.size(), 1);
  EXPECT_EQ(ITC.Actions.at(0).Msg, "Leave through the gate");
}

TEST(GameExitAssemblerTest, InteractingAsksToLeaveForThePlayer) {
  entt::registry Reg;
  const auto Gate = Reg.create();
  const auto Player = Reg.create();
  rogue::GameExitAssembler("Leave").assemble(Reg, Gate);

  rogue::EventHub Hub;
  rogue::test::EventRecorder<rogue::ExitGameEvent> Rec;
  Hub.subscribe(Rec,
                &rogue::test::EventRecorder<rogue::ExitGameEvent>::onEvent);
  rogue::EventHubConnector EHC;
  EHC.setEventHub(&Hub);
  Reg.get<rogue::InteractableComp>(Gate).Actions.at(0).Execute(EHC, Player,
                                                               Reg);

  ASSERT_EQ(Rec.Events.size(), 1);
  EXPECT_EQ(Rec.Events.at(0).TriggerEt, Player);
}

} // namespace
