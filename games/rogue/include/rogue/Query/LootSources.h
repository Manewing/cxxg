#ifndef ROGUE_QUERY_LOOT_SOURCES_H
#define ROGUE_QUERY_LOOT_SOURCES_H

#include <map>
#include <rogue/Query/LootStatistics.h>
#include <rogue/Types.h>
#include <set>
#include <string>

namespace rogue {
class EntityDatabase;
class ItemDatabase;
struct EntityTemplateId;
} // namespace rogue

namespace rogue::query {

/// Which loot table refers to which other tables and items, and which items
/// roll their enhancements from it, to look up where an item or a table is
/// used. Slots that always drop (weight -1) count too.
class LootTableIndex {
public:
  explicit LootTableIndex(const ItemDatabase &ItemDb);

  /// The tables \p Table refers to in its slots, throws std::out_of_range for
  /// an unknown table
  const std::set<std::string> &getReferences(const std::string &Table) const;

  /// The tables that refer to \p Table, directly or through other tables
  std::set<std::string> getTablesUsing(const std::string &Table) const;

  /// The tables that can drop \p ItId, directly or through other tables
  std::set<std::string> getTablesDropping(ItemProtoId ItId) const;

  /// The items that roll their enhancements from \p Table
  std::set<ItemProtoId> getItemsEnhancedBy(const std::string &Table) const;

  /// The items \p Table can drop, also through other tables, throws
  /// std::out_of_range for an unknown table
  std::set<ItemProtoId> getItems(const std::string &Table) const;

private:
  std::map<std::string, std::set<std::string>> References;
  std::map<std::string, std::set<ItemProtoId>> Items;
  std::map<std::string, std::set<ItemProtoId>> EnhancedItems;
};

/// The loot table of each entity template with an inventory, by template name
std::map<std::string, std::string>
getEntityLootTables(const EntityDatabase &EntityDb);

/// The items any entity's loot table can drop, also through other tables. A
/// base template can name a table that does not exist; it is never placed
/// and is skipped.
std::set<ItemProtoId> getDroppedItems(const ItemDatabase &ItemDb,
                                      const EntityDatabase &EntityDb);

/// The entities whose loot table is one of \p Tables, by template name
std::set<std::string> getEntitiesUsing(const EntityDatabase &EntityDb,
                                       const std::set<std::string> &Tables);

/// Creates the entity \p Rolls times as the game does and counts what it
/// leaves to the player: a container its inventory, a creature what it drops
/// on its death (takeDropInventory()), without built-in equipment
LootStatistics simulateEntityLoot(const EntityDatabase &EntityDb,
                                  EntityTemplateId Id, unsigned Rolls);

} // namespace rogue::query

#endif // #ifndef ROGUE_QUERY_LOOT_SOURCES_H
