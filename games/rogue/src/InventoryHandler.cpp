#include <algorithm>
#include <limits>
#include <map>
#include <rogue/Components/Combat.h>
#include <rogue/Components/Entity.h>
#include <rogue/Components/Items.h>
#include <rogue/Components/Player.h>
#include <rogue/Components/Transform.h>
#include <rogue/Components/Visual.h>
#include <rogue/Context.h>
#include <rogue/CraftingHandler.h>
#include <rogue/Equipment.h>
#include <rogue/Event.h>
#include <rogue/Inventory.h>
#include <rogue/InventoryHandler.h>
#include <rogue/ItemEffect.h>
#include <rogue/TextMarkup.h>
#include <sstream>

namespace rogue {

namespace {
/// Returns the tagged name of the entity for messages
std::string getNameOrNone(const entt::registry &Reg, entt::entity Entity) {
  if (Reg.any_of<NameComp>(Entity)) {
    return markup::tagged(markup::Tag::Name, Reg.get<NameComp>(Entity).Name);
  }
  return "<none>";
}
} // namespace

InventoryHandler::InventoryHandler(entt::entity Entity, entt::registry &Reg,
                                   const CraftingHandler &Crafter)
    : Entity(Entity), Reg(Reg), Crafter(Crafter) {
  refresh();
}

void InventoryHandler::refresh() {
  if (auto *InvComp = Reg.try_get<InventoryComp>(Entity)) {
    Inv = &InvComp->Inv;
  }
  if (auto *EquipComp = Reg.try_get<EquipmentComp>(Entity)) {
    Equip = &EquipComp->Equip;
  }
  IsPlayer = Reg.any_of<PlayerComp>(Entity);
}

bool InventoryHandler::tryUnequip(ItemType Type) {
  // Nothing can be unequipped if there is no equipment or inventory
  if (!Inv || !Equip) {
    return false;
  }

  // Check if there is an item equipped for the given type
  if (!Equip->isEquipped(Type)) {
    return false;
  }

  // Try unequip any already equipped item first
  if (auto EquipItOrNone = Equip->tryUnequip(Type, Entity, Reg)) {
    if (IsPlayer) {
      publish(PlayerInfoMessageEvent()
              << "Unequip " + getItemNameMarkup(*Equip->getSlot(Type).It) +
                     " from " + getNameOrNone(Reg, Entity));
    }
    Inv->addItem(*EquipItOrNone);
    return true;
  }

  if (IsPlayer) {
    publish(PlayerInfoMessageEvent()
            << "Can not unequip " +
                   getItemNameMarkup(*Equip->getSlot(Type).It) + " from " +
                   getNameOrNone(Reg, Entity));
  }

  return false;
}

bool InventoryHandler::tryEquipItem(std::size_t InvItemIdx) {
  // Nothing can be equipped if there is no equipment or inventory
  if (!Inv || !Equip) {
    return false;
  }
  // Copy item we may change the inventory and invalidate the reference
  const auto ItCopy = Inv->getItem(InvItemIdx);

  // Try unequip any already equipped item first
  tryUnequip(ItCopy.getType());

  // Try equipping the item on the entity, this may not work because it does
  // not allow the item to be equipped or a slot is already occupied the item
  // can not be unequipped from that slot
  if (!Equip->canEquip(ItCopy, Entity, Reg)) {
    if (IsPlayer) {
      publish(PlayerInfoMessageEvent()
              << "Can not equip " + getItemNameMarkup(ItCopy) + " on " +
                     getNameOrNone(Reg, Entity));
    }
    return false;
  }

  if (IsPlayer) {
    publish(PlayerInfoMessageEvent() << "Equip " + getItemNameMarkup(ItCopy) +
                                            " on " +
                                            getNameOrNone(Reg, Entity));
  }

  Equip->equip(Inv->takeItem(InvItemIdx, /*Count=*/1), Entity, Reg);

  return true;
}

bool InventoryHandler::tryDropItem(std::size_t InvItemIdx) {
  // Nothing can be dropped if there is no inventory
  if (!Inv) {
    return false;
  }

  // Get position component can not drop item if entity has no position
  auto *PC = Reg.try_get<PositionComp>(Entity);
  if (!PC) {
    return false;
  }

  // Take item and create drop entity
  auto It = Inv->takeItem(InvItemIdx);
  if (IsPlayer) {
    publish(PlayerInfoMessageEvent() << getNameOrNone(Reg, Entity)
                                     << " dropped " + getItemNameMarkup(It));
  }
  Inventory DropInv;
  DropInv.addItem(std::move(It));
  createDropEntity(Reg, PC->Pos, DropInv);

  return true;
}

bool InventoryHandler::tryDismantleItem(std::size_t InvItemIdx) {
  // Nothing can be dismantled if there is no inventory
  if (!Inv) {
    return false;
  }

  // Collect what the item dismantles into before it is taken
  std::stringstream Results;
  const char *Sep = "";
  for (const auto &Result : getDismantleResults(Inv->getItem(InvItemIdx))) {
    Results << Sep << Result.Amount << "x " << markup::escape(Result.Name);
    Sep = ", ";
  }

  auto ItOrNone = Inv->applyItemTo(InvItemIdx, CapabilityFlags::Dismantle,
                                   Entity, Entity, Reg);
  if (ItOrNone) {
    if (IsPlayer) {
      PlayerInfoMessageEvent Msg;
      Msg << "Dismantled " << getItemNameMarkup(*ItOrNone);
      if (!Results.str().empty()) {
        Msg << " into " << Results.str();
      }
      publish(Msg);
    }
    return true;
  }

  if (IsPlayer) {
    publish(PlayerInfoMessageEvent()
            << "Cannot dismantle " +
                   getItemNameMarkup(Inv->getItem(InvItemIdx)) + " for " +
                   getNameOrNone(Reg, Entity));
  }

  return false;
}

bool InventoryHandler::tryUseItem(std::size_t InvItemIdx) {
  return tryUseItemOnTarget(InvItemIdx, Entity);
}

bool InventoryHandler::tryUseItemOnTarget(std::size_t InvItemIdx,
                                          entt::entity TargetEt) {
  // Nothing can be used if there is no inventory
  if (!Inv || !Reg.valid(TargetEt)) {
    return false;
  }
  const auto &It = Inv->getItem(InvItemIdx);
  if (!It.hasEffect(CapabilityFlags::UseOn)) {
    if (IsPlayer) {
      publish(PlayerInfoMessageEvent()
              << getItemNameMarkup(It) << " does not have a use effect");
    }
    return false;
  }

  const auto FlagsSelf = CapabilityFlags::UseOn | CapabilityFlags::Self;
  const auto FlagsAdj = CapabilityFlags::UseOn | CapabilityFlags::Adjacent;
  const auto FlagsRanged = CapabilityFlags::UseOn | CapabilityFlags::Ranged;

  if (Entity != TargetEt && !It.canApplyTo(Entity, TargetEt, Reg, FlagsAdj) &&
      !It.canApplyTo(Entity, TargetEt, Reg, FlagsRanged)) {
    if (IsPlayer && Reg.any_of<NameComp>(TargetEt)) {
      std::stringstream SS;
      SS << "Can not use " << getItemNameMarkup(It) << " on "
         << getNameOrNone(Reg, TargetEt);
      publish(PlayerInfoMessageEvent() << SS.str());
    }
    return false;
  }

  if (!It.canApplyTo(Entity, TargetEt, Reg, CapabilityFlags::UseOn)) {
    if (IsPlayer && Reg.any_of<NameComp>(TargetEt)) {
      std::stringstream SS;
      SS << "Can not use " << getItemNameMarkup(It) << " on "
         << getNameOrNone(Reg, TargetEt);
      publish(PlayerInfoMessageEvent() << SS.str());
    }
    return false;
  }

  It.applyTo(Entity, Entity, Reg, FlagsSelf);
  It.applyTo(Entity, TargetEt, Reg, FlagsAdj);
  It.applyTo(Entity, TargetEt, Reg, FlagsRanged);

  if (IsPlayer && Reg.any_of<NameComp>(TargetEt)) {
    std::stringstream SS;
    SS << "Used " << getItemNameMarkup(It) << " on "
       << getNameOrNone(Reg, TargetEt);
    publish(PlayerInfoMessageEvent() << SS.str());
  }

  Inv->takeItem(InvItemIdx, /*Count=*/1);

  return true;
}

bool InventoryHandler::tryUseSkill(ItemType SlotType) {
  return tryUseSkillOnTarget(SlotType, Entity);
}

void InventoryHandler::handleCanNotUseSkill(entt::entity TargetEt,
                                            Item const &It) {
  if (IsPlayer) {
    std::stringstream SS;
    SS << "Can not use skill ";
    for (const auto &Info : It.getAllEffects()) {
      if (Info.Attributes.Flags.is(CapabilityFlags::Skill)) {
        SS << markup::escape(Info.Effect->getName()) << " ";
      }
    }
    SS << "of " << getItemNameMarkup(It) << " on "
       << getNameOrNone(Reg, TargetEt);
    publish(PlayerInfoMessageEvent() << SS.str());
  }
}

bool InventoryHandler::tryUseSkillOnTarget(ItemType SlotType,
                                           entt::entity TargetEt) {
  // Nothing can be used if there is no equipment
  if (!Equip || !Reg.valid(TargetEt)) {
    return false;
  }

  const auto &Slot = Equip->getSlot(SlotType);
  if (!Slot.It) {
    return false;
  }
  const auto &It = *Slot.It;

  const auto FlagsSelf = CapabilityFlags::Skill | CapabilityFlags::Self;
  const auto FlagsAdj = CapabilityFlags::Skill | CapabilityFlags::Adjacent;
  const auto FlagsRanged = CapabilityFlags::Skill | CapabilityFlags::Ranged;

  if (!It.hasEffect(CapabilityFlags::Skill)) {
    std::stringstream SS;
    SS << getItemNameMarkup(It) << " does not have a skill";
    publish(PlayerInfoMessageEvent() << SS.str());
    return false;
  }

  // If there is another target check ranged flags
  if (Entity != TargetEt && !It.canApplyTo(Entity, TargetEt, Reg, FlagsAdj) &&
      !It.canApplyTo(Entity, TargetEt, Reg, FlagsRanged)) {
    handleCanNotUseSkill(TargetEt, It);
    return false;
  }

  // Check overall use of skill
  if (!It.canApplyTo(Entity, TargetEt, Reg, CapabilityFlags::Skill)) {
    handleCanNotUseSkill(TargetEt, It);
    return false;
  }

  It.applyTo(Entity, Entity, Reg, FlagsSelf);
  It.applyTo(Entity, TargetEt, Reg, FlagsAdj);
  It.applyTo(Entity, TargetEt, Reg, FlagsRanged);

  if (IsPlayer && Reg.any_of<NameComp>(TargetEt)) {
    std::stringstream SS;
    SS << "Used skill ";
    for (const auto &Info : It.getAllEffects()) {
      if (Info.Attributes.Flags.is(CapabilityFlags::Skill)) {
        SS << markup::escape(Info.Effect->getName()) << " ";
      }
    }
    SS << "of " << getItemNameMarkup(It) << " on "
       << getNameOrNone(Reg, TargetEt);
    publish(PlayerInfoMessageEvent() << SS.str());
  }

  return true;
}

void InventoryHandler::autoEquipItems() {
  // Nothing can be auto equipped if there is no equipment or inventory
  if (!Inv || !Equip) {
    return;
  }

  // Try equipping all items in the inventory
  for (std::size_t Idx = 0; Idx < Inv->size(); Idx++) {
    const auto &It = Inv->getItem(Idx);
    if (Equip->canEquip(It, Entity, Reg)) {
      tryEquipItem(Idx);
      Idx -= 1;
    }
  }
}

std::vector<DismantleEffect::DismantleResult>
InventoryHandler::getDismantleResults(const Item &It) {
  std::vector<DismantleEffect::DismantleResult> Results;
  for (const auto &Info : It.getAllEffects()) {
    const auto *DE = dynamic_cast<const DismantleEffect *>(Info.Effect.get());
    if (!DE || !(Info.Attributes.Flags & CapabilityFlags::Dismantle)) {
      continue;
    }
    for (const auto &Result : DE->getResults()) {
      Results.push_back(Result);
    }
  }
  return Results;
}

std::vector<std::size_t> InventoryHandler::getDismantleableItems() const {
  std::vector<std::size_t> Indices;
  if (!Inv) {
    return Indices;
  }
  for (std::size_t Idx = 0; Idx < Inv->size(); ++Idx) {
    if (!getDismantleResults(Inv->getItem(Idx)).empty()) {
      Indices.push_back(Idx);
    }
  }
  return Indices;
}

std::vector<std::size_t> InventoryHandler::getEnhanceableItems() const {
  std::vector<std::size_t> Indices;
  if (!Inv) {
    return Indices;
  }
  for (std::size_t Idx = 0; Idx < Inv->size(); ++Idx) {
    const auto Type = Inv->getItem(Idx).getType();
    if (Type & (ItemType::EquipmentMask | ItemType::CraftingBase)) {
      Indices.push_back(Idx);
    }
  }
  return Indices;
}

namespace {

/// Checks if \p Enhancement adds any effect to \p Base, only effects with
/// capabilities of the base item are merged, see CraftingHandler
bool addsEffectsTo(const Item &Base, const Item &Enhancement) {
  if (!(Enhancement.getType() & ItemType::Crafting)) {
    return false;
  }
  if (!(Base.getType() &
        Enhancement.getEnhanceFilterType().value_or(ItemType::AnyMask))) {
    return false;
  }
  // Only compare the main capabilities, the sub-flags (self, adjacent, ranged)
  // are shared between them. E.g. a healing effect (use on self) would match
  // the null skill effect (skill on self) of an armor but never trigger on it.
  // Dismantle effects are merged as well but do not improve the item.
  const auto MainFlags = CapabilityFlags::UseOn | CapabilityFlags::Equipment |
                         CapabilityFlags::Skill;
  const auto Flags = Base.getCapabilityFlags() & MainFlags;
  for (const auto &Info : Enhancement.getAllEffects()) {
    if (dynamic_cast<const NullEffect *>(Info.Effect.get())) {
      continue;
    }
    if (Info.Attributes.Flags & Flags) {
      return true;
    }
  }
  return false;
}

} // namespace

std::vector<std::size_t>
InventoryHandler::getEnhancementsFor(std::size_t BaseIdx) const {
  std::vector<std::size_t> Indices;
  if (!Inv || BaseIdx >= Inv->size()) {
    return Indices;
  }
  const auto &Base = Inv->getItem(BaseIdx);
  for (std::size_t Idx = 0; Idx < Inv->size(); ++Idx) {
    if (Idx != BaseIdx && addsEffectsTo(Base, Inv->getItem(Idx))) {
      Indices.push_back(Idx);
    }
  }
  return Indices;
}

std::optional<Item> InventoryHandler::previewEnhanceItem(
    std::size_t BaseIdx, const std::vector<ItemProtoId> &Enhancements) const {
  if (!Inv || BaseIdx >= Inv->size() || Enhancements.empty()) {
    return std::nullopt;
  }

  // Check that there are enough items, the base item may be of the same kind
  // as an enhancement
  const auto &Base = Inv->getItem(BaseIdx);
  std::map<int, unsigned> Required;
  Required[Base.getId()] += 1;
  for (const auto &Id : Enhancements) {
    Required[Id] += 1;
  }
  for (const auto &[Id, Count] : Required) {
    if (!Inv->hasItem(Id, Count)) {
      return std::nullopt;
    }
  }

  std::vector<Item> Items;
  Items.reserve(Enhancements.size() + 1);
  Items.push_back(Base);
  for (const auto &Id : Enhancements) {
    Items.push_back(Inv->getItem(*Inv->getItemIndexForId(Id)));
  }
  for (auto &It : Items) {
    It.StackSize = 1;
  }

  // Enhance directly instead of using CraftingHandler::tryCraft, which would
  // craft a recipe if the items happen to match one
  if (!(Base.getType() & (ItemType::EquipmentMask | ItemType::CraftingBase))) {
    return std::nullopt;
  }
  for (std::size_t Idx = 1; Idx < Items.size(); ++Idx) {
    if (!addsEffectsTo(Base, Items.at(Idx))) {
      return std::nullopt;
    }
  }
  return Crafter.craftEnhancedItem(Items);
}

bool InventoryHandler::tryEnhanceItem(
    std::size_t BaseIdx, const std::vector<ItemProtoId> &Enhancements) {
  auto ResultOrNone = previewEnhanceItem(BaseIdx, Enhancements);
  if (!ResultOrNone) {
    return false;
  }

  // Take the base item first, the indices change when taking items
  const auto BaseName = getItemNameMarkup(Inv->takeItem(BaseIdx, /*Count=*/1));
  std::stringstream Names;
  const char *Sep = "";
  for (const auto &Id : Enhancements) {
    Names << Sep
          << getItemNameMarkup(
                 Inv->takeItem(*Inv->getItemIndexForId(Id), /*Count=*/1));
    Sep = ", ";
  }
  Inv->addItem(*ResultOrNone);

  if (IsPlayer) {
    publish(PlayerInfoMessageEvent()
            << "Imbued " << BaseName << " with " << Names.str());
  }
  return true;
}

std::vector<InventoryHandler::IngredientInfo>
InventoryHandler::getIngredients(const CraftingRecipe &Recipe) const {
  std::vector<IngredientInfo> Ingredients;
  for (const auto &ItId : Recipe.getRequiredItems()) {
    auto It =
        std::find_if(Ingredients.begin(), Ingredients.end(),
                     [&ItId](const auto &Info) { return Info.Id == ItId; });
    if (It != Ingredients.end()) {
      It->Required++;
      continue;
    }
    const unsigned Available = Inv ? Inv->getItemCount(ItId) : 0;
    Ingredients.push_back({ItId, 1, Available});
  }
  return Ingredients;
}

unsigned
InventoryHandler::getMaxCraftCount(const CraftingRecipe &Recipe) const {
  const auto Ingredients = getIngredients(Recipe);
  if (Ingredients.empty()) {
    return 0;
  }
  unsigned MaxCount = std::numeric_limits<unsigned>::max();
  for (const auto &Info : Ingredients) {
    MaxCount = std::min(MaxCount, Info.Available / Info.Required);
  }
  return MaxCount;
}

bool InventoryHandler::canCraft(const CraftingRecipe &Recipe) const {
  return getMaxCraftCount(Recipe) > 0;
}

bool InventoryHandler::tryCraft(const CraftingRecipe &Recipe) {
  // Nothing can be crafted if there is no inventory
  if (!Inv) {
    return false;
  }

  if (!canCraft(Recipe)) {
    return false;
  }

  std::vector<Item> CraftItems;
  for (const auto &ItId : Recipe.getRequiredItems()) {
    if (auto IdxOrNone = Inv->getItemIndexForId(ItId)) {
      CraftItems.push_back(Inv->takeItem(*IdxOrNone, 1));
    }
  }

  auto NewItemsOrNone = Crafter.tryCraft(CraftItems);
  if (!NewItemsOrNone) {
    for (auto &It : CraftItems) {
      Inv->addItem(std::move(It));
    }
    return false;
  }

  for (auto &It : *NewItemsOrNone) {
    Inv->addItem(std::move(It));
  }

  return true;
}

} // namespace rogue
