#include <algorithm>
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

void LootCounter::add(const std::vector<LootContainer::LootReward> &Rewards) {
  ++Rolls;
  // An item can be in one opening's rewards more than once
  std::set<ItemProtoId> Seen;
  for (const auto &Reward : Rewards) {
    auto &ItemStats = ById[Reward.ItId];
    ItemStats.ItId = Reward.ItId;
    ItemStats.Count += Reward.Count;
    if (Seen.insert(Reward.ItId).second) {
      ++ItemStats.Occurrences;
    }
    Total += Reward.Count;
  }
}

LootStatistics LootCounter::get() const {
  LootStatistics Stats;
  Stats.Rolls = Rolls;
  Stats.Total = Total;
  for (const auto &[Id, ItemStats] : ById) {
    Stats.Items.push_back(ItemStats);
  }
  std::stable_sort(
      Stats.Items.begin(), Stats.Items.end(),
      [](const auto &Lhs, const auto &Rhs) { return Lhs.Count > Rhs.Count; });
  return Stats;
}

LootStatistics simulateLoot(const LootContainer &LC, unsigned Rolls) {
  LootCounter Counter;
  for (unsigned I = 0; I < Rolls; ++I) {
    Counter.add(LC.generateLoot());
  }
  return Counter.get();
}

} // namespace rogue::query
