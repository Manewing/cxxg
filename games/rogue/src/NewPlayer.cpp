#include <rogue/Components/Items.h>
#include <rogue/Components/Player.h>
#include <rogue/CraftingDatabase.h>
#include <rogue/GameConfig.h>
#include <rogue/InventoryHandler.h>
#include <rogue/ItemDatabase.h>
#include <rogue/NewPlayer.h>

namespace rogue {

void setupNewPlayer(entt::registry &Reg, entt::entity Player,
                    const GameConfig &Cfg, const ItemDatabase &ItemDb,
                    const CraftingDatabase &CraftingDb,
                    const CraftingHandler &Crafter) {
  auto &Inv = Reg.get<InventoryComp>(Player).Inv;
  for (const auto &ItCfg : Cfg.InitialItems) {
    auto ItId = ItemDb.getItemId(ItCfg.Name);
    Inv.addItem(ItemDb.createItem(ItId, ItCfg.Count));
  }

  InventoryHandler InvHandler(Player, Reg, Crafter);
  InvHandler.autoEquipItems();

  learnInitialRecipes(Reg, Player, Cfg, CraftingDb);
}

void learnInitialRecipes(entt::registry &Reg, entt::entity Player,
                         const GameConfig &Cfg,
                         const CraftingDatabase &CraftingDb) {
  auto &KnownRecipes = Reg.get<PlayerComp>(Player).KnownRecipes;
  for (const auto &Name : Cfg.InitialRecipes) {
    KnownRecipes.insert(CraftingDb.getRecipeId(Name));
  }
}

} // namespace rogue
