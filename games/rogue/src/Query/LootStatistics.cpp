#include <algorithm>
#include <map>
#include <rogue/Query/LootStatistics.h>
#include <set>

namespace rogue::query {

double LootStatistics::getChancePercent(const LootItemStats &Stats) const {
  return Rolls == 0 ? 0.0 : 100.0 * Stats.Occurrences / Rolls;
}

double LootStatistics::getCountPerDrop(const LootItemStats &Stats) {
  return Stats.Occurrences == 0
             ? 0.0
             : static_cast<double>(Stats.Count) / Stats.Occurrences;
}

double LootStatistics::getCountPerRoll(const LootItemStats &Stats) const {
  return Rolls == 0 ? 0.0 : static_cast<double>(Stats.Count) / Rolls;
}

LootStatistics simulateLoot(const LootContainer &LC, unsigned Rolls) {
  LootStatistics Stats;
  Stats.Rolls = Rolls;
  std::map<ItemProtoId, LootItemStats> ById;
  for (unsigned I = 0; I < Rolls; ++I) {
    // An item can be in one opening's rewards more than once
    std::set<ItemProtoId> Seen;
    for (const auto &Reward : LC.generateLoot()) {
      auto &ItemStats = ById[Reward.ItId];
      ItemStats.ItId = Reward.ItId;
      ItemStats.Count += Reward.Count;
      if (Seen.insert(Reward.ItId).second) {
        ++ItemStats.Occurrences;
      }
      Stats.Total += Reward.Count;
    }
  }
  for (const auto &[Id, ItemStats] : ById) {
    Stats.Items.push_back(ItemStats);
  }
  std::stable_sort(
      Stats.Items.begin(), Stats.Items.end(),
      [](const auto &Lhs, const auto &Rhs) { return Lhs.Count > Rhs.Count; });
  return Stats;
}

} // namespace rogue::query
