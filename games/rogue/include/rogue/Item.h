#ifndef ROGUE_ITEM_H
#define ROGUE_ITEM_H

#include <array>
#include <entt/entt.hpp>
#include <memory>
#include <optional>
#include <rogue/EffectInfo.h>
#include <rogue/ItemType.h>
#include <rogue/TextMarkup.h>
#include <string>
#include <vector>

namespace rogue {
class ItemPrototype;
}

namespace rogue {

class Item {
public:
  explicit Item(
      const ItemPrototype &Proto, int StackSize = 1,
      const std::shared_ptr<const ItemPrototype> &Specialization = nullptr,
      bool SpecOverrides = false);
  virtual ~Item() = default;

  ItemProtoId getId() const;
  const std::string &getName() const;
  std::string getQualifierName() const;
  std::string getDescription() const;
  ItemType getType() const;
  int getMaxStackSize() const;
  const std::optional<ItemType> &getEnhanceFilterType() const;

  std::vector<EffectInfo> getAllEffects() const;

  bool hasEffect(CapabilityFlags Flags, bool AllowNull = false,
                 bool AllowRemove = false) const;

  CapabilityFlags getCapabilityFlags() const;

  /// Returns true if other Item has same prototype and specialization
  bool isSameKind(const Item &Other) const;

  bool canApplyTo(const entt::entity &SrcEt, const entt::entity &DstEt,
                  entt::registry &Reg, CapabilityFlags Flags) const;
  void applyTo(const entt::entity &SrcEt, const entt::entity &DstEt,
               entt::registry &Reg, CapabilityFlags Flags) const;
  bool canRemoveFrom(const entt::entity &SrcEt, const entt::entity &DstEt,
                     entt::registry &Reg, CapabilityFlags Flags) const;
  void removeFrom(const entt::entity &SrcEt, const entt::entity &DstEt,
                  entt::registry &Reg, CapabilityFlags Flags) const;

  const ItemPrototype &getProto() const;
  const std::shared_ptr<const ItemPrototype> &getSpecialization() const;

  bool doesSpecOverride() const { return SpecOverrides; }

public:
  int StackSize = 1;

private:
  const ItemPrototype *Proto = nullptr;
  std::shared_ptr<const ItemPrototype> Specialization = nullptr;
  bool SpecOverrides = false;
};

/// Returns the tag of the color of items of the type: quest, equipment,
/// consumable or crafting, in this order. None for other types.
std::optional<markup::Tag> getItemTag(ItemType Type);

/// Returns the tag of the item's color: its quality if it is equipment with
/// more than one equipment or skill effect, or a consumable crafting base with
/// more than one use effect, otherwise the tag of its type
std::optional<markup::Tag> getItemTag(const Item &It);

/// Returns the item's name in the tag of its color, for messages
std::string getItemNameMarkup(const Item &It);

} // namespace rogue

#endif // #ifndef ROGUE_ITEM_H
