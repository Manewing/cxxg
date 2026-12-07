#include <gtest/gtest.h>
#include <rogue/Components/Items.h>
#include <rogue/Components/Player.h>
#include <rogue/EntityAssemblers.h>
#include <rogue/EntityDatabase.h>
#include <rogue/Event.h>
#include <rogue/EventHub.h>
#include <rogue/ItemDatabase.h>
#include <rogue/TextMarkup.h>

#include <filesystem>
#include <string>
#include <vector>

namespace {

const std::filesystem::path DataDir = ROGUE_DATA_DIR;

class MessageListener {
public:
  void onPlayerInfoMessageEvent(const rogue::PlayerInfoMessageEvent &E) {
    Messages.push_back(rogue::markup::toPlainText(E.Message.str()));
  }

  /// The messages as the player reads them
  std::vector<std::string> Messages;
};

/// Runs the only action of \p Entity for \p Player, returns the messages
std::vector<std::string> interact(entt::registry &Reg, entt::entity Entity,
                                  entt::entity Player) {
  rogue::EventHub Hub;
  MessageListener Listener;
  Hub.subscribe(Listener, &MessageListener::onPlayerInfoMessageEvent);
  rogue::EventHubConnector EHC;
  EHC.setEventHub(&Hub);

  auto &ITC = Reg.get<rogue::InteractableComp>(Entity);
  for (auto &PreFn : ITC.PreActionExecuteFns) {
    PreFn(EHC, Player, Reg);
  }
  ITC.Actions.at(0).Execute(EHC, Player, Reg);
  return Listener.Messages;
}

TEST(MessageInteractAssemblerTest, OffersOneActionWithTheInteractText) {
  entt::registry Reg;
  const auto Entity = Reg.create();
  rogue::MessageInteractAssembler Asm("Search bones", "Nothing here.");

  Asm.assemble(Reg, Entity);

  const auto &ITC = Reg.get<rogue::InteractableComp>(Entity);
  ASSERT_EQ(ITC.Actions.size(), 1);
  EXPECT_EQ(ITC.Actions.at(0).Msg, "Search bones");
  EXPECT_TRUE(ITC.PreActionExecuteFns.empty());
}

TEST(MessageInteractAssemblerTest, InteractingOnlyShowsTheMessage) {
  entt::registry Reg;
  const auto Entity = Reg.create();
  const auto Player = Reg.create();
  rogue::MessageInteractAssembler Asm("Search bones", "Nothing here.");
  Asm.assemble(Reg, Entity);

  EXPECT_EQ(interact(Reg, Entity, Player),
            std::vector<std::string>{"Nothing here."});
  EXPECT_EQ(Reg.alive(), 2) << "Nothing may spawn";
  EXPECT_FALSE(Reg.any_of<rogue::InventoryComp>(Entity));
  EXPECT_FALSE(Reg.any_of<rogue::InventoryComp>(Player));
}

TEST(MessageInteractAssemblerTest, MessageIsShownAsWritten) {
  entt::registry Reg;
  const auto Entity = Reg.create();
  const auto Player = Reg.create();
  rogue::MessageInteractAssembler Asm("Read", "A rune: {heal}");
  Asm.assemble(Reg, Entity);

  EXPECT_EQ(interact(Reg, Entity, Player),
            std::vector<std::string>{"A rune: {heal}"});
}

TEST(MessageInteractAssemblerTest, LoadsFromEntityDatabase) {
  auto ItemDb = rogue::ItemDatabase::load(DataDir / "item_db.json");
  const auto EntityDb =
      rogue::EntityDatabase::load(ItemDb, DataDir / "entity_db.json");
  entt::registry Reg;
  rogue::EntityFactory Factory(Reg, EntityDb);

  const auto Bones = Factory.createEntity(
      EntityDb.getEntityTemplateId("decor_skeletal_remains"));
  const auto Player = Reg.create();

  const auto &ITC = Reg.get<rogue::InteractableComp>(Bones);
  ASSERT_EQ(ITC.Actions.size(), 1);
  EXPECT_EQ(ITC.Actions.at(0).Msg, "Search bones");
  EXPECT_TRUE(ITC.PreActionExecuteFns.empty()) << "A ghost could spawn";
  EXPECT_FALSE(Reg.any_of<rogue::InventoryComp>(Bones)) << "Has loot";
  EXPECT_FALSE(Reg.any_of<rogue::LootInteractComp>(Bones)) << "Has loot";

  EXPECT_EQ(interact(Reg, Bones, Player),
            std::vector<std::string>{"Nothing but old bones."});
  EXPECT_EQ(Reg.alive(), 2) << "Nothing may spawn";
}

} // namespace
