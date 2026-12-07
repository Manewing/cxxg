#ifndef ROGUE_COMPONENTS_PLAYER_H
#define ROGUE_COMPONENTS_PLAYER_H

#include <entt/entt.hpp>
#include <functional>
#include <optional>
#include <rogue/CraftingDatabase.h>
#include <set>
#include <string>
#include <ymir/Types.hpp>

namespace rogue {
class EventHubConnector;
} // namespace rogue

namespace rogue {

using InteractionExecuteFn =
    std::function<void(EventHubConnector &, entt::entity, entt::registry &)>;

struct Interaction {
  std::string Msg;
  InteractionExecuteFn Execute = [](auto &, auto, auto &) {};
};

// FIXME allow having multiple action being caused by one interaction
struct InteractableComp {
  std::vector<Interaction> Actions;
  std::vector<InteractionExecuteFn> PreActionExecuteFns;
};

struct PlayerComp {
public:
  static entt::entity createPlayer(entt::registry &Reg, const std::string &Name,
                                   ymir::Point2d<int> Pos = {});
  static entt::entity copyPlayer(entt::registry &RegFrom,
                                 entt::registry &RegTo);
  static entt::entity movePlayer(entt::registry &RegFrom,
                                 entt::registry &RegTo);
  static void removePlayer(entt::registry &Reg);

public:
  std::optional<Interaction> CurrentInteraction;
  ymir::Dir2d MoveDir = ymir::Dir2d::NONE;
  bool IsReady = false;
  std::set<CraftingRecipeId> KnownRecipes;
  /// The dungeons the player left past their last floor, ids of the level
  /// database; what they unlock is derived from them
  std::set<std::string> ClearedDungeons;
};

} // namespace rogue

#endif // #ifndef ROGUE_COMPONENTS_PLAYER_H
