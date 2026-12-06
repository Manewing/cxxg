#include <random>
#include <rogue/Components/Entity.h>
#include <rogue/Components/Player.h>
#include <rogue/Components/Transform.h>
#include <rogue/Context.h>
#include <rogue/CraftingDatabase.h>
#include <rogue/EntityDatabase.h>
#include <rogue/Event.h>
#include <rogue/EventHub.h>
#include <rogue/ItemEffectImpl.h>
#include <rogue/Level.h>
#include <rogue/Random.h>
#include <rogue/Systems/CombatSystem.h>
#include <rogue/TextMarkup.h>
#include <sstream>

namespace rogue {

std::shared_ptr<ItemEffect> SetMeleeCompEffect::clone() const {
  return std::make_shared<SetMeleeCompEffect>(*this);
}

std::string SetMeleeCompEffect::getName() const { return "Melee Attack"; }

namespace {

std::string getDmgDescription(StatValue Phys, StatValue Magic, StatValue APCost,
                              StatValue ManaCost, const std::string &Type) {
  if (Phys == 0 && Magic == 0) {
    return "no dmg.";
  }

  std::stringstream SS;
  SS << Type << " ";
  const char *Pred = "";
  if (Phys > 0) {
    SS << Pred << markup::taggedValue(markup::Tag::Damage, Phys, " phys.");
    Pred = " ";
  }
  if (Magic > 0) {
    SS << Pred << markup::taggedValue(markup::Tag::Damage, Magic, " magic");
    Pred = " ";
  }
  SS << " dmg.";
  if (APCost > 0) {
    SS << " " << markup::taggedValue(markup::Tag::ActionPoints, APCost, "AP");
  }
  if (ManaCost > 0) {
    SS << " " << markup::taggedValue(markup::Tag::Mana, ManaCost, "MP");
  }
  return SS.str();
}

} // namespace

std::string SetMeleeCompEffect::getDescription() const {
  return getDmgDescription(Comp.PhysDamage, Comp.MagicDamage, Comp.APCost,
                           Comp.ManaCost, "melee");
}

std::shared_ptr<ItemEffect> SetRangedCompEffect::clone() const {
  return std::make_shared<SetRangedCompEffect>(*this);
}

std::string SetRangedCompEffect::getName() const { return "Ranged Attack"; }

std::string SetRangedCompEffect::getDescription() const {
  return getDmgDescription(Comp.PhysDamage, Comp.MagicDamage, Comp.APCost,
                           Comp.ManaCost, "ranged");
}

#define ROGUE_REMOVE_EFFECT_IMPL(CLASS_NAME, NAME, DESC)                       \
  std::shared_ptr<ItemEffect> CLASS_NAME::clone() const {                      \
    return std::make_shared<CLASS_NAME>(*this);                                \
  }                                                                            \
  std::string CLASS_NAME::getName() const { return NAME; }                     \
  std::string CLASS_NAME::getDescription() const { return DESC; }

ROGUE_REMOVE_EFFECT_IMPL(RemovePoisonEffect, "Remove poison effect",
                         "Removes poison effect")
ROGUE_REMOVE_EFFECT_IMPL(RemoveBleedingEffect, "Remove bleeding effect",
                         "Removes bleeding effect")
ROGUE_REMOVE_EFFECT_IMPL(RemoveBlindedEffect, "Remove blinded effect",
                         "Removes blinded effect")
ROGUE_REMOVE_EFFECT_IMPL(RemoveHealthRegenEffect, "Remove health regen effect",
                         "Removes health regen effect")
ROGUE_REMOVE_EFFECT_IMPL(RemoveManaRegenEffect, "Remove mana regen effect",
                         "Removes mana regen effect")

#define ROGUE_REMOVE_BUFF_EFFECT_IMPL(CLASS_NAME, NAME, DESC)                  \
  std::shared_ptr<ItemEffect> CLASS_NAME::clone() const {                      \
    return std::make_shared<CLASS_NAME>(*this);                                \
  }                                                                            \
  std::string CLASS_NAME::getName() const { return NAME; }                     \
  std::string CLASS_NAME::getDescription() const { return DESC; }

ROGUE_REMOVE_BUFF_EFFECT_IMPL(RemovePoisonDebuffEffect, "Remove poison debuff",
                              "Removes poison debuff")
ROGUE_REMOVE_BUFF_EFFECT_IMPL(RemoveBleedingDebuffEffect,
                              "Remove bleeding debuff",
                              "Removes bleeding debuff")
ROGUE_REMOVE_BUFF_EFFECT_IMPL(RemoveBlindedDebuffEffect,
                              "Remove blinded debuff", "Removes blinded debuff")
ROGUE_REMOVE_BUFF_EFFECT_IMPL(RemoveHealthRegenBuffEffect,
                              "Remove health regen buff",
                              "Removes health regen buff")
ROGUE_REMOVE_BUFF_EFFECT_IMPL(RemoveManaRegenBuffEffect,
                              "Remove mana regen buff",
                              "Removes mana regen buff")

#undef ROGUE_REMOVE_BUFF_EFFECT_IMPL

ManaItemEffect::ManaItemEffect(StatValue Amount) : Amount(Amount) {}

std::shared_ptr<ItemEffect> ManaItemEffect::clone() const {
  return std::make_shared<ManaItemEffect>(*this);
}

std::string ManaItemEffect::getName() const { return "Mana"; }

std::string ManaItemEffect::getDescription() const {
  std::stringstream SS;
  SS << "Restores " << markup::taggedValue(markup::Tag::Mana, Amount, " mana")
     << ".";
  return SS.str();
}

bool ManaItemEffect::canApplyTo(const entt::entity &, const entt::entity &DstEt,
                                entt::registry &Reg) const {
  return Reg.all_of<ManaComp>(DstEt);
}

void ManaItemEffect::applyTo(const entt::entity &, const entt::entity &DstEt,
                             entt::registry &Reg) const {
  auto &MC = Reg.get<ManaComp>(DstEt);
  MC.restore(Amount);
}

std::shared_ptr<ItemEffect> SweepingStrikeEffect::clone() const {
  return std::make_shared<SweepingStrikeEffect>(*this);
}

SweepingStrikeEffect::SweepingStrikeEffect(std::string Name,
                                           double DamagePercent,
                                           Tile EffectTile)
    : Name(std::move(Name)), DamagePercent(DamagePercent),
      EffectTile(EffectTile) {}

std::string SweepingStrikeEffect::getName() const { return Name; }

std::string SweepingStrikeEffect::getDescription() const {
  std::stringstream SS;
  SS << "Hits all surrounding enemies with "
     << markup::taggedValue(markup::Tag::Damage,
                            static_cast<unsigned>(DamagePercent),
                            "% melee damage")
     << ".";
  return SS.str();
}

bool SweepingStrikeEffect::canApplyTo(const entt::entity &SrcEt,
                                      const entt::entity &,
                                      entt::registry &Reg) const {
  return Reg.all_of<PositionComp, MeleeAttackComp>(SrcEt);
}

void SweepingStrikeEffect::applyTo(const entt::entity &SrcEt,
                                   const entt::entity &,
                                   entt::registry &Reg) const {
  auto &PC = Reg.get<PositionComp>(SrcEt);

  // Melee is always possible, used default values for damage if not set
  const MeleeAttackComp DefaultMA = {/*PhysDamage =*/1, /*MagicDamage = */ 0,
                                     /*APCost = */ 10};
  MeleeAttackComp MA = DefaultMA;
  auto *AMA = Reg.try_get<MeleeAttackComp>(SrcEt);
  if (AMA) {
    MA = *AMA;
  }

  auto EffMA = MA.getEffective(Reg.try_get<StatsComp>(SrcEt));
  DamageComp DC;
  DC.Source = SrcEt;
  DC.MagicDamage = EffMA.MagicDamage * DamagePercent / 100.0;
  DC.PhysDamage = EffMA.PhysDamage * DamagePercent / 100.0;

  for (const auto &Dir : ymir::EightTileDirections<int>::get()) {
    createTempDamage(Reg, DC, PC.Pos + Dir, EffectTile, 1);
  }

  // Make sure effect will be rendered
  getService<EventHub>(Reg).publish(EffectDelayEvent{});
}

std::shared_ptr<ItemEffect> SmiteEffect::clone() const {
  return std::make_shared<SmiteEffect>(*this);
}

SmiteEffect::SmiteEffect(std::string Name, double DamagePercent)
    : Name(std::move(Name)), DamagePercent(DamagePercent) {}

std::string SmiteEffect::getName() const { return Name; }

std::string SmiteEffect::getDescription() const {
  std::stringstream SS;
  SS << "Smite a single target with "
     << markup::taggedValue(markup::Tag::Damage,
                            static_cast<unsigned>(DamagePercent),
                            "% melee damage")
     << ".";
  return SS.str();
}

bool SmiteEffect::canApplyTo(const entt::entity &SrcEt,
                             const entt::entity &DstEt,
                             entt::registry &Reg) const {
  return Reg.all_of<MeleeAttackComp>(SrcEt) && Reg.all_of<HealthComp>(DstEt);
}

void SmiteEffect::applyTo(const entt::entity &SrcEt, const entt::entity &DstEt,
                          entt::registry &Reg) const {
  EventHubConnector EHC;
  EHC.setEventHub(&getService<EventHub>(Reg));
  CombatSystem::handleMeleeAttack(Reg, SrcEt, DstEt, EHC,
                                  DamagePercent / 100.0);
}

SubEffectInterface::SubEffectInterface(
    const std::optional<std::string> &EffectName)
    : EffectName(EffectName) {}

const std::optional<std::string> &SubEffectInterface::getEffectName() const {
  return EffectName;
}

void SubEffectInterface::setEffect(std::shared_ptr<ItemEffect> Effect) {
  this->Effect = std::move(Effect);
}

DiscAreaHitEffect::DiscAreaHitEffect(
    std::string Name, unsigned Radius, StatValue PhysDamage,
    StatValue MagicDamage,
    std::optional<CoHTargetBleedingDebuffComp> BleedingDebuff,
    std::optional<CoHTargetPoisonDebuffComp> PoisonDebuff,
    std::optional<CoHTargetBlindedDebuffComp> BlindedDebuff, Tile EffectTile,
    double DecreasePercent, unsigned MinTicks, unsigned MaxTicks,
    bool CanHurtSource, bool CanHurtFaction,
    const std::optional<std::string> &EffectName)
    : SubEffectInterface(EffectName), Name(std::move(Name)), Radius(Radius),
      PhysDamage(PhysDamage), MagicDamage(MagicDamage),
      BleedingDebuff(BleedingDebuff), PoisonDebuff(PoisonDebuff),
      BlindedDebuff(BlindedDebuff), EffectTile(EffectTile),
      DecreasePercent(DecreasePercent), MinTicks(MinTicks), MaxTicks(MaxTicks),
      CanHurtSource(CanHurtSource), CanHurtFaction(CanHurtFaction) {
  MaxTicks = std::max(MaxTicks, 1U);
  MinTicks = std::min(MinTicks, MaxTicks);
}

std::shared_ptr<ItemEffect> DiscAreaHitEffect::clone() const {
  return std::make_shared<DiscAreaHitEffect>(*this);
}

std::string DiscAreaHitEffect::getName() const { return Name; }

std::string DiscAreaHitEffect::getDescription() const {
  std::stringstream SS;
  SS << "Hits all enemies in a " << static_cast<unsigned>(Radius)
     << " tile radius";
  const char *Pred = " for ";
  if (MagicDamage > 0) {
    SS << Pred
       << markup::taggedValue(markup::Tag::Damage,
                              static_cast<unsigned>(MagicDamage), " magic");
    Pred = " and ";
  }
  if (PhysDamage > 0) {
    SS << Pred
       << markup::taggedValue(markup::Tag::Damage,
                              static_cast<unsigned>(PhysDamage), " phys.");
    Pred = " and ";
  }
  if (MagicDamage > 0 || PhysDamage > 0) {
    SS << " damage";
  }
  if (MinTicks > 0) {
    SS << " lasting " << MinTicks << "-" << MaxTicks << " ticks";
  }
  SS << ".";

  if (DecreasePercent > 0) {
    SS << " Damage decreases by " << static_cast<unsigned>(DecreasePercent)
       << "% per tile.";
  }

  Pred = " ";
  if (BleedingDebuff) {
    SS << Pred << BleedingDebuff->getDescription();
    Pred = " and ";
  }
  if (PoisonDebuff) {
    SS << Pred << PoisonDebuff->getDescription();
    Pred = " and ";
  }
  if (BlindedDebuff) {
    SS << Pred << BlindedDebuff->getDescription();
    Pred = " and ";
  }

  return SS.str();
}

bool DiscAreaHitEffect::canApplyTo(const entt::entity &,
                                   const entt::entity &DstEt,
                                   entt::registry &Reg) const {
  return Reg.all_of<PositionComp>(DstEt);
}

namespace {

template <typename HandlerFunc>
void doForEachTileInCircleAt(ymir::Point2d<int> AtPos, int Radius,
                             const HandlerFunc &Handler) {
  // Visit all tiles in radius exactly once
  int X = -Radius, Y = 0, Error = 2 - 2 * Radius; /* II. Quadrant */
  do {
    Handler(AtPos + ymir::Point2d<int>{-X, +Y}); /*   I. Quadrant */
    Handler(AtPos + ymir::Point2d<int>{-Y, -X}); /*  II. Quadrant */
    Handler(AtPos + ymir::Point2d<int>{+X, -Y}); /* III. Quadrant */
    Handler(AtPos + ymir::Point2d<int>{+Y, +X}); /*  IV. Quadrant */
    Radius = Error;
    if (Radius <= Y)
      Error += ++Y * 2 + 1; /* e_xy+e_y < 0 */
    if (Radius > X || Error > Y)
      Error += ++X * 2 + 1; /* e_xy+e_x > 0 or no 2nd y-step */
  } while (X < 0);
}

} // namespace

void DiscAreaHitEffect::applyTo(const entt::entity &SrcEt,
                                const entt::entity &DstEt,
                                entt::registry &Reg) const {
  auto &PC = Reg.get<PositionComp>(DstEt);

  // Create damage effect for center
  createDamageEt(Reg, SrcEt, PC.Pos, 1.0);

  // Special case for radius 1-2
  if (Radius >= 1) {
    for (const auto &Dir : ymir::EightTileDirections<int>::get()) {
      createDamageEt(Reg, SrcEt, PC.Pos + Dir, 1.0);
    }
  }

  // Visit all tiles in radius exactly once
  static const auto DecreaseFactor = (1 - DecreasePercent / 100.0);
  auto Factor = 1.0;
  for (unsigned X = 2; X < Radius; ++X) {
    Factor *= DecreaseFactor;
    doForEachTileInCircleAt(PC.Pos, X,
                            [this, &Reg, SrcEt, Factor](ymir::Point2d<int> P) {
                              createDamageEt(Reg, SrcEt, P, Factor);
                            });
  }

  if (Effect) {
    handleApplyEffect(Reg, SrcEt, DstEt);
  }

  // Make sure effect will be rendered
  getService<EventHub>(Reg).publish(EffectDelayEvent{});
}

void DiscAreaHitEffect::createDamageEt(entt::registry &Reg,
                                       const entt::entity &SrcEt,
                                       ymir::Point2d<int> Pos,
                                       double DecreaseFactor) const {
  if (Reg.ctx().get<Level *>()->isWallBlocked(Pos)) {
    return;
  }
  DamageComp DC;
  DC.Source = SrcEt;
  DC.CanHurtSource = CanHurtSource;
  DC.PhysDamage = PhysDamage * DecreaseFactor;
  DC.MagicDamage = MagicDamage * DecreaseFactor;
  if (!CanHurtFaction && Reg.all_of<FactionComp>(SrcEt)) {
    DC.Faction = Reg.get<FactionComp>(SrcEt).Faction;
  }

  unsigned Ticks = -1U;
  if (MaxTicks == 0) {
    Ticks = 0;
  } else if (MinTicks != -1U) {
    Ticks = random::uniformInt(MinTicks, MaxTicks);
  }
  auto Et = createTempDamage(Reg, DC, Pos, EffectTile, Ticks);

  if (BleedingDebuff) {
    Reg.emplace<CoHTargetBleedingDebuffComp>(Et, *BleedingDebuff);
  }

  if (PoisonDebuff) {
    Reg.emplace<CoHTargetPoisonDebuffComp>(Et, *PoisonDebuff);
  }

  if (BlindedDebuff) {
    Reg.emplace<CoHTargetBlindedDebuffComp>(Et, *BlindedDebuff);
  }
}

void DiscAreaHitEffect::handleApplyEffect(entt::registry &Reg,
                                          const entt::entity &SrcEt,
                                          const entt::entity &DstEt) const {
  auto &PC = Reg.get<PositionComp>(DstEt);
  auto *FC = Reg.try_get<FactionComp>(SrcEt);
  for (auto TEt : Reg.view<PositionComp, FactionComp>()) {
    auto &TFC = Reg.get<FactionComp>(TEt);
    auto &TPC = Reg.get<PositionComp>(TEt);
    if (!CanHurtSource && TEt == SrcEt) {
      continue;
    }
    if (CanHurtFaction && FC && TFC.Faction != FC->Faction) {
      continue;
    } else if (!CanHurtFaction && FC && TFC.Faction == FC->Faction) {
      continue;
    }
    if (static_cast<unsigned>((TPC.Pos - PC.Pos).length()) <= Radius) {
      if (Effect->canApplyTo(SrcEt, TEt, Reg)) {
        Effect->applyTo(SrcEt, TEt, Reg);
      }
    }
  }
}

std::shared_ptr<ItemEffect> LearnRecipeEffect::clone() const {
  return std::make_shared<LearnRecipeEffect>(*this);
}

std::string LearnRecipeEffect::getName() const { return "Learn Recipe"; }

std::string LearnRecipeEffect::getDescription() const {
  return "Learns a random recipe";
}

bool LearnRecipeEffect::canApplyTo(const entt::entity &,
                                   const entt::entity &DstEt,
                                   entt::registry &Reg) const {
  return Reg.all_of<PlayerComp>(DstEt);
}

void LearnRecipeEffect::applyTo(const entt::entity &, const entt::entity &DstEt,
                                entt::registry &Reg) const {
  auto *PC = Reg.try_get<PlayerComp>(DstEt);
  if (!PC) {
    return;
  }
  const auto &CraftingDb = getService<const CraftingDatabase>(Reg);
  auto &EvHub = getService<EventHub>(Reg);

  auto &Recipes = CraftingDb.getRecipes();
  if (Recipes.empty()) {
    return;
  }

  std::vector<CraftingRecipeId> AvailableRecipes;
  for (const auto &[RecipeId, Recipe] : Recipes) {
    if (!PC->KnownRecipes.count(RecipeId)) {
      AvailableRecipes.push_back(RecipeId);
    }
  }

  if (AvailableRecipes.empty()) {
    return;
  }

  auto Idx = random::uniformInt<std::size_t>(0, AvailableRecipes.size() - 1);
  const auto &RecipeId = AvailableRecipes[Idx];

  PC->KnownRecipes.insert(RecipeId);
  EvHub.publish(PlayerInfoMessageEvent()
                << "You learned: "
                << markup::escape(Recipes.at(RecipeId).getName()));
}

SpawnEntityEffect::SpawnEntityEffect(std::string EntityName, double Chance)
    : EntityName(std::move(EntityName)), Chance(Chance) {}

std::shared_ptr<ItemEffect> SpawnEntityEffect::clone() const {
  return std::make_shared<SpawnEntityEffect>(*this);
}

std::string SpawnEntityEffect::getName() const { return "Spawn " + EntityName; }

std::string SpawnEntityEffect::getDescription() const {
  std::stringstream SS;
  SS << "Spawns " << markup::escape(EntityName);
  if (Chance != 0) {
    SS << " with " << Chance * 100 << "% chance.";
  }
  return SS.str();
}

bool SpawnEntityEffect::canApplyTo(const entt::entity &,
                                   const entt::entity &DstEt,
                                   entt::registry &Reg) const {
  return Reg.all_of<PositionComp>(DstEt);
}

void SpawnEntityEffect::applyTo(const entt::entity &, const entt::entity &DstEt,
                                entt::registry &Reg) const {
  auto *Lvl = Reg.ctx().get<Level *>();
  assert(Lvl && "No level set in registry");

  if (Chance != 0) {
    std::uniform_real_distribution<double> Dist(0, 1);
    if (Dist(random::getEngine()) > Chance) {
      return;
    }
  }

  auto &Pos = Reg.get<PositionComp>(DstEt).Pos;
  auto &EvHub = getService<EventHub>(Reg);

  const auto &EntityDb = getService<const EntityDatabase>(Reg);
  EntityFactory EF(Reg, EntityDb);

  auto EtTmplId = EntityDb.getEntityTemplateId(EntityName);
  auto NewEntity = EF.createEntity(EtTmplId);

  if (auto *PC = Reg.try_get<PositionComp>(NewEntity)) {
    auto NewPosOrNone = Lvl->getNonBodyBlockedPosNextTo(Pos);
    if (!NewPosOrNone) {
      EvHub.publish(PlayerInfoMessageEvent()
                    << "Could not spawn " << markup::escape(EntityName)
                    << " at " << Pos << " because there is no free space.");
      return;
    }
    PC->Pos = *NewPosOrNone;
  }

  EvHub.publish(SpawnEntityEvent{{}, NewEntity, &Reg});
}

} // namespace rogue
