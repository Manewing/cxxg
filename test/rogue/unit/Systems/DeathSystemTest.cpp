#include "ItemsCommon.h"
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <rogue/Components/Combat.h>
#include <rogue/Components/Items.h>
#include <rogue/Components/Stats.h>
#include <rogue/Event.h>
#include <rogue/EventHub.h>
#include <rogue/Systems/DeathSystem.h>
#include <string>
#include <vector>

namespace {

class EventListener {
public:
  virtual void onEntityDiedEvent(const rogue::EntityDiedEvent &) = 0;
};

class EventListenerMock : public EventListener {
public:
  MOCK_METHOD(void, onEntityDiedEvent, (const rogue::EntityDiedEvent &E),
              (final));
};

TEST(DeathSystemTest, CheckEmptyContainersAreRemoved) {
  entt::registry Reg;
  rogue::DeathSystem DS(Reg);

  entt::entity Et = Reg.create();
  Reg.emplace<rogue::InventoryComp>(Et);
  rogue::LootInteractComp LIC;
  LIC.IsPersistent = false;
  LIC.IsLooted = true;
  Reg.emplace<rogue::LootInteractComp>(Et, LIC);
  DS.update(rogue::System::UpdateType::NoTick);
  EXPECT_FALSE(Reg.valid(Et))
      << "Expect not yet looted empty containers not to be removed";

  Et = Reg.create();
  LIC.IsLooted = false;
  Reg.emplace<rogue::InventoryComp>(Et);
  Reg.emplace<rogue::LootInteractComp>(Et, LIC);
  DS.update(rogue::System::UpdateType::NoTick);
  EXPECT_TRUE(Reg.valid(Et)) << "Expect looted empty containers to be removed";

  Et = Reg.create();
  LIC.IsLooted = true;
  Reg.emplace<rogue::InventoryComp>(Et);
  Reg.emplace<rogue::LootInteractComp>(Et, LIC);
  auto &HC = Reg.emplace<rogue::HealthComp>(Et);
  ASSERT_FALSE(HC.isDead());
  DS.update(rogue::System::UpdateType::NoTick);
  EXPECT_TRUE(Reg.valid(Et)) << "Expect non-dead entities not to be removed";

  Reg.erase<rogue::HealthComp>(Et);
  DS.update(rogue::System::UpdateType::Tick);
  EXPECT_FALSE(Reg.valid(Et));

  Et = Reg.create();
  Reg.emplace<rogue::InventoryComp>(Et);
  LIC.IsPersistent = true;
  Reg.emplace<rogue::LootInteractComp>(Et, LIC);
  DS.update(rogue::System::UpdateType::NoTick);
  EXPECT_TRUE(Reg.valid(Et));
}

TEST(DeathSystemTest, ReapDeadEntities) {
  entt::registry Reg;
  rogue::EventHub Hub;
  rogue::DeathSystem DS(Reg);
  DS.setEventHub(&Hub);

  entt::entity Et = Reg.create();
  auto &HC = Reg.emplace<rogue::HealthComp>(Et);
  ASSERT_FALSE(HC.isDead());
  DS.update(rogue::System::UpdateType::NoTick);
  EXPECT_TRUE(Reg.valid(Et));

  EventListenerMock Listener;
  Hub.subscribe(Listener, &EventListenerMock::onEntityDiedEvent);
  EXPECT_CALL(Listener, onEntityDiedEvent(rogue::EntityDiedEvent{{}, Et, &Reg}))
      .Times(1);

  HC.Value = 0;
  DS.update(rogue::System::UpdateType::NoTick);
  EXPECT_FALSE(Reg.valid(Et));
}

TEST(DeathSystemTest, ReapDeadEntitiesUpdateCombatComps) {
  entt::registry Reg;
  rogue::DeathSystem DS(Reg);

  entt::entity Et = Reg.create();
  Reg.emplace<rogue::HealthComp>(Et).Value = 0;
  Reg.emplace<rogue::CombatTargetComp>(Et).Attacker = entt::null;
  DS.update(rogue::System::UpdateType::NoTick);
  EXPECT_FALSE(Reg.valid(Et));

  Et = Reg.create();
  entt::entity AtEt = Reg.create();
  Reg.emplace<rogue::HealthComp>(Et).Value = 0;
  Reg.emplace<rogue::CombatTargetComp>(Et).Attacker = AtEt;
  DS.update(rogue::System::UpdateType::NoTick);
  EXPECT_FALSE(Reg.valid(Et));

  Et = Reg.create();
  Reg.emplace<rogue::HealthComp>(Et).Value = 0;
  Reg.emplace<rogue::CombatTargetComp>(Et).Attacker = AtEt;
  Reg.emplace<rogue::CombatAttackComp>(AtEt).Target = Et;
  DS.update(rogue::System::UpdateType::NoTick);
  EXPECT_FALSE(Reg.valid(Et));
  EXPECT_FALSE(Reg.any_of<rogue::CombatAttackComp>(AtEt));
}

TEST(DeathSystemTest, ReapDeadEntitiesDrops) {
  // TODO
}

std::vector<std::string> getNames(const rogue::Inventory &Inv) {
  std::vector<std::string> Names;
  for (const auto &It : Inv.getItems()) {
    Names.push_back(It.getName());
  }
  return Names;
}

/// An entity with a sword in its inventory and a helmet equipped
entt::entity createArmedEntity(entt::registry &Reg,
                               const rogue::test::DummyItems &Items) {
  const auto Et = Reg.create();
  Reg.emplace<rogue::InventoryComp>(Et).Inv.addItem(rogue::Item(Items.Sword));
  Reg.emplace<rogue::EquipmentComp>(Et).Equip.equip(rogue::Item(Items.HelmetA),
                                                    Et, Reg);
  return Et;
}

TEST(DeathSystemTest, DropIsTheInventoryWithoutTheEquipment) {
  // Built-in items, like claws, stay with the creature
  rogue::test::DummyItems Items;
  entt::registry Reg;
  const auto Et = createArmedEntity(Reg, Items);
  EXPECT_EQ(getNames(rogue::takeDropInventory(Reg, Et)),
            std::vector<std::string>{"sword"});
}

TEST(DeathSystemTest, DropEquipmentAddsTheEquipmentToTheDrop) {
  rogue::test::DummyItems Items;
  entt::registry Reg;
  const auto Et = createArmedEntity(Reg, Items);
  Reg.emplace<rogue::DropEquipmentComp>(Et);
  EXPECT_EQ(getNames(rogue::takeDropInventory(Reg, Et)),
            (std::vector<std::string>{"sword", "helmet_a"}));
}

TEST(DeathSystemTest, EntityWithoutItemsDropsNothing) {
  entt::registry Reg;
  const auto Et = Reg.create();
  Reg.emplace<rogue::DropEquipmentComp>(Et);
  EXPECT_TRUE(rogue::takeDropInventory(Reg, Et).empty());
}

} // namespace
