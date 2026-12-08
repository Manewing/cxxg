#ifndef ROGUE_QUERY_LOOT_STATISTICS_H
#define ROGUE_QUERY_LOOT_STATISTICS_H

#include <map>
#include <rogue/LootTable.h>
#include <vector>

namespace rogue::query {

/// What one item came to over all openings of a loot container
struct LootItemStats {
  ItemProtoId ItId = ItemProtoId(-1);
  /// Items dropped in total
  unsigned Count = 0;
  /// Openings that dropped the item at least once
  unsigned Occurrences = 0;
};

/// The result of opening a loot container many times
struct LootStatistics {
  /// Number of openings
  unsigned Rolls = 0;
  /// Items dropped in total, of all kinds
  unsigned Total = 0;
  /// Every item that dropped, the most dropped first, ties by item id
  std::vector<LootItemStats> Items;

  /// Share of the openings that dropped the item, in percent
  double getChancePercent(const LootItemStats &Stats) const;
  /// Average count when the item drops
  static double getCountPerDrop(const LootItemStats &Stats);
  /// Average count per opening
  double getCountPerRoll(const LootItemStats &Stats) const;
};

/// Collects the rewards of one opening after the other
class LootCounter {
public:
  void add(const std::vector<LootContainer::LootReward> &Rewards);
  LootStatistics get() const;

private:
  unsigned Rolls = 0;
  unsigned Total = 0;
  std::map<ItemProtoId, LootItemStats> ById;
};

/// Opens \p LC \p Rolls times with the global random generator
LootStatistics simulateLoot(const LootContainer &LC, unsigned Rolls);

} // namespace rogue::query

#endif // #ifndef ROGUE_QUERY_LOOT_STATISTICS_H
