#include "DataDir.h"
#include <gtest/gtest.h>
#include <rogue/Components/Items.h>
#include <rogue/Components/Player.h>
#include <rogue/EntityDatabase.h>
#include <rogue/Event.h>
#include <rogue/EventHub.h>
#include <rogue/ItemDatabase.h>
#include <rogue/TextMarkup.h>

#include <filesystem>
#include <string>
#include <vector>

namespace {

const std::filesystem::path DataDir = rogue::test::getDataDir();

class MessageListener {
public:
  void onPlayerInfoMessageEvent(const rogue::PlayerInfoMessageEvent &E) {
    Messages.push_back(rogue::markup::toPlainText(E.Message.str()));
  }

  /// The messages as the player reads them
  std::vector<std::string> Messages;
};

/// Entities created from the game's own data
class EntitiesTest : public ::testing::Test {
public:
  void SetUp() override {
    ItemDb = rogue::ItemDatabase::load(DataDir / "item_db.json");
    EntityDb = rogue::EntityDatabase::load(ItemDb, DataDir / "entity_db.json");
  }

  entt::entity create(const std::string &Name) {
    rogue::EntityFactory Factory(Reg, EntityDb);
    return Factory.createEntity(EntityDb.getEntityTemplateId(Name));
  }

  /// Runs what interacting with \p Entity runs, returns the messages
  std::vector<std::string> interact(entt::entity Entity, entt::entity Player) {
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

  rogue::ItemDatabase ItemDb;
  rogue::EntityDatabase EntityDb;
  entt::registry Reg;
};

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

} // namespace
