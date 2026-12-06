#include <rogue/Components/Buffs.h>
#include <rogue/Components/Combat.h>
#include <rogue/Components/Helpers.h>
#include <rogue/TextMarkup.h>
#include <rogue/UI/Buffs.h>
#include <rogue/UI/Frame.h>
#include <rogue/UI/TextBox.h>
#include <sstream>

static constexpr cxxg::types::Position DefaultPos = {2, 2};
static constexpr cxxg::types::Size DefaultSize = {40, 16};

namespace rogue::ui {

namespace {

using markup::Tag;
using markup::tagged;
using markup::taggedValue;

/// Appends a line for an attack, e.g. "Melee: 10 phys. dmg. (eff. 12), 10AP"
template <typename AttackComp>
void addAttackLine(std::stringstream &SS, std::string_view Name,
                   const AttackComp &Attack, const AttackComp &Effective) {
  SS << tagged(Tag::Header, std::string(Name) + ":");
  const char *Pred = " ";
  if (Attack.PhysDamage > 0) {
    SS << Pred << taggedValue(Tag::Damage, Attack.PhysDamage, " phys. dmg.")
       << " (eff. " << Effective.PhysDamage << ")";
    Pred = ", ";
  }
  if (Attack.MagicDamage > 0) {
    SS << Pred << taggedValue(Tag::Damage, Attack.MagicDamage, " magic dmg.")
       << " (eff. " << Effective.MagicDamage << ")";
    Pred = ", ";
  }
  if (Effective.APCost > 0) {
    SS << Pred << taggedValue(Tag::ActionPoints, Effective.APCost, "AP");
    Pred = ", ";
  }
  if (Effective.ManaCost > 0) {
    SS << Pred << taggedValue(Tag::Mana, Effective.ManaCost, "MP");
  }
  SS << "\n";
}

} // namespace

std::string getBuffsText(const entt::registry &Reg, entt::entity Entity) {
  std::stringstream SS;
  applyForComponents<BuffTypeList>([&Reg, Entity, &SS](const auto &Comp) {
    const auto *BB = static_cast<const BuffBase *>(
        Reg.try_get<std::decay_t<decltype(Comp)>>(Entity));
    if (BB) {
      SS << (BB->isDebuff() ? tagged(Tag::Debuff, "-") : tagged(Tag::Buff, "+"))
         << " " << BB->getDescription() << "\n";
    }
  });

  const auto *SC = Reg.try_get<StatsComp>(Entity);
  if (const auto *MA = Reg.try_get<MeleeAttackComp>(Entity)) {
    auto EffMA = MA->getEffective(SC);
    EffMA.PhysDamage = static_cast<int>(EffMA.PhysDamage);
    EffMA.MagicDamage = static_cast<int>(EffMA.MagicDamage);
    addAttackLine(SS, "Melee", *MA, EffMA);
  }
  if (const auto *RA = Reg.try_get<RangedAttackComp>(Entity)) {
    addAttackLine(SS, "Ranged", *RA, RA->getEffective(SC));
  }

  auto Text = SS.str();
  if (Text.empty()) {
    return "No buffs active";
  }
  Text.pop_back();
  return Text;
}

BuffsInfo::BuffsInfo(entt::entity Entity, entt::registry &Reg)
    : Decorator(DefaultPos, nullptr), Entity(Entity), Reg(Reg) {
  TB = std::make_shared<TextBox>(Pos, DefaultSize, "<to be filled>");
  Comp = std::make_shared<Frame>(TB, Pos, DefaultSize, "Buffs");
}

void BuffsInfo::update() {
  TB->setText(getBuffsText(Reg, Entity));
  Decorator::update();
}

void BuffsInfo::draw(cxxg::Screen &Scr) const { Comp->draw(Scr); }

} // namespace rogue::ui
