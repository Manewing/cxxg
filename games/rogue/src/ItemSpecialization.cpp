#include <rogue/Components/Buffs.h>
#include <rogue/ItemEffect.h>
#include <rogue/ItemEffectImpl.h>
#include <rogue/ItemPrototype.h>
#include <rogue/ItemSpecialization.h>
#include <rogue/Random.h>

namespace rogue {

std::shared_ptr<ItemEffect> StatsBuffSpecialization::createEffect() const {
  // Compute points to spent
  assert(MinPoints <= MaxPoints);
  StatPoint Points = random::uniformInt(MinPoints, MaxPoints);

  StatPoints Stats;
  auto AllStats = Stats.all();

  // Distribute points
  while (Points-- > 0) {
    auto *Stat =
        AllStats[random::uniformInt<std::size_t>(0, AllStats.size() - 1)];
    *Stat += 1;
  }

  StatsBuffComp Buff;
  Buff.Bonus = Stats;
  return std::make_shared<StatsBuffEffect>(Buff);
}

void ItemSpecializations::addSpecialization(
    EffectAttributes Attributes, std::shared_ptr<ItemSpecialization> Spec) {
  Generators.push_back({Attributes, std::move(Spec)});
}

std::shared_ptr<ItemPrototype>
ItemSpecializations::actualize(const ItemPrototype &Proto) const {
  std::vector<EffectInfo> AllEffects;
  AllEffects.reserve(Generators.size());
  for (const auto &Gen : Generators) {
    AllEffects.push_back({Gen.Attributes, Gen.Specialization->createEffect()});
  }
  return std::make_shared<ItemPrototype>(Proto.ItemId, Proto.Name,
                                         Proto.Description, Proto.Type,
                                         Proto.MaxStackSize, AllEffects);
}

} // namespace rogue
