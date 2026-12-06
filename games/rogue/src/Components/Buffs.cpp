#include <algorithm>
#include <iomanip>
#include <random>
#include <rogue/Components/Buffs.h>
#include <rogue/Components/Combat.h>
#include <rogue/Context.h>
#include <rogue/Event.h>
#include <rogue/EventHub.h>
#include <rogue/Random.h>
#include <sstream>

namespace rogue {

bool BuffBase::rollForPercentage(StatValue Percentage) {
  std::uniform_real_distribution<StatValue> Chance(0, 100);
  return Chance(random::getEngine()) <= Percentage;
}

void AdditiveBuff::add(const AdditiveBuff &Other) {
  SourceCount += Other.SourceCount;
}

bool AdditiveBuff::remove(const AdditiveBuff &Other) {
  if (SourceCount < Other.SourceCount) {
    throw std::runtime_error("AdditiveBuff: SourceCount underflow");
  }
  SourceCount -= Other.SourceCount;
  return SourceCount == 0;
}

TimedBuff::State TimedBuff::tick() {
  // Check if we are still waiting for current period
  if (TicksLeft-- != 0) {
    return State::Waiting;
  }

  // New period started, post decrement to match count
  if (TickPeriodsLeft-- != 0) {
    TicksLeft = TickPeriod ? TickPeriod - 1 : 0;
    return State::Active;
  }
  TicksLeft = 0;
  TickPeriodsLeft = 0;
  return State::Expired;
}

unsigned TimedBuff::totalTicksLeft() const {
  return TicksLeft + TickPeriodsLeft * TickPeriod;
}

namespace {

/// Computes diminishing returns when adding a value to a start value
float computeDiminishingReturns(float StartValue, float AdditionalValue,
                                float Coefficient) {
  return std::max(StartValue, AdditionalValue) +
         std::min(StartValue, AdditionalValue) /
             (std::max(-std::min(.0f, StartValue - AdditionalValue),
                       StartValue / AdditionalValue) +
              Coefficient);
}

} // namespace

DiminishingReturnsValueGenBuff::DiminishingReturnsValueGenBuff() {
  init(TickAmount, RealDuration, TickPeriod);
}

DiminishingReturnsValueGenBuff::DiminishingReturnsValueGenBuff(StatValue TA,
                                                               StatValue RD,
                                                               unsigned TP) {
  init(TA, RD, TP);
}

void DiminishingReturnsValueGenBuff::init(StatValue TA, StatValue RD,
                                          unsigned TP) {
  TicksLeft = 0;
  TickAmount = TA;
  RealDuration = RD;
  TickPeriod = TP;
  TickPeriodsLeft = RD / TP;
}

TimedBuff::State DiminishingReturnsValueGenBuff::tick() {
  auto St = TimedBuff::tick();
  RealDuration = std::max(RealDuration - 1.0, 0.0);
  return St;
}

void DiminishingReturnsValueGenBuff::add(
    const DiminishingReturnsValueGenBuff &Other) {
  // Make apply immediate on next tick
  TicksLeft = 0;

  // Compute diminishing returns for reduction amount per tick period
  TickAmount = computeDiminishingReturns(TickAmount, Other.TickAmount,
                                         /*Coefficient=*/Coeff);

  // Compute diminishing returns for total amount of reduction
  RealDuration = computeDiminishingReturns(RealDuration, Other.RealDuration,
                                           /*Coefficient=*/Coeff);

  // Compute new tick periods left, tick period is kept from existing buff
  TickPeriodsLeft = RealDuration / TickPeriod;
}

StatValue DiminishingReturnsValueGenBuff::total() const {
  return TickAmount * TickPeriodsLeft;
}

std::string DiminishingReturnsValueGenBuff::getApplyDesc() const {
  return getParamApplyDesc("Reduce ", "", "HP");
}

std::string DiminishingReturnsValueGenBuff::getParamApplyDesc(
    std::string_view Prologue, std::string_view Epilogue,
    std::string_view ValuePointName) const {
  std::stringstream SS;
  SS << Prologue << std::setprecision(2) << TickAmount << " " << ValuePointName
     << Epilogue;
  return SS.str();
}

std::string DiminishingReturnsValueGenBuff::getParamDescription(
    std::string_view Prologue, std::string_view Epilogue,
    std::string_view ValuePointName, markup::Tag ValueTag) const {
  std::stringstream SS;
  SS << Prologue
     << markup::taggedValue(ValueTag, std::setprecision(2), TickAmount, " ",
                            ValuePointName)
     << std::setprecision(2) << " every " << TickPeriod << " ticks, for "
     << totalTicksLeft() << " ticks (" << total() << ValuePointName << ")"
     << Epilogue;
  return SS.str();
}

namespace {

/// Returns the stats that are not zero, each tagged, e.g.
/// "{stats}Str: 2{/}, {stats}Vit: 1{/}", or "Nothing" if all are zero. Lists
/// the stats in the order of StatPoints::dump().
std::string getStatsMarkup(const StatPoints &Points) {
  const std::pair<const char *, StatPoint> Stats[] = {
      {"Int", Points.Int},
      {"Str", Points.Str},
      {"Dex", Points.Dex},
      {"Vit", Points.Vit},
  };
  std::string Text;
  for (const auto &[Name, Value] : Stats) {
    if (Value == 0) {
      continue;
    }
    if (!Text.empty()) {
      Text += ", ";
    }
    Text += markup::taggedValue(markup::Tag::Stats, Name, ": ", Value);
  }
  return Text.empty() ? "Nothing" : Text;
}

} // namespace

std::string StatsBuffComp::getName() const { return "Stats buff"; }

std::string StatsBuffComp::getDescription() const {
  return getStatsMarkup(Bonus);
}

std::string StatsTimedBuffComp::getName() const { return "Timed stats buff"; }

std::string StatsTimedBuffComp::getDescription() const {
  std::stringstream SS;
  SS << StatsBuffComp::getDescription() << " for " << TicksLeft << " ticks";
  return SS.str();
}

void StatsBuffComp::add(const StatsBuffComp &Other) {
  AdditiveBuff::add(Other);
  Bonus += Other.Bonus;
}

bool StatsBuffComp::remove(const StatsBuffComp &Other) {
  Bonus -= Other.Bonus;
  return AdditiveBuff::remove(Other);
}

void StatsTimedBuffComp::add(const StatsTimedBuffComp &Other) {
  StatsBuffComp::add(Other);
  TicksLeft = std::min(TicksLeft, Other.TicksLeft);
}

bool StatsTimedBuffComp::remove(const StatsTimedBuffComp &Other) {
  if (StatsBuffComp::remove(Other)) {
    TicksLeft = 0;
    return true;
  }
  return false;
}

std::string PoisonDebuffComp::getName() const { return "Poison debuff"; }

std::string PoisonDebuffComp::getApplyDesc() const {
  return getParamApplyDesc("Poison damage taken ", "", "HP");
}

std::string PoisonDebuffComp::getDescription() const {
  return getParamDescription("Poison reduces health by ", "", "HP",
                             markup::Tag::Damage);
}

std::string BleedingDebuffComp::getName() const { return "Bleeding debuff"; }

std::string BleedingDebuffComp::getApplyDesc() const {
  return getParamApplyDesc("Bleed health by ", "", "HP");
}

std::string BleedingDebuffComp::getDescription() const {
  return getParamDescription("Bleeding reduces health by ", "", "HP",
                             markup::Tag::Damage);
}

std::string HealthRegenBuffComp::getName() const {
  return "Health regeneration buff";
}

std::string HealthRegenBuffComp::getApplyDesc() const {
  return getParamApplyDesc("Health increased by ", "", "HP");
}

std::string HealthRegenBuffComp::getDescription() const {
  return getParamDescription("Health increased by ", "", "HP",
                             markup::Tag::Heal);
}

std::string ManaRegenBuffComp::getName() const {
  return "Mana regeneration buff";
}

std::string ManaRegenBuffComp::getApplyDesc() const {
  return getParamApplyDesc("Mana increased by ", "", "MP");
}

std::string ManaRegenBuffComp::getDescription() const {
  return getParamDescription("Mana increased by ", "", "MP", markup::Tag::Mana);
}

std::string BlindedDebuffComp::getName() const { return "Blinded"; }

std::string BlindedDebuffComp::getDescription() const {
  std::stringstream SS;
  SS << "Blinded for " << TicksLeft << " ticks";
  return SS.str();
}

void BlindedDebuffComp::add(const BlindedDebuffComp &Other) {
  TicksLeft = std::max(TicksLeft, Other.TicksLeft);
}

std::string MindVisionBuffComp::getName() const { return "Mind Vision"; }

std::string MindVisionBuffComp::getDescription() const {
  std::stringstream SS;
  SS << "Can see minds of entities in a 100 tile radius for " << TicksLeft
     << " ticks";
  return SS.str();
}

void MindVisionBuffComp::add(const MindVisionBuffComp &Other) {
  TicksLeft = Other.TicksLeft;
  Range = Other.Range;
}

std::string InvisibilityBuffComp::getName() const { return "Invisibility"; }

std::string InvisibilityBuffComp::getDescription() const {
  std::stringstream SS;
  SS << "Invisible for " << TicksLeft << " ticks";
  return SS.str();
}

void InvisibilityBuffComp::add(const InvisibilityBuffComp &Other) {
  TicksLeft = std::max(TicksLeft, Other.TicksLeft);
}

std::string ArmorBuffComp::getName() const { return "Armor Buff"; }

std::string ArmorBuffComp::getDescription() const {
  std::stringstream SS;
  const char *Pred = "";
  if (PhysArmor > 0) {
    SS << Pred
       << markup::taggedValue(markup::Tag::Defense, PhysArmor, " Armor");
    Pred = ", ";
  }
  if (MagicArmor > 0) {
    SS << Pred
       << markup::taggedValue(markup::Tag::Defense, MagicArmor, " Magic Armor");
    Pred = ", ";
  }
  auto Str = SS.str();
  if (Str.empty()) {
    return "Nothing";
  }
  return Str;
}

void ArmorBuffComp::add(const ArmorBuffComp &Other) {
  AdditiveBuff::add(Other);
  PhysArmor += Other.PhysArmor;
  MagicArmor += Other.MagicArmor;
}

bool ArmorBuffComp::remove(const ArmorBuffComp &Other) {
  if (AdditiveBuff::remove(Other)) {
    PhysArmor = 0;
    MagicArmor = 0;
    return true;
  }
  PhysArmor -= Other.PhysArmor;
  MagicArmor -= Other.MagicArmor;
  return false;
}

StatValue ArmorBuffComp::getPhysEffectiveArmor(StatPoints DstStats) const {
  auto Vit = StatValue(DstStats.Vit);
  return PhysArmor * (1000.0 + Vit * 5) / 1000.0;
}

StatValue ArmorBuffComp::getMagicEffectiveArmor(StatPoints DstStats) const {
  auto Int = StatValue(DstStats.Int);
  return MagicArmor * (1000.0 + Int * 5) / 1000.0;
}

StatValue ArmorBuffComp::getPhysEffectiveDamage(StatValue Damage,
                                                StatsComp *DstSC) const {
  auto Armor = PhysArmor;
  if (DstSC) {
    Armor = getPhysEffectiveArmor(DstSC->effective());
  }
  return Damage * 100.0 / (100.0 + Armor * 0.5);
}

StatValue ArmorBuffComp::getMagicEffectiveDamage(StatValue Damage,
                                                 StatsComp *DstSC) const {
  auto Armor = MagicArmor;
  if (DstSC) {
    Armor = getMagicEffectiveArmor(DstSC->effective());
  }
  return Damage * 100.0 / (100.0 + Armor * 0.5);
}

StatValue BlockBuffComp::getEffectiveBlockChance(bool AttackerBlinded) const {
  const StatValue Chance = AttackerBlinded ? BlockChance * 2 : BlockChance;
  return std::clamp<StatValue>(Chance, 0, 100);
}

std::string BlockBuffComp::getName() const { return "Chance to block"; }

std::string BlockBuffComp::getDescription() const {
  std::stringstream SS;
  SS << "Chance to block "
     << markup::taggedValue(markup::Tag::Defense, BlockChance, "%");
  return SS.str();
}

void BlockBuffComp::add(const BlockBuffComp &Other) {
  AdditiveBuff::add(Other);
  BlockChance += Other.BlockChance;
}

bool BlockBuffComp::remove(const BlockBuffComp &Other) {
  if (AdditiveBuff::remove(Other)) {
    BlockChance = 0;
    return true;
  }
  BlockChance -= Other.BlockChance;
  return false;
}

void BuffApplyHelperBase::markCombat(const entt::entity &SrcEt,
                                     const entt::entity &DstEt,
                                     entt::registry &Reg) {
  Reg.get_or_emplace<CombatAttackComp>(SrcEt).Target = DstEt;
  Reg.get_or_emplace<CombatTargetComp>(DstEt).Attacker = SrcEt;
}

void BuffApplyHelperBase::publishBuffAppliedEvent(const entt::entity &SrcEt,
                                                  const entt::entity &DstEt,
                                                  bool IsCombat,
                                                  entt::registry &Reg,
                                                  const BuffBase &Buff) {
  if (auto *EvHub = findService<EventHub>(Reg)) {
    EvHub->publish(BuffAppliedEvent{{}, SrcEt, DstEt, &Reg, IsCombat, &Buff});
  }
}

std::string StatsBuffPerHitComp::getName() const { return "Stats per hit"; }

std::string StatsBuffPerHitComp::getDescription() const {
  std::stringstream SS;
  SS << "Upon hit: " << SBC.getDescription() << " for " << TickPeriod
     << " ticks,  max stacks " << MaxStacks;
  if (Stacks) {
    SS << " (" << Stacks << ");\n    ("
       << getStatsMarkup(getEffectiveBuff(Stacks).Bonus) << ") " << TicksLeft
       << " ticks left";
  }

  return SS.str();
}

void StatsBuffPerHitComp::add(const StatsBuffPerHitComp &Other) {
  *this = Other;
}

bool StatsBuffPerHitComp::remove(const StatsBuffPerHitComp &) {
  if (AppliedStack) {
    Applied->remove(getEffectiveBuff(*AppliedStack));
    AppliedStack = std::nullopt;
    Applied = nullptr;
  }
  return true;
}

TimedBuff::State StatsBuffPerHitComp::tick() {
  auto St = TimedBuff::tick();
  if (St == TimedBuff::State::Expired) {
    Stacks = 0;
  }
  return St;
}

bool StatsBuffPerHitComp::addStack() {
  TicksLeft = TickPeriod;
  TickPeriodsLeft = 0;
  if (Stacks < MaxStacks) {
    Stacks++;
    return true;
  }
  return false;
}

StatsBuffComp StatsBuffPerHitComp::getEffectiveBuff(StatPoint S) const {
  StatsBuffComp B;
  for (int I = 0; I < S; ++I) {
    B.add(SBC);
  }
  B.SourceCount = 1;
  return B;
}

std::string LifeStealBuffComp::getName() const { return "Life steal"; }

std::string LifeStealBuffComp::getDescription() const {
  std::stringstream SS;
  SS << "Life steal";
  if (Percent) {
    SS << " " << markup::taggedValue(markup::Tag::Heal, Percent, "%")
       << " of damage";
  }
  if (BonusHP) {
    SS << " " << markup::taggedValue(markup::Tag::Heal, "+", BonusHP, " HP");
  }
  return SS.str();
}

void LifeStealBuffComp::add(const LifeStealBuffComp &Other) {
  Percent += Other.Percent;
  BonusHP += Other.BonusHP;
  AdditiveBuff::add(Other);
}

bool LifeStealBuffComp::remove(const LifeStealBuffComp &Other) {
  Percent -= Other.Percent;
  BonusHP -= Other.BonusHP;
  return AdditiveBuff::remove(Other);
}

StatValue LifeStealBuffComp::getEffectiveLifeSteal(StatValue Damage) const {
  return Percent * Damage / 100.0 + BonusHP;
}

void copyBuffs(entt::entity EntityFrom, entt::registry &RegFrom,
               entt::entity EntityTo, entt::registry &RegTo) {
  copyComponents<BuffTypeList>(EntityFrom, RegFrom, EntityTo, RegTo);
}

void removeBuffs(entt::entity Entity, entt::registry &Reg) {
  removeComponents<BuffTypeList>(Entity, Reg);
}

} // namespace rogue
