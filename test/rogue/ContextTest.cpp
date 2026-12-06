#include <gtest/gtest.h>
#include <rogue/Components/Items.h>
#include <rogue/Context.h>
#include <rogue/CraftingDatabase.h>
#include <rogue/CraftingHandler.h>
#include <rogue/EntityDatabase.h>
#include <rogue/EventHub.h>
#include <rogue/ItemDatabase.h>
#include <rogue/ItemEffect.h>
#include <rogue/LevelDatabase.h>

#ifndef ROGUE_DATA_DIR
#error "ROGUE_DATA_DIR must point to the build data directory of rogue"
#endif

namespace {

TEST(ContextTest, GetServiceReturnsTheRegisteredService) {
  entt::registry Reg;
  rogue::EventHub Hub;
  rogue::setService(Reg, Hub);

  EXPECT_EQ(&rogue::getService<rogue::EventHub>(Reg), &Hub);
  EXPECT_EQ(rogue::findService<rogue::EventHub>(Reg), &Hub);
}

TEST(ContextTest, MutableServiceCanBeUsedAsConst) {
  entt::registry Reg;
  rogue::EventHub Hub;
  rogue::setService(Reg, Hub);

  EXPECT_EQ(&rogue::getService<const rogue::EventHub>(Reg), &Hub);
}

TEST(ContextTest, ConstServiceIsNotAvailableAsMutable) {
  entt::registry Reg;
  rogue::ItemDatabase ItemDb;
  rogue::setService<const rogue::ItemDatabase>(Reg, ItemDb);

  EXPECT_EQ(&rogue::getService<const rogue::ItemDatabase>(Reg), &ItemDb);
  EXPECT_EQ(rogue::findService<rogue::ItemDatabase>(Reg), nullptr);
  EXPECT_THROW(rogue::getService<rogue::ItemDatabase>(Reg), std::out_of_range);
}

TEST(ContextTest, MissingServiceThrowsWithItsName) {
  entt::registry Reg;
  EXPECT_EQ(rogue::findService<const rogue::ItemDatabase>(Reg), nullptr);
  try {
    rogue::getService<const rogue::ItemDatabase>(Reg);
    FAIL() << "Expected a missing service to throw";
  } catch (const std::out_of_range &E) {
    EXPECT_NE(std::string(E.what()).find("ItemDatabase"), std::string::npos)
        << E.what();
  }
}

TEST(ContextTest, SetServiceReplacesTheService) {
  entt::registry Reg;
  rogue::EventHub HubA, HubB;
  rogue::setService(Reg, HubA);
  rogue::setService(Reg, HubB);
  EXPECT_EQ(&rogue::getService<rogue::EventHub>(Reg), &HubB);
}

TEST(ContextTest, InstallRegistersEveryService) {
  rogue::EventHub Hub;
  rogue::ItemDatabase ItemDb;
  rogue::EntityDatabase EntityDb;
  rogue::LevelDatabase LevelDb;
  rogue::CraftingDatabase CraftingDb;
  rogue::CraftingHandler Crafter;
  const rogue::GameContext Ctx{Hub,     ItemDb,     EntityDb,
                               LevelDb, CraftingDb, Crafter};

  entt::registry Reg;
  Ctx.install(Reg);

  EXPECT_EQ(&rogue::getService<rogue::EventHub>(Reg), &Hub);
  EXPECT_EQ(&rogue::getService<const rogue::ItemDatabase>(Reg), &ItemDb);
  EXPECT_EQ(&rogue::getService<const rogue::EntityDatabase>(Reg), &EntityDb);
  EXPECT_EQ(&rogue::getService<const rogue::LevelDatabase>(Reg), &LevelDb);
  EXPECT_EQ(&rogue::getService<const rogue::CraftingDatabase>(Reg),
            &CraftingDb);
  EXPECT_EQ(&rogue::getService<const rogue::CraftingHandler>(Reg), &Crafter);

  // The databases are read-only while the game runs
  EXPECT_EQ(rogue::findService<rogue::ItemDatabase>(Reg), nullptr);
  EXPECT_EQ(rogue::findService<rogue::CraftingDatabase>(Reg), nullptr);
}

TEST(ContextTest, DismantleNeedsOnlyTheItemDatabase) {
  const auto ItemDb = rogue::ItemDatabase::load(
      std::filesystem::path(ROGUE_DATA_DIR) / "item_db.json");
  const auto ScrapId = ItemDb.getItemId("Leather Scrap");

  entt::registry Reg;
  rogue::setService(Reg, ItemDb);
  const auto Entity = Reg.create();
  auto &Inv = Reg.emplace<rogue::InventoryComp>(Entity).Inv;

  rogue::DismantleEffect Effect({{ScrapId, 2, "Leather Scrap"}});
  ASSERT_TRUE(Effect.canApplyTo(Entity, Entity, Reg));
  Effect.applyTo(Entity, Entity, Reg);
  EXPECT_EQ(Inv.getItemCount(ScrapId), 2);
}

} // namespace
