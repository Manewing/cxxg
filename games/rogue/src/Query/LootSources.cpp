#include <entt/entt.hpp>
#include <rogue/EntityAssemblers.h>
#include <rogue/EntityDatabase.h>
#include <rogue/ItemDatabase.h>
#include <rogue/Query/LootSources.h>
#include <rogue/Systems/DeathSystem.h>

namespace rogue::query {

LootTableIndex::LootTableIndex(const ItemDatabase &ItemDb) {
  // Slots hold the tables they refer to, not their names
  std::map<const LootContainer *, std::string> NamesByTable;
  for (const auto &[Name, Table] : ItemDb.getLootTables()) {
    NamesByTable[Table.get()] = Name;
  }
  for (const auto &[Name, Table] : ItemDb.getLootTables()) {
    auto &Refs = References[Name];
    auto &TableItems = Items[Name];
    for (const auto *Slots :
         {&Table->getSlots(), &Table->getGuaranteedSlots()}) {
      for (const auto &Slot : *Slots) {
        if (const auto *Item = dynamic_cast<const LootItem *>(Slot.LC.get())) {
          TableItems.insert(Item->getItemId());
        } else if (Slot.LC) {
          Refs.insert(NamesByTable.at(Slot.LC.get()));
        }
      }
    }
  }
}

const std::set<std::string> &
LootTableIndex::getReferences(const std::string &Table) const {
  return References.at(Table);
}

std::set<std::string>
LootTableIndex::getTablesUsing(const std::string &Table) const {
  // Walks up from the table, the set of found tables also ends cycles
  std::set<std::string> Using;
  std::vector<std::string> Open = {Table};
  while (!Open.empty()) {
    const auto Current = Open.back();
    Open.pop_back();
    for (const auto &[Name, Refs] : References) {
      if (Refs.count(Current) && Using.insert(Name).second) {
        Open.push_back(Name);
      }
    }
  }
  return Using;
}

std::set<std::string>
LootTableIndex::getTablesDropping(ItemProtoId ItId) const {
  std::set<std::string> Dropping;
  for (const auto &[Name, TableItems] : Items) {
    if (TableItems.count(ItId)) {
      Dropping.insert(Name);
      const auto Using = getTablesUsing(Name);
      Dropping.insert(Using.begin(), Using.end());
    }
  }
  return Dropping;
}

std::map<std::string, std::string>
getEntityLootTables(const EntityDatabase &EntityDb) {
  std::map<std::string, std::string> Tables;
  for (const auto &Info : EntityDb.getEntityTemplates()) {
    if (const auto *Inv = Info.getOrNull<InventoryCompAssembler>("inventory")) {
      Tables[Info.Name] = Inv->getLootTable();
    }
  }
  return Tables;
}

std::set<std::string> getEntitiesUsing(const EntityDatabase &EntityDb,
                                       const std::set<std::string> &Tables) {
  std::set<std::string> Entities;
  for (const auto &[Entity, Table] : getEntityLootTables(EntityDb)) {
    if (Tables.count(Table)) {
      Entities.insert(Entity);
    }
  }
  return Entities;
}

LootStatistics simulateEntityLoot(const EntityDatabase &EntityDb,
                                  EntityTemplateId Id, unsigned Rolls) {
  LootCounter Counter;
  entt::registry Reg;
  EntityFactory Factory(Reg, EntityDb);
  for (unsigned I = 0; I < Rolls; ++I) {
    const auto Entity = Factory.createEntity(Id);
    const auto Drop = takeDropInventory(Reg, Entity);
    std::vector<LootContainer::LootReward> Rewards;
    for (const auto &It : Drop.getItems()) {
      Rewards.push_back({It.getId(), static_cast<unsigned>(It.StackSize)});
    }
    Counter.add(Rewards);
    Reg.destroy(Entity);
  }
  return Counter.get();
}

} // namespace rogue::query
