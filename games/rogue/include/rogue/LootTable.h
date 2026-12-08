#ifndef ROGUE_LOOT_TABLE_H
#define ROGUE_LOOT_TABLE_H

#include <memory>
#include <rogue/Types.h>
#include <vector>

namespace rogue {

class LootContainer {
public:
  struct LootReward {
    ItemProtoId ItId = ItemProtoId(-1);
    unsigned Count = 0;
  };

public:
  virtual ~LootContainer() = default;
  virtual void fillLoot(std::vector<LootReward> &Loot) const = 0;
  std::vector<LootReward> generateLoot() const;
};

inline bool operator==(const LootContainer::LootReward &Lhs,
                       const LootContainer::LootReward &Rhs) noexcept {
  return Lhs.ItId == Rhs.ItId && Lhs.Count == Rhs.Count;
}

class LootItem : public LootContainer {
public:
  LootItem() = delete;
  LootItem(ItemProtoId ItId, unsigned MinCount, unsigned MaxCount);

  ItemProtoId getItemId() const;

  void fillLoot(std::vector<LootReward> &Loot) const final;

private:
  ItemProtoId ItId;
  unsigned MinCount = 0;
  unsigned MaxCount = 0;
};

/// A weighted loot table. Slots with weight -1 always drop, in addition to
/// the rolls. Each roll picks one of the other slots by weight; unless
/// PickAndReturn ("pick_and_return" in the data) is set, a picked slot is
/// not put back, so it drops at most once per opening and a table needs one
/// null slot per roll to be able to drop nothing.
class LootTable : public LootContainer {
public:
  struct LootSlot {
    /// Loot container for the slot, nullptr to indicate no item
    std::shared_ptr<LootContainer> LC = nullptr;

    /// Weight for the slot
    int Weight = 0;
  };

public:
  static std::size_t getSlotForRoll(int Roll,
                                    const std::vector<LootSlot> &Slots);
  static std::size_t rollForSlot(const std::vector<LootSlot> &Slots);

public:
  LootTable();
  explicit LootTable(unsigned NumRolls, const std::vector<LootSlot> &Slots,
                     bool PickAndReturn = false);
  void reset(unsigned NumRolls, const std::vector<LootSlot> &Slots,
             bool PickAndReturn = false);

  inline unsigned getRolls() const { return NumRolls; }
  const std::vector<LootSlot> &getSlots() const;
  const std::vector<LootSlot> &getGuaranteedSlots() const;

  void fillGuaranteedLoot(std::vector<LootReward> &Loot) const;
  void fillLoot(std::vector<LootReward> &Loot) const final;

  void fillLootNoReturns(std::vector<LootReward> &Loot) const;
  void fillLootWithReturns(std::vector<LootReward> &Loot) const;

private:
  unsigned NumRolls = 1;
  std::vector<LootSlot> Slots;
  bool PickAndReturn = false;
  std::vector<LootSlot> GuaranteedSlots;
};

} // namespace rogue

#endif // #ifndef ROGUE_LOOT_TABLE_H
