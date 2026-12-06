#include <cxxg/Screen.h>
#include <memory>
#include <rogue/Components/Stats.h>
#include <rogue/Systems/StatsSystem.h>
#include <rogue/TextMarkup.h>
#include <rogue/UI/CompHelpers.h>
#include <rogue/UI/Controller.h>
#include <rogue/UI/Controls.h>
#include <rogue/UI/Frame.h>
#include <rogue/UI/ItemSelect.h>
#include <rogue/UI/Stats.h>
#include <rogue/UI/Theme.h>
#include <rogue/UI/Tooltip.h>

static constexpr cxxg::types::Position DefaultPos = {2, 2};
static constexpr cxxg::types::Size DefaultSize = {36, 12};
constexpr cxxg::types::Size TooltipSize = {40, 10};
constexpr cxxg::types::Position TooltipOffset = {1, 1};

struct StatsInfo {
  cxxg::types::Position Offset = {0, 0};
  const char *Short = "<unimp. Stat>";
  const char *Name = "<unimp. Stat>";
  const char *DefaultValue = "<unimp. Stat>";
};
static constexpr std::array<StatsInfo, 4> StatsInfos = {{
    {{0, 0}, "Str", "Strength", "<str>"},
    {{0, 1}, "Dex", "Dexterity", "<dex>"},
    {{(DefaultSize.X - 2) / 2, 0}, "Int", "Intelligence", "<int>"},
    {{(DefaultSize.X - 2) / 2, 1}, "Vit", "Vitality", "<vit>"},
}};

namespace rogue::ui {

std::string getStatDescription(std::string_view Stat) {
  using markup::Tag;
  using markup::tagged;
  using markup::taggedValue;
  // Attacks add the stat to their damage, then raise it by the stat in percent
  // (Components/Combat.cpp), armor rises by 0.5% per point (ArmorBuffComp)
  if (Stat == "Str") {
    return "Each point adds 1 " + tagged(Tag::Damage, "physical melee damage") +
           " and raises it by 1%.";
  }
  if (Stat == "Dex") {
    return "Each point adds 1 " +
           tagged(Tag::Damage, "physical ranged damage") +
           " and raises it by 1%. It also raises " +
           tagged(Tag::ActionPoints, "agility") +
           ", the action points gained per tick, each point a bit less.";
  }
  if (Stat == "Int") {
    return "Each point adds " +
           taggedValue(Tag::Mana, ManaPerInt, " max. mana") +
           " and faster mana regeneration. It adds 1 " +
           tagged(Tag::Damage, "magic damage") +
           " to attacks that deal it and raises it by 1%, and raises " +
           tagged(Tag::Defense, "magic armor") + " by 0.5%.";
  }
  if (Stat == "Vit") {
    return "Each point adds " +
           taggedValue(Tag::Health, HealthPerVit, " max. health") +
           " and faster health regeneration, and raises " +
           tagged(Tag::Defense, "armor") + " by 0.5%.";
  }
  return "";
}

StatsController::StatsController(Controller &Ctrl, StatsComp &Stats,
                                 entt::entity Entity, entt::registry &Reg)
    : BaseRectDecorator(DefaultPos, DefaultSize, nullptr), Ctrl(Ctrl),
      Stats(Stats), Entity(Entity), Reg(Reg) {
  ItSel = std::make_shared<ItemSelect>(Pos);

  // Str, Dex, Int, Vit
  for (const auto &SI : StatsInfos) {
    ItSel->addSelect<LabeledSelect>(
        SI.Short, SI.DefaultValue, Pos + SI.Offset,
        static_cast<unsigned>((DefaultSize.X - 6) / 2),
        Theme::getDefault().Stats);
  }
  // Each added select becomes the selected one, start on the first
  ItSel->select(0);

  Comp = std::make_shared<Frame>(ItSel, Pos, DefaultSize, "Stats");
}

bool StatsController::handleInput(int Char) {
  switch (Char) {
  case Controls::Info.Char: {
    auto SelIdx = ItSel->getSelectedIdx();
    const auto &SI = StatsInfos.at(SelIdx);
    Ctrl.addWindow(
        std::make_shared<Tooltip>(Pos + SI.Offset + TooltipOffset, TooltipSize,
                                  getStatDescription(SI.Short), SI.Name));
  } break;
  default:
    return ItSel->handleInput(Char);
  }
  return true;
}

std::string StatsController::getInteractMsg() const {
  // No [e] Spend: there are no stat points to spend yet
  std::vector<KeyOption> Options = {Controls::Navigate, Controls::Info};
  return KeyOption::getInteractMsg(Options);
}

namespace {

std::string getStatsStr(StatPoint Base, StatPoint Bonus) {
  return std::to_string(Base) + "+" + std::to_string(Bonus);
}

} // namespace

void StatsController::update() {
  BaseRectDecorator::update();
  ItSel->getSelect(0).setValue(getStatsStr(Stats.Base.Str, Stats.Bonus.Str));
  ItSel->getSelect(1).setValue(getStatsStr(Stats.Base.Dex, Stats.Bonus.Dex));
  ItSel->getSelect(2).setValue(getStatsStr(Stats.Base.Int, Stats.Bonus.Int));
  ItSel->getSelect(3).setValue(getStatsStr(Stats.Base.Vit, Stats.Bonus.Vit));
}

void StatsController::draw(cxxg::Screen &Scr) const {
  BaseRectDecorator::draw(Scr);

  auto DP = Pos + cxxg::types::Position{2, static_cast<int>(getSize().Y) - 7};
  addHealthInfo(Scr, DP, Reg, Entity);
  DP.Y++;
  addManaInfo(Scr, DP, Reg, Entity);
  DP.Y++;
  addAgilityInfo(Scr, DP, Reg, Entity);
  DP.Y++;
  addArmorInfo(Scr, DP, Reg, Entity);
  DP.Y++;
  addMeleeInfo(Scr, DP, Reg, Entity);
  DP.Y++;
  addRangedInfo(Scr, DP, Reg, Entity);
}

} // namespace rogue::ui
