#include <rogue/Components/Level.h>
#include <rogue/Components/Player.h>
#include <rogue/Components/Transform.h>
#include <rogue/Context.h>
#include <rogue/EntityDatabase.h>
#include <rogue/Level.h>
#include <rogue/LevelDatabase.h>
#include <rogue/Systems/UnlockSystem.h>

#include <vector>

namespace rogue {

UnlockSystem::UnlockSystem(Level &L) : System(L.Reg), L(L) {}

void UnlockSystem::update(UpdateType) {
  auto View = Reg.view<const UnlockComp>();
  if (View.empty() || !L.hasPlayer()) {
    return;
  }

  const auto &Cleared = Reg.get<PlayerComp>(L.getPlayer()).ClearedDungeons;
  const auto Unlocked =
      getService<const LevelDatabase>(Reg).getUnlocked(Cleared);

  std::vector<entt::entity> StandIns;
  for (const auto &[Entity, UC] : View.each()) {
    auto It = Unlocked.find(UC.Kind);
    if (It != Unlocked.end() && It->second.count(UC.Id)) {
      StandIns.push_back(Entity);
    }
  }

  const auto &EntityDb = getService<const EntityDatabase>(Reg);
  EntityFactory Factory(Reg, EntityDb);
  for (const auto Entity : StandIns) {
    const auto Replacement = Factory.createEntity(
        EntityDb.getEntityTemplateId(Reg.get<UnlockComp>(Entity).Replacement));
    const auto *StandInPos = Reg.try_get<PositionComp>(Entity);
    if (auto *PC = Reg.try_get<PositionComp>(Replacement); PC && StandInPos) {
      PC->Pos = StandInPos->Pos;
    }
    Reg.destroy(Entity);
  }
}

} // namespace rogue
