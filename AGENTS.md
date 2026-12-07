# Agent guide for cxxg

`cxxg` is a small C++17 library for drawing on the terminal (`lib/`) and a set
of console games built on it (`games/`): 2048, MasterMind, Tetris and Rogue, a
roguelike. Rogue is by far the largest part. See `README.md` for the full build
instructions.

## Layout

| Path | Contents |
| --- | --- |
| `lib/` | The `cxxg` terminal library: screen, rows, colors, input |
| `games/<game>/` | One directory per game, `include/` and `src/` |
| `games/rogue/data/` | Rogue's game data: items, entities, levels, crafting recipes |
| `games/rogue/data/schemas/` | JSON schemas the data is validated against |
| `games/rogue/scripts/`, `games/rogue/python/` | Python tools: data generation, validation, editors |
| `test/<game>/`, `test/lib/` | Unit and integration tests (GoogleTest) |
| `test/rogue/unit/`, `test/rogue/integration/` | Rogue's unit tests and the integration tests on the game's data |
| `test/rogue/common/` | Helpers shared by Rogue's tests, e.g. dummy items, `getDataDir()` |
| `tools/` | Developer tools for the whole repository, e.g. the coverage report |
| `third-party/` | Git submodules: entt, ymir, rapidjson, cereal, googletest |

Rogue uses an entity component system (entt). Components live in
`games/rogue/include/rogue/Components/`, systems in `.../Systems/` and the UI
windows in `.../UI/`.

## Rogue architecture notes

- Each level has its own `entt::registry`. Services live in its context, one
  entry each (`Context.h`): `GameContext::install` registers the event hub and,
  read-only, the item, entity, level and crafting databases and the
  `CraftingHandler`; the `Level *` has its own entry. Code asks for only what
  it uses, e.g. `getService<const ItemDatabase>(Reg)`, and tests register only
  that with `setService`. The databases are const once loaded. Level
  generators install the services before they create entities, so assemblers
  can use them, e.g. an entrance looks up its dungeon.
- UI windows derive from `ui::Widget`. A window that shows game state, e.g.
  an inventory that can change in another window, rebuilds it in `update()`.
  The controller updates all windows before drawing them, and `draw()` only
  draws, so key handling acts on what the player sees. Tests that draw a
  window call `Controller::update()` first.
- The window container uses some keys itself (Tab: next window, `m`: move). A
  window that needs one of them claims it with `Widget::capturesKey()`.

## Game data

- Recipe ids are the positions of the recipes in `crafting_db.yaml`, and save
  games store these ids. Add new recipes at the end; reordering or removing
  recipes changes what saved players know. Saves store items the same way,
  by their position in `item_db.json`.
- A recipe can give ingredients back: `Fire Stone` is an ingredient and a
  result of every recipe that uses it. Look at the results before judging what
  a recipe costs.
- Loot tables are in `item_db.json` (`loot_tables`). Each roll picks a slot by
  weight, a weight of `-1` always drops, and slots can refer to other tables.
  Entities name their table in `entity_db.json` (`loot_table`), inherited from
  their base template.
- A roll does not put its slot back. With two rolls, a single `null` slot is
  used up by the first roll and the second roll always drops something; tables
  use two `null` slots for that reason (`common_rat`). Measure with `loot_info`.
- Entities that carry built-in items (claws, plating) get them from their loot
  table with weight `-1` and `auto_equip`; `drop_equipment: false` keeps them
  from dropping. See `fungus_cap_turret` or the Rune Forge constructs.
- The dungeons are in `level_db.json` (`dungeons`): name, description, whether
  a boss waits at the end (never which), the level config and what clearing
  them unlocks. An entrance in the hub names its dungeon
  (`"world_entry": {"dungeon": "sewers"}`) and takes its name, description
  and action from it.
- What clearing unlocks appears in the hub through stand-ins: a sealed arch or
  an empty spot carries `"unlock": {"type": "entrance", "id": "sewers",
  "replacement": "<template>"}`. The `UnlockSystem` replaces it in place once
  the player's cleared dungeons unlock it, also right after loading a save.
  Neither may have a `serialization_id`: the replacement is created fresh,
  and a save made after the replacement has no state for the stand-in, which
  makes loading fail. Each dungeon has `seal_<id>` and `entrance_<id>`. In
  the hub the seal closes the only way into the dungeon's section and leaves
  a door, the entrance stands inside; also for dungeons open from the start.
  The tests in `test/rogue/integration/HubTest.cpp` check that every
  entrance is reachable only past a seal.
- Every level needs a `level_exit` and a `level_entry`. The names are from the
  level's point of view: the player arrives at the `level_exit`, the way back
  up, and the `level_entry` leads down. Without a `level_exit` loading fails
  with "Could not find LevelStart in level".
- `effect_executor` runs its effects in order, each followed by its delay in
  ticks, from the moment the level is created, whether the player is near or
  not. One player action is one tick.
- Generated levels place entities per room (`room_entity_placer`), so there
  is no way to ask for exactly one of something per level. Put an entity that
  must exist into a hand-made level.
- Hand-made levels are drawn in Tiled: the sources are
  `data/tiled_maps/*.tmx`, exported to a `.tmj` next to the level config. A tile
  id is the position in `tiled_maps/tiled_id_map.json` plus one. For a new tile
  add it to `tiles_db.json`; for a new tile or entity run
  `PYTHONPATH=games/rogue/python games/rogue/scripts/setup_tiled_maps.sh build/games/rogue/data games/rogue/data`
  with `.venv/bin` first in `PATH`. It appends to the id map and never
  renumbers, so existing maps keep their tiles. A removed template keeps its
  entry; the tile set marks it as removed.

## Analysing the data

- Drop chances: `loot_info` next to the `rogue` binary simulates a loot table
  and prints each item's chance and average count. Run it from the build data
  directory:
  `../loot_info item_db.json schemas/item_db_schema.json --loot-table common_chest 20000`.
  `--dump-item <name> <rolls>` prints the variants an item rolls.
- No tool lists which entity uses which table or counts the chests and
  enemies per floor yet; script it from `entity_db.json` and the level files.
- Use `.venv/bin/python` for scripts, it has `yaml` and the other packages.
- Check claims about balance and drops against the data or a simulation, and
  give the numbers. Reading recipes and tables by eye misses nested tables and
  returned ingredients.

## Build and test

Build out of tree with tests enabled and the Python from `requirements.txt`:

```
cmake -B build -DBUILD_TESTS=ON -DPYTHON_EXECUTABLE=$PWD/.venv/bin/python
cmake --build build
cd build && ctest --output-on-failure
```

- Run tests through `ctest` from the build directory. Some tests load schemas
  and data relative to their working directory and fail when the test binary
  is started from elsewhere.
- CI builds with `-DCXXG_WERROR=ON` on GCC, Clang (Linux, macOS) and MSVC
  (Windows). Keep the code free of warnings and portable. The coverage
  workflow runs `tools/coverage.py`, posts the coverage per directory as a
  comment on the pull request and in the job summary, and keeps the HTML
  report as its `coverage-report` artifact.
- CMake compiles through `ccache` when it is installed (`CXXG_CCACHE`), in CI
  and locally. It has no effect with the Visual Studio generators, CI uses
  Ninja everywhere.
- Rogue's data in the build directory (`build/games/rogue/data/`) is generated
  from `games/rogue/data/`. For example `crafting_db.json` is converted from
  `crafting_db.yaml`. Edit the sources, never the generated copies.
- Data changes must still validate against the schemas, the `rogue_json_schema_*`
  tests check this.

## Code style

- Format C++ with `clang-format` **20.1.7** (`.clang-format`, LLVM based). CI
  checks the formatting, and other versions format some constructs differently:
  `pipx install clang-format==20.1.7`.
- Follow the surrounding code: `UpperCamelCase` for types and variables,
  `lowerCamelCase` for functions, `///` doc comments, include guards named after
  the path (`ROGUE_UI_CRAFTING_H`).
- Prefer small, focused changes. Keep logic out of the UI where it can be
  tested on its own, e.g. in `InventoryHandler` instead of a window.

## Tests

Start with the behavior the documented interface or its callers require. A
reader should be able to tell why the expected result is correct without
reading the implementation.

- Rogue has two test executables. `unittest_rogue` (`test/rogue/unit/`) builds
  its inputs in the test, e.g. with `DummyItems` or a small JSON file it
  writes, and reads none of the game's data. `integrationtest_rogue`
  (`test/rogue/integration/`) loads the real data with
  `rogue::test::getDataDir()`, e.g. to check a template from `entity_db.json`
  or to drive a window with the real recipes. Put a test where its inputs
  belong, and shared helpers like `MessageRecorder` in `test/rogue/common/`.
- Add or update tests with every behavior change. Prefer small unit tests in
  `test/<game>/` or `test/lib/`. Name each test for its scenario and expected
  behavior. Cover relevant boundaries, empty inputs and errors. Keep each test
  focused on one behavior and use as many related assertions as it needs.
- Leave the coverage higher than you found it. Test the code a change adds or
  touches, even if it was untested before; parts of Rogue are hardly tested
  yet, like the UI windows and the systems.
- Keep setup small and inputs visible. Use a table of inputs and expected
  results when each case runs the same steps. If an `if/else` chooses the
  action or assertion, split the cases. A few repeated setup lines are fine
  when a helper would hide what matters.
- Use explicit expected values or reviewed reference data. Check test helpers
  too. A helper that calls or copies the production algorithm can reproduce
  the same bug in the expected result. Setup helpers can construct fixtures
  and collect observations. For property tests, state a simple property of
  the contract. For comparisons with an independent reference implementation,
  explain why the reference is trustworthy.
- Prefer `EXPECT_EQ` and standard matchers so failures identify the case,
  expected value and actual value. Compare complete collections when their
  contents are specified. For unordered results, preserve duplicate counts.
  Check order only when the interface promises it.
- Keep windows thin. Pass functions and classes the services, components or
  values they need so they can be tested independently. Prefer real
  dependencies when practical. Use doubles for expensive, nondeterministic
  or unavailable dependencies, and assert interactions only when required.
- Make tests pass in any order. Give each test its own mutable state and
  control time, randomness and external resources when they affect results.
  Investigate failures and flakes before editing a test. Keep assertions that
  protect required behavior, review changes to reference data and explain why
  any deleted test became obsolete or redundant.
- For a bug fix, verify the regression test fails for the original bug and
  passes with the fix. Report either check you could not perform.

### Selecting verification coverage

- Before changing a shared API, loader, schema or file format, trace its
  callers through `lib/` and `games/` and find their tests. For Rogue data,
  search JSON and YAML fixtures, templates, Python tools and CMake generation
  steps for the affected keys and names. For example, an entity can select a
  loot table by a string inherited from its base template.
- Rebuild affected targets and generated data, then run the CTest tests for
  the affected consumers from the build directory. Use `ctest -N` to see the
  registered names. For a crafting format change, for example, run
  `ctest --output-on-failure -R '(unit|integration)test_rogue|rogue_json_schema_.*crafting_db'`
  to exercise Rogue's crafting and UI tests and validate the generated JSON.
  Include the relevant `rogue_loot_info` CLI tests or `pyrogue_tests` when a
  change affects those consumers.
- Exercise new data values and forms through the loader and the code that uses
  them. Include nested references or explicit nulls when the format supports
  them and the change affects them. For a save-format change, save and reload
  through the game APIs and use the restored state. For example, verify that a
  player's saved recipe ID still selects the expected recipe.
- Use `tools/coverage.py` (Clang only) to find missed paths, especially in
  Rogue's UI windows and systems. For per-file coverage run
  `.venv/bin/python tools/coverage.py -R '(unit|integration)test_rogue' --files games/rogue/src/UI`.
  The HTML report in `build-coverage/coverage/html/` shows which lines ran.
  Inspect the assertions to see which wrong results could still pass.
- Report the test targets and end-to-end checks actually run, their results,
  and any relevant checks skipped with the reason.

### Examples

- **Unlocked dungeons.** For a small graph built with `addDungeon`, list
  each set of cleared dungeons with the complete `UnlockMap` it unlocks, e.g.
  `{"a"}` unlocks `{"entrance": {"a", "b", "d"}, "hub": {"work_bench"}}`.
  Include something two dungeons unlock and an unknown id. Writing the maps
  out catches a missing start entrance that a size check would miss.
  See `test/rogue/unit/LevelDatabaseTest.cpp`.
- **Dungeon lookup.** Test a registered dungeon by checking its fields. Test a
  missing id separately with `EXPECT_THROW` and `std::out_of_range`. Both
  cases can call `getDungeon` directly.
- **Wrapped lines.** At width 10, `"Hello to this World"` produces the ordered
  lines `{"Hello to ", "this World"}`. Compare the whole vector. A loop that
  only checks line widths would also pass if the last word disappeared.
  See `test/rogue/unit/UI/WordWrapTest.cpp`.
- **Crafting UI.** Use an 80x24 `cxxg::Screen` backed by a
  `std::stringstream`, drive input through `ui::Controller::handleInput` and
  call `update()` before drawing. Check the visible text and colors. For a
  recipe that returns a Fire Stone, write the expected remaining ingredients
  explicitly. See `test/rogue/integration/UI/CraftingTest.cpp` for the
  real-data fixture.
- **New enemies and levels.** Load the real databases from `getDataDir()`,
  create the entity with `EntityFactory` and check its components, equipped
  items and loot; generate a level with `LevelGeneratorLoader` over several
  seeds and count its entities by name. See
  `test/rogue/integration/ForgeEntitiesTest.cpp` and
  `test/rogue/integration/RuneForgeFloorTest.cpp`. Give drop chances from
  `loot_info`.

## Terminal size

Rogue has to fit into an **80x24** terminal by default.

- The HUD uses the first two rows. Windows start at column 1, row 2, so a
  window is at most 79x22.
- The HUD shows the hint of the active window after about 51 columns of player
  info. Keep `getInteractMsg()` short and list the full controls in the window.
- Test new windows on an 80x24 `cxxg::Screen`.

## UI conventions

Windows share one set of keys, defined in `ui::Controls`: Esc closes, up/down
select or scroll, `q` shows info about the selection and `e` acts on it (take,
equip, add). In windows with tabs and columns, like the work bench, Tab selects
the next tab and left/right move the focus between the columns; the focused
column is highlighted and the footer lists the window's keys. Reuse these keys
before adding new ones.

## Commits

- Subject: `<area>: <summary>`, e.g. `rogue: ...`, `cxxg/Screen: ...`, `ci: ...`.
  Bug fixes use `<area>: fix: <summary>`. Lower case, imperative, no period.
- The body explains why. Commit only the files belonging to the change, local
  scratch files and configs in the working tree are not part of the project.
