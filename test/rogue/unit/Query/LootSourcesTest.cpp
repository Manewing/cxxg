#include "ItemsCommon.h"
#include <gtest/gtest.h>
#include <rogue/EntityAssemblers.h>
#include <rogue/EntityDatabase.h>
#include <rogue/ItemDatabase.h>
#include <rogue/Query/LootSources.h>

namespace {

using rogue::ItemProtoId;
using rogue::LootItem;
using rogue::LootTable;
using Names = std::set<std::string>;

std::shared_ptr<LootItem> item(int Id) {
  return std::make_shared<LootItem>(ItemProtoId(Id), 1, 1);
}

/// Tables of a small item database:
///   berries: item 1
///   herbs: item 2, and item 3 always
///   chest: berries or herbs
///   big_chest: chest
///   unused: item 1
class LootTableIndexTest : public ::testing::Test {
public:
  void SetUp() override {
    Db.addLootTable("berries").reset(1, {{item(1), 1}});
    Db.addLootTable("herbs").reset(1, {{item(2), 1}, {item(3), -1}});
    Db.addLootTable("chest").reset(1, {{Db.getLootTable("berries"), 1},
                                       {Db.getLootTable("herbs"), 1},
                                       {nullptr, 1}});
    Db.addLootTable("big_chest").reset(1, {{Db.getLootTable("chest"), 1}});
    Db.addLootTable("unused").reset(1, {{item(1), 1}});
  }

  rogue::ItemDatabase Db;
};

TEST_F(LootTableIndexTest, ReferencesAreTheTablesInTheSlots) {
  const rogue::query::LootTableIndex Index(Db);
  EXPECT_EQ(Index.getReferences("chest"), (Names{"berries", "herbs"}));
  EXPECT_EQ(Index.getReferences("big_chest"), Names{"chest"});
  EXPECT_EQ(Index.getReferences("berries"), Names{});
  EXPECT_THROW(Index.getReferences("missing"), std::out_of_range);
}

TEST_F(LootTableIndexTest, TablesUsingATableThroughOtherTables) {
  const rogue::query::LootTableIndex Index(Db);
  EXPECT_EQ(Index.getTablesUsing("berries"), (Names{"chest", "big_chest"}));
  EXPECT_EQ(Index.getTablesUsing("chest"), Names{"big_chest"});
  EXPECT_EQ(Index.getTablesUsing("big_chest"), Names{});
  EXPECT_EQ(Index.getTablesUsing("missing"), Names{});
}

TEST_F(LootTableIndexTest, TablesDroppingAnItemThroughOtherTables) {
  const rogue::query::LootTableIndex Index(Db);
  EXPECT_EQ(Index.getTablesDropping(ItemProtoId(1)),
            (Names{"berries", "chest", "big_chest", "unused"}));
  EXPECT_EQ(Index.getTablesDropping(ItemProtoId(3)),
            (Names{"herbs", "chest", "big_chest"}))
      << "a slot that always drops counts";
  EXPECT_EQ(Index.getTablesDropping(ItemProtoId(99)), Names{});
}

TEST_F(LootTableIndexTest, ItemsEnhancedFromATable) {
  rogue::ItemPrototype Ring(ItemProtoId(10), "ring", "", rogue::ItemType::Ring,
                            1, {});
  Db.addItemProto(Ring, nullptr, Db.getLootTable("herbs"));
  const rogue::query::LootTableIndex Index(Db);
  EXPECT_EQ(Index.getItemsEnhancedBy("herbs"),
            std::set<ItemProtoId>{ItemProtoId(10)});
  EXPECT_TRUE(Index.getItemsEnhancedBy("berries").empty());
}

TEST_F(LootTableIndexTest, ItemsOfATableThroughOtherTables) {
  const rogue::query::LootTableIndex Index(Db);
  using Ids = std::set<ItemProtoId>;
  EXPECT_EQ(Index.getItems("big_chest"),
            (Ids{ItemProtoId(1), ItemProtoId(2), ItemProtoId(3)}));
  EXPECT_EQ(Index.getItems("herbs"), (Ids{ItemProtoId(2), ItemProtoId(3)}));
  EXPECT_THROW(Index.getItems("missing"), std::out_of_range);
}

/// A chest with a helmet and a sword, knights that get a helmet
class EntityLootTest : public ::testing::Test {
public:
  void SetUp() override {
    ItemDb = Items.createItemDatabase();
    auto Helmet = std::make_shared<LootItem>(Items.HelmetA.ItemId, 1, 1);
    auto Sword = std::make_shared<LootItem>(Items.Sword.ItemId, 1, 1);
    ItemDb.addLootTable("gear").reset(0, {{Helmet, -1}, {Sword, -1}});
    ItemDb.addLootTable("helmet").reset(0, {{Helmet, -1}});
    add("chest", "gear", {"inventory"});
    add("knight", "helmet", {"inventory", "equipment", "auto_equip"});
    add("looted_knight", "helmet",
        {"inventory", "equipment", "auto_equip", "drop_equipment"});
    add("statue", "", {});
  }

  void add(const std::string &Name, const std::string &Table,
           const std::vector<std::string> &Asms) {
    rogue::EntityTemplateInfo Info;
    Info.Name = Name;
    for (const auto &Asm : Asms) {
      if (Asm == "inventory") {
        Info.Assemblers[Asm] =
            std::make_shared<rogue::InventoryCompAssembler>(ItemDb, Table, 0);
      } else if (Asm == "equipment") {
        Info.Assemblers[Asm] =
            std::make_shared<rogue::EquipmentCompAssembler>();
      } else if (Asm == "auto_equip") {
        Info.Assemblers[Asm] = std::make_shared<rogue::AutoEquipAssembler>();
      } else if (Asm == "drop_equipment") {
        Info.Assemblers[Asm] = std::make_shared<rogue::DropEquipAssembler>();
      }
    }
    EntityDb.addEntityTemplate(Info);
  }

  /// Item names with their count over all openings
  std::map<std::string, unsigned> drops(const std::string &Entity,
                                        unsigned Rolls) {
    const auto Stats = rogue::query::simulateEntityLoot(
        EntityDb, EntityDb.getEntityTemplateId(Entity), Rolls);
    EXPECT_EQ(Stats.Rolls, Rolls);
    std::map<std::string, unsigned> Counts;
    for (const auto &ItemStats : Stats.Items) {
      Counts[ItemDb.getItemProto(ItemStats.ItId).Name] = ItemStats.Count;
    }
    return Counts;
  }

  rogue::test::DummyItems Items;
  rogue::ItemDatabase ItemDb;
  rogue::EntityDatabase EntityDb;
};

TEST_F(EntityLootTest, ContainerLeavesItsInventory) {
  EXPECT_EQ(drops("chest", 3),
            (std::map<std::string, unsigned>{{"helmet_a", 3}, {"sword", 3}}));
}

TEST_F(EntityLootTest, EquippedItemsAreNotDropped) {
  // As a creature's built-in claws or plating
  EXPECT_EQ(drops("knight", 3), (std::map<std::string, unsigned>{}));
}

TEST_F(EntityLootTest, DropEquipmentDropsTheEquippedItems) {
  EXPECT_EQ(drops("looted_knight", 3),
            (std::map<std::string, unsigned>{{"helmet_a", 3}}));
}

TEST_F(EntityLootTest, EntityWithoutInventoryDropsNothing) {
  EXPECT_EQ(drops("statue", 2), (std::map<std::string, unsigned>{}));
}

TEST_F(EntityLootTest, DroppedItemsAreThoseOfTheEntitiesTables) {
  ItemDb.addLootTable("unused").reset(
      0, {{std::make_shared<LootItem>(Items.Ring.ItemId, 1, 1), -1}});
  add("base", "<not defined>", {"inventory"});
  EXPECT_EQ(rogue::query::getDroppedItems(ItemDb, EntityDb),
            (std::set<ItemProtoId>{Items.HelmetA.ItemId, Items.Sword.ItemId}))
      << "the ring is in no entity's table, the base names no real table";
}

TEST_F(EntityLootTest, LootTablesOfTheEntitiesWithAnInventory) {
  EXPECT_EQ(rogue::query::getEntityLootTables(EntityDb),
            (std::map<std::string, std::string>{{"chest", "gear"},
                                                {"knight", "helmet"},
                                                {"looted_knight", "helmet"}}));
  EXPECT_EQ(rogue::query::getEntitiesUsing(EntityDb, {"helmet"}),
            (Names{"knight", "looted_knight"}));
  EXPECT_EQ(rogue::query::getEntitiesUsing(EntityDb, {"gear", "helmet"}),
            (Names{"chest", "knight", "looted_knight"}));
  EXPECT_EQ(rogue::query::getEntitiesUsing(EntityDb, {"other"}), Names{});
}

} // namespace
