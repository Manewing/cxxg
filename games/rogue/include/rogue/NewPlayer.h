#ifndef ROGUE_NEW_PLAYER_H
#define ROGUE_NEW_PLAYER_H

#include <entt/entt.hpp>

namespace rogue {
struct GameConfig;
class ItemDatabase;
class CraftingDatabase;
class CraftingHandler;
} // namespace rogue

namespace rogue {

/// Gives a new player what the game config starts them with: the initial
/// items, equipped where possible, and the initial recipes. The player needs
/// an inventory and a player component.
/// \throws std::runtime_error if the config names an unknown item or recipe
void setupNewPlayer(entt::registry &Reg, entt::entity Player,
                    const GameConfig &Cfg, const ItemDatabase &ItemDb,
                    const CraftingDatabase &CraftingDb,
                    const CraftingHandler &Crafter);

/// Adds the initial recipes of the game config to the recipes the player
/// knows and keeps the others. Also used for a loaded save, so a save made
/// before a recipe became a starting recipe gets it too.
/// \throws std::runtime_error if the config names an unknown recipe
void learnInitialRecipes(entt::registry &Reg, entt::entity Player,
                         const GameConfig &Cfg,
                         const CraftingDatabase &CraftingDb);

} // namespace rogue

#endif // #ifndef ROGUE_NEW_PLAYER_H
