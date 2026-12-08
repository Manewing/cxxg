# Rogue design

This document describes how Rogue is meant to play and why its mechanisms
work the way they do: the decisions behind the code and the data that a
reader cannot get from the code alone. The game data in `data/` is the source
for numbers and lists; this document names the keys to look at. Working rules
for changing the code (build, tests, style, commits) are in `AGENTS.md` at the
top of the repository.

## A run

- A new game starts in the hub with the same base stats for every
  character (`PlayerComp::createPlayer` in `src/Components/Player.cpp`) and
  the starting items and recipes of `data/game_config.json`
  (`initial_items`, `initial_recipes`). The starting items are equipped.
- The hub holds one entrance per dungeon, each behind a seal. At the start
  only the Old Sewers are open.
- Entering a dungeon asks first. Once inside, there is no way back to the hub
  before the dungeon's end.
- A dungeon is cleared by leaving it past its last floor. The player is put
  back into the hub next to the entrance, the clear is recorded and the hub
  opens what the clear unlocks.
- The goal is to open the final gate in the hub and leave through it.
  Clearing the Troll Dungeon or the Blob Cave opens it. Leaving asks first,
  then a win screen shows how many of the dungeons the player cleared out of
  all dungeons in `level_db.json`. A key starts a new game.
- When the player dies, the game is over and a key starts a new game. A seed
  given on the command line is kept for the new game (`src/main.cpp`).
- The character grows only through items. Base stats never change, there is
  no experience and there are no stat points to spend.

## The hub

The hub is the level of the `dungeon_sweeper` game world
(`initial_game_world` in the game config). It stays in memory for the whole
game; a dungeon is built as a sub-world beside it and dropped when the player
leaves it (`src/GameWorld.cpp`, `DungeonSweeper`).

### The map

- The map is the Tiled map `data/tiled_maps/default.tmx`, exported to
  `data/levels/default.tmj`. It was generated once by a script as a
  draft; the `.tmx` is its source since then.
- The player arrives in a central hall with galleries around it. A wooden
  living area off the hall holds the stash and the spot for the work bench.
- Every dungeon has its own section, cut off by the dungeon's seal, with the
  entrance inside. The first dungeons lie to the south, harder ones further
  away, and the gate chamber with the final gate is in the north. Each
  section is built in its dungeon's style: rooms and corridors for the
  sewers, the forge and the trolls, caves for the others.
- The hub has a `level_exit` (the arrival point) and no `level_entry`.
- The bones in the hub are `decor_skeletal_remains`: searching them only
  shows a message (`message_interact`). Skeletal remains in the dungeons hold
  loot and may wake a ghost, so the hub must not use them.
- `test/rogue/integration/HubTest.cpp` checks the map itself: a seal for
  every dungeon and a spot for every hub unlock, every stand-in reachable from
  the arrival, and every entrance reachable only past its seal.

### Stand-ins and unlocks

What a clear unlocks appears in the hub through stand-ins. A stand-in carries
`"unlock": {"type": ..., "id": ..., "replacement": "<template>"}`
(`UnlockComp`). `UnlockSystem` (`src/Systems/UnlockSystem.cpp`) compares the
stand-ins with what the player's cleared dungeons unlock and replaces each
unlocked stand-in with a fresh entity of its replacement template, in its
place.

- Unlock types are `entrance` (the id is a dungeon id) and `hub` (the id
  names something in the hub: `work_bench`, `healer`, `shop`,
  `final_gate`). The schemas allow only these two.
- Stand-ins in the data:
  - `seal_<id>` (from `base_dungeon_seal`, a sealed arch `=`): replaced by a
    `closed_door`. The entrance `entrance_<id>` stands inside the section
    behind it. Every dungeon has both templates; the seal is the stand-in
    also for the Old Sewers, which are open from the start, so it opens on
    the first update.
  - `spot_work_bench`, `spot_healer`, `spot_shop` (from `base_hub_spot`, an
    "Empty Spot" `_`): replaced by `work_bench`, `healer` and `shop`.
  - `sealed_final_gate`: replaced by `final_gate`, whose `game_exit` action
    ends the game with a win.
- A seal only says that the way is sealed. It does not tell where it leads
  or what opens it.
- Replacing instead of hiding needs no rules for what is visible or can be
  interacted with, and the replacement is an ordinary template.
- The system runs on every update of every level. It does nothing in a level
  without stand-ins or without the player. Running on every update covers
  both a fresh clear and a loaded save, and it publishes no messages, so
  loading a save or coming back shows the right state silently.
- Neither a stand-in nor a replacement may have a `serialization_id`. The
  replacement is created fresh, so saved state for it would be lost, and a
  save made after the replacement has no state for the stand-in, so loading
  it would fail ("Door not found"). A data test checks this
  (`test/rogue/integration/EntitiesTest.cpp`).

### Services of the hub

- The stash is a chest with its own inventory and starts empty. It is the
  only entity besides the player whose state is saved.
- The work bench is unlocked by clearing the Arachnoth Nest. It keeps no
  state: its action only publishes a `CraftEvent` for the bench window.

## Dungeons and the unlock order

The dungeons are listed in `data/level_db.json` (`dungeons`), keyed by their
id. The hub map, the entrances and the save use these ids.

- Fields: `display_name` and `description` (entrance name, target window,
  enter dialog), `has_boss` (enter dialog), `game_world` and `level_config`
  (how the dungeon is built), `start_unlocked`, and `unlocks`, a list of
  `{"type", "id"}` like the slots of the loot tables.
- An entrance names its dungeon (`"world_entry": {"dungeon": "<id>"}`) and
  takes its name, description and action text ("Enter Sewers") from the
  level database when it is created. The entrance templates hold no text of
  their own.
- `has_boss` only says that a boss waits at the end, never which. The
  descriptions do not name the boss either. There is no floor count in the
  data.
- Each dungeon says what its clear unlocks; there are no tiers. Several
  dungeons may unlock the same thing; the first clear counts.
- The order starts small and widens the player's options slowly: the first
  clear only opens another entrance, the hub's services (work bench, healer,
  shop) come one at a time with the next clears, and the final gate opens
  only after the dungeons furthest along. Dungeons with a boss unlock like the
  others. The order itself is in `level_db.json` and may change; keep this
  intent when changing it.
- `LevelDatabase::getUnlocked` (`src/LevelDatabase.cpp`) is the only code
  that knows the graph: what is open at the start plus the unlocks of every
  cleared dungeon. The player stores only the cleared dungeon ids
  (`PlayerComp::ClearedDungeons`); everything unlocked is derived from them.
  A change of the graph therefore applies to existing saves too. Cleared ids
  the data no longer has are skipped.
- Loading the level database fails if an `entrance` unlock names an unknown
  dungeon.

### Entering and clearing

- The entrance's action publishes a `SwitchGameWorldEvent`; `Game` opens a
  yes/no dialog: "Enter the Sewers? A boss waits at its end. There is no way
  back until then." The boss sentence appears only with `has_boss`. The
  dialog starts on No, so pressing `e` twice does not enter
  (`src/UI/EnterDungeon.cpp`).
- The same entrance always leads to the same dungeon, with a new layout on
  every entry: the seed changes with every switch and with the entrance's
  position (`DungeonSweeper::switchWorld`).
- Inside a dungeon, the floors already visited are kept, and the player can
  go back up to them. The `level_exit` of the first floor leads to level -1,
  which does not exist: the game only writes "One can never leave..." to the
  history (`Game::switchLevel`). That is how "no way back" works.
- Taking the `level_entry` of the last floor leaves the dungeon. Clearing
  does not require killing the boss; leaving past the last floor is enough.
- The clear is recorded on the player (`DungeonSweeper::recordClear`) and
  announced: "You cleared the X.", one "The seal on the entrance to the Y
  fades." per newly unlocked entrance, and "Something has changed in the
  hub." once if anything in the hub is new. Clearing a dungeon again records
  and tells nothing. Dying in a dungeon records nothing.

## Levels

- Every level has its own `entt::registry` and runs the same fixed list of
  systems (`Level::Level` in `src/Level.cpp`). All levels share one event
  hub. When the player changes levels, the player entity is copied into the
  new level's registry with all its components (`PlayerComp::movePlayer`).
- Only the current level is updated. A floor the player left stands still
  until the player comes back.
- Services live in the registry context, one entry per service
  (`include/rogue/Context.h`). `GameContext::install` registers the event
  hub and, read-only, the item, entity, level and crafting databases and the
  `CraftingHandler`; the `Level *` has its own entry. The databases do not
  change once loaded. Level generators install the services as soon as the
  level exists, before they create its entities, so assemblers can use them;
  an entrance looks up its dungeon this way.

### Level configs

A level config (`data/levels/**/*.json`) maps characters to entity templates
(`entities`) and names a map (`map.type`):

- `generated`: a ymir generator config (`.cfg`) with builders and placers;
- `designed`: a text map (`.map`);
- `tiled`: a Tiled map exported to `.tmj`, with the id map
  `tiled_maps/tiled_id_map.json`;
- `composite`: a list of level configs, each with `end`, the last floor index
  it covers. `levels/sewers/l1.json` has `sewers.json` with `end: 1` (floors
  0 and 1) and `fat_rat.json` with `end: 2` (floor 2), so the dungeon has
  three floors;
- `empty`.

### Entries and exits

- Every level needs a `level_exit` and a `level_entry`, except that the hub
  has no `level_entry`. The names are from the level's point of view: the
  player arrives at the `level_exit` (`LevelStartComp`), the way back up, and
  the `level_entry` (`LevelEndComp`) leads down. The level generator sets
  their targets to the level's index minus one and plus one.
- Without a `level_exit`, creating the player fails with "Could not find
  LevelStart in level".

### Generated and hand-made levels

- Generated levels place entities per room (`room_entity_placer`): a share of
  the rooms (`room_percentage`), then `room_count_min` to `room_count_max` in
  each chosen room. There is no total per level, so a generated level cannot
  promise exactly one of something. An entity that must exist goes into a
  hand-made level. Example: the Rune Forge's halls placed a work bench in a
  share of their rooms, which left many floors without one; the hand-made
  Forge Heart always has one.
- Hand-made levels are drawn in Tiled. A tile id in a `.tmj` is the position
  in `tiled_id_map.json` plus one. The id map is only appended to, never
  renumbered, so existing maps keep their tiles. Templates removed from the
  entity database keep their ids; the tile set generator
  (`scripts/tiled_id_map_gen.py`) draws them as "removed".

### Scripted effects

`effect_executor` gives an entity a list of effects, each with a delay range.
The first effect fires on the first tick after the level is created; after
each effect the next one waits for its delay. The timer runs whether the
player is near or not, but only while the level is the current one
(`updateEffectExecutor` in `src/Systems/AttackAISystem.cpp`). The delays are
ticks, not player actions; see "Turns and ticks".

## Turns and ticks

- The game advances in ticks. Every tick each entity gains action points in
  proportion to its agility (`src/Systems/AgilitySystem.cpp`). Agility
  follows Dex on a log scale (`src/Systems/StatsSystem.cpp`), so more Dex
  helps less and less.
- After the player's input the game runs ticks until the player has the AP
  for a move (`MovementComp::MoveAPCost`) again. A player action therefore
  takes several ticks, fewer with more Dex.
- Data that counts in ticks, like `effect_executor` delays, has to be read
  with this ratio in mind: a delay that looks long in ticks is only a few
  player actions.
- Keys handled inside a window (scrolling, selecting) take no tick. Closing
  the last open window passes a tick.

## Loot

- Loot tables are in `data/item_db.json` (`loot_tables`). Entities name their
  table in `entity_db.json` (`"inventory": {"loot_table": ...}`), usually
  inherited from their base template. Inheritance (`from_template`) is
  resolved when the build copies the data (`scripts/entity_db_post_process.py`).
- A table has a number of `rolls` and weighted slots. A slot is an item with a
  count range, a reference to another table, or `null` (nothing).
- Slots with weight `-1` always drop, in addition to the rolls.
- By default a roll does not put its slot back: each slot can drop at most
  once per opening (`LootTable::fillLootNoReturns`). With two rolls, a single
  `null` slot is used up by the first roll and the second roll always drops
  something; tables that should often drop nothing have one `null` slot per
  roll, e.g. `common_rat`. A table can set `"pick_and_return": true` to put
  slots back; no table does today.
- Loot rolls use the global random engine, not the level seed. The same seed
  gives the same map but different loot.
- Creatures with built-in items (claws, plating, a turret's weapon) get them
  from their loot table with weight `-1` and `auto_equip`;
  `drop_equipment: false` keeps them from dropping. Examples:
  `fungus_cap_turret`, the constructs of the Rune Forge.
- `rogue_query loot <table>` simulates a table and gives the numbers for any
  claim about drops.
- Every loot table is used by an entity, another table or an item's
  enhancements, and every ingredient that no recipe makes drops from an
  entity (`test/rogue/integration/DataRulesTest.cpp`). Thresholds on what a
  run yields can follow there once the numbers are known.
- How much a run yields is measured, not set: chests and creatures are placed
  in a share of the rooms, so their number varies from floor to floor.
  `rogue_query floors <dungeon>` generates a dungeon's floors over many runs
  and counts the containers, creatures and the items they leave, per floor
  and per run. Loot is rolled when an entity is created, so the generated
  floors hold the real items.
- The survey assumes every creature is killed, as a player who clears the
  dungeon does. Breakables are counted apart: an entity with health but no
  AI (`attack_ai`, `search_ai`, `wander_ai`), like a tree, rubble or a
  cocoon. A player breaks only some of them, and the groves hold hundreds of
  trees, so `rogue_query recipe` leaves their items out of a run's yield
  unless `--breakables` asks for them. Entities spawned during play (hatchlings from a
  cocoon, a ghost from remains) and their loot are not counted, though they
  can be farmed; the survey lists their spawners. The tools back up a
  feeling from play testing with numbers, they need not be exact.

## Items and crafting

### Item and recipe ids

- An item's id is its position in `item_prototypes` of `item_db.json`
  (`src/ItemDatabase.cpp`). A recipe's id is its position in
  `crafting_db.yaml` (`CraftingDatabase::addRecipe`). Save games store both,
  so inserting, reordering or removing items or recipes changes what existing
  saves hold. New recipes go at the end of the file.

### What a recipe costs

`rogue_query recipe <name>` expands a recipe down to the materials found in
the dungeons and sets each next to its yield per run of every dungeon
(`getRecipeCost` in `src/Query/RecipeCost.cpp`).

- An item a recipe gives back, like the Fire Stone, is needed once on hand,
  not per craft. If no loot drops it, it is crafted once.
- An ingredient that drops is a material even if a recipe makes it, e.g.
  Rune Dust: crafting it needs Fairy Dust, which only blood fairies leave.
  `--craft <item>` crafts it all the same, `--craft-all` crafts everything a
  recipe makes.
- The needs of an item are added up before its crafts are rounded up, as a
  player crafts the whole amount at once.

### The work bench

All crafting happens in one window, opened from a work bench
(`src/UI/Crafting.cpp`). It uses the largest window size and has three
columns and four tabs:

- Forge (equipment and consumables) and Refine (crafting materials) craft
  known recipes: `x` once, `A` as often as the inventory allows. Unknown
  recipes are listed as `??? (<result type>)`.
- Imbue merges the effects of crafting materials into an item, in the order
  they are added, with a preview of the result. It offers only materials
  that pass the item's `enhancement_type_filter` and whose effects apply to
  the item; matching on all capability flags once let a healing food match
  the empty skill effect of armor and get used up for nothing.
- Salvage dismantles one item or the whole stack and reports the results.
- Tab selects the next tab (the window claims Tab with
  `Widget::capturesKey`), left and right move the focus between the
  columns, up and down select in the focused column or scroll the result
  column, `q` shows the item of the focused column.
- The bench takes ingredients from the player's inventory only.
- The bench crafts known recipes only. Discovering recipes by combining items
  at the bench, and storing items in the bench, were removed on purpose.

### Learning recipes

- A new game knows the recipes in `initial_recipes` of the game config
  (`setupNewPlayer` in `src/NewPlayer.cpp`). An unknown name stops the game
  at start. Loading a save adds the starting recipes it lacks and keeps its
  own (`learnInitialRecipes`), so a recipe that becomes a starting recipe
  reaches existing saves too. Starting items are not added on load.
  `test_game_config.json` lists no recipes.
- A Book of crafting teaches a random recipe the player does not know yet
  (`LearnRecipeEffect`).

### Returned ingredients

A recipe can list an item as an ingredient and as a result; the item comes
back. Fire Stone is an ingredient and a result of every recipe that uses it,
so it works as a tool: the first one costs its own recipe, after that it is
never used up. The bench lists it among both the ingredients and the results.

## Combat

- Block chance: a block buff gives the chance the player reads ("Chance to
  block 10%") against a normal attacker, twice that against a blinded
  attacker, at most 100% (`BlockBuffComp::getEffectiveBlockChance`).
- The Rune Forge's constructs wear Construct Plating: high physical and no
  magic armor (the `Construct Plating` item in `item_db.json`), never
  dropped. It makes magic the better weapon there, which no other dungeon
  teaches.
- Whom an effect reaches is given in target groups seen from the entity that
  uses it: `self`, `allies` (the others of its faction) and `others`
  (everyone else, also entities without a faction). Groups are bits, so any
  combination is possible (`TargetGroup` in
  `include/rogue/Components/RaceFaction.h`). Relative groups let the same
  skill work for the player and for enemies, since enemies use skills too.
- An area effect (`disc_area_hit_effect`) has two masks: `damage_targets`
  for the damage and its debuffs, by default `["others"]`, and
  `effect_targets` for the effect it attaches (`effect_name`). The second
  has no default and is required with an attached effect: a heal needs
  `["self", "allies"]` and a curse `["others"]`, so any default would be
  wrong for one of them.

## The first dungeons

- **Old Sewers** (`levels/sewers/old_sewers.json`): the run starts with one
  easy dungeon instead of a random one that could end in a boss. One
  generated floor with the sewers' look, fewer rooms and rats, no toxic rats,
  no arcane workshops, and bones that wake no ghost.
- **Rune Forge** (`levels/rune_forge/`): two generated floors of halls and a
  hand-made boss arena, the Forge Heart. Its enemies are of the race
  `construct` and the faction `enemy`, and it teaches target priority:
  - the Repair Drone heals the constructs near it, so it is the one to kill
    first;
  - the Sentry Turret never moves and shoots from range;
  - the Dormant Sentinel does not wander and waits until it sees the player;
  - the Spark Wisp is fast and weak, its spark can blind;
  - the Forge Golem, the boss, slams the ground twice, then calls a Spark
    Wisp, in a loop. Wisps never drop anything, so the calls are no source
    of loot. Its health and damage are close to the Fat Rat's.
  - The Forge Heart has a work bench next to the arrival.

## Text, colors and messages

### Markup

Texts shown to the player tag what their parts mean, e.g.
`Heals for {heal}18HP{/}` (`include/rogue/TextMarkup.h`). The UI's theme
(`src/UI/Theme.cpp`) gives each tag its color, so a kind of value looks the
same everywhere, and the colors are in one place.

- Tags name a meaning, not a color: `damage`, `heal`, `mana`, `stats`,
  `defense`, `ap`, `key`, the item types, the item qualities and others.
- Tags nest; `{{` is a literal brace; anything else stays in the text as it
  is.
- Text from the game data (item and entity names, save paths, error messages)
  goes through `markup::escape` before it enters a tagged text. A test reads
  the text of every item, plain and enchanted, and fails on a leftover brace.
- Tools and tests get the plain text from the same reader
  (`markup::toPlainText`), e.g. `rogue_query`.
- The apply texts of buffs for the history stay plain.

### Item texts

An item's tooltip lists, without blank or divider lines: its types, each in
its type's color (all equipment slots share one color), the enhance filter,
per capability a header with its costs and the effects, the effects only
crafting passes on in their own section, and the description last in grey
(`getItemText` in `src/UI/Item.cpp`). What an item does comes first so the
tooltip needs no scrolling. The quality color stays in the tooltip's title.

- An item's quality follows from the number of its effects (`uncommon` from
  two effects up to `legendary`). Messages name items in their quality color,
  and recipe names take the tag of the item they craft.
- The buffs window marks buffs with a green `+` and debuffs with a red `-`
  (`BuffBase::isDebuff`).
- The stat tooltips say what a point adds, with the numbers the game uses
  (`HealthPerVit`, `ManaPerInt` in `include/rogue/Systems/StatsSystem.h`).

### History and notifications

- The history keeps messages as tagged text; the history window and the
  notification line color them through the theme.
- The newest notifications show at the bottom of the screen, each for a few
  player turns (`MaxNotifications` and `NotificationLifetime` in
  `Game::Game`, `src/Game.cpp`; the lifetime is a feature of the
  `cxxg::Game` notifications). They age only when a game tick passed since the
  last draw, so keys inside a window do not age them. This keeps a clear's
  messages readable after the player arrives back in the hub.

### Remembered entities

Entities with `"remembered": true` (`RememberedComp`) stay on the map once
their tile was seen: out of sight they are drawn in the grey of the shadow,
like entities that block the line of sight. Level entries and exits, the hub's
entrances, seals, spots and gate, chests (also when looted), the work bench,
shops and doors are remembered. They are drawn as they are now, not as last seen.

## UI

- Rogue fits an 80x24 terminal. The HUD uses the first two rows; windows
  start at column 1, row 2, so a window is at most 79x22. The HUD shows the
  hint of the active window (`getInteractMsg()`) after about 51 columns of
  player info, so the hint has to be short and the window lists its full
  controls.
- Windows share one set of keys (`include/rogue/UI/Controls.h`): Esc closes,
  up and down select or scroll, `q` shows info about the selection and `e`
  acts on it (take, equip, add). Enter is read as `e` and `C` as Tab
  everywhere (`Controls::getRemappedChar`).
- The window container uses Tab (next window), `V` (previous window), `m`
  (move) and `X` (lay out) itself. A window that needs one of these keys
  claims it with `Widget::capturesKey()`.
- In windows with tabs and columns, like the work bench, Tab selects the next
  tab and left and right move the focus between the columns; the focused
  column is highlighted and the footer lists the window's keys.
- A window that shows game state rebuilds it in `update()`. The controller
  updates all windows before drawing them, and `draw()` only draws, so key
  handling acts on what the player sees, e.g. after the inventory changed in
  another window. `update()` only prepares what is drawn, so it runs before
  drawing and not after each key.
- A window closed while the container handles a key stays alive until the
  key is handled, so a callback can close every window, its own included.
- Yes/no dialogs start on No. The dismantle dialog names the item in its
  quality color in its title.

## Saves

- Saving works only in the hub (`DungeonSweeper::storeSaveGame` throws in a
  dungeon). Levels are not saved; the hub is rebuilt from the data, and
  stand-ins follow from the cleared dungeons.
- A save holds, per entity with a serialization id (`IdComp`): door states,
  inventories, equipment and player infos (known recipes and cleared
  dungeons). Today these are the player (`PlayerComp::createPlayer`) and the stash
  (`"serialization_id"` in `entity_db.json`). Items are stored by item id with their rolled
  specialization. Position, health and buffs are not stored; a loaded game
  starts at the hub's arrival.
- Loading reads the whole save before it resets the game, so a save that
  cannot be read keeps the current game. A save of an older format fails with
  "The save is from an older version of the game or damaged". Cleared
  dungeons the data no longer has are left out with a warning.
- What a save stores is part of the player's progress, so these must not
  break by accident: items and recipes are found again by their id, the
  player and the stash by their serialization id, and everything else is
  rebuilt from the data and the cleared dungeons. Loading restores every
  entity of the hub that has a serialization id and fails if the save has no
  state for one (`src/Serialization.cpp`), so giving a hub entity a new
  serialization id breaks every older save.
  `test/rogue/integration/HubTest.cpp` saves and reloads cleared dungeons and
  checks that a save that cannot be read keeps the game.
- Saves are not migrated between versions. A change of the save format, or
  removing items or recipes, makes older saves fail to load or load with other
  items; the commit that does it says so.

## Deliberately not done

- **No way out of a dungeon before its end.** The only way back to the hub is
  past the last floor, boss included. The enter dialog warns about it. An exit
  before the boss was rejected because it breaks this rule.
- **No random dungeon behind an entrance.** The random level tables were
  removed: the player could not tell what lay behind an entrance or whether a
  boss waited, and a run could start with the Fat Rat as a hard gate.
- **No keys and locked doors in the hub.** Entrances open by clears. The keys,
  their locked doors and the Workbench Key were removed.
- **No tiers.** Dungeons are not grouped or balanced by tier numbers; each
  names what its clear unlocks.
- **No spoilers.** The data and the dialogs never name a dungeon's boss, and a
  seal does not say where it leads.
- **No save migration.** Old saves may stop loading when the format or the
  data changes.
- **No stat points.** The stats window had an `[e] Spend` key that did
  nothing; it was removed until a progression gives points.
- **No crafting by trial.** The bench crafts known recipes only. The crafting
  redesign beyond the bench window (blueprints with material tags, imbue
  slots, salvage into a currency) is on hold.
- **No Craft action in the inventory.** Crafting happens at the bench only.
- **No separate window for a dungeon clear.** Messages stay on screen for a
  few turns instead, which helps every message.
- **Remembered entities are not drawn as last seen.** A tree cut down out of
  sight disappears from the map; this is accepted.
