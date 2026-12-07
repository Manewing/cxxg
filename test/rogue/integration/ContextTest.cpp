#include "DataDir.h"
#include <gtest/gtest.h>
#include <rogue/Components/Items.h>
#include <rogue/Context.h>
#include <rogue/ItemDatabase.h>
#include <rogue/ItemEffect.h>

#include <filesystem>

namespace {

TEST(ContextTest, DismantleNeedsOnlyTheItemDatabase) {
  const auto ItemDb =
      rogue::ItemDatabase::load(rogue::test::getDataDir() / "item_db.json");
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
