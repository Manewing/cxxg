# Agent guide for cxxg

`cxxg` is a small C++17 library for drawing on the terminal (`lib/`) and a set
of console games built on it (`games/`): 2048, MasterMind, Tetris and Rogue, a
roguelike. Rogue is by far the largest part. See `README.md` for the full build
instructions.

Rogue's design, the decisions behind it and the mechanisms that are hard to
see in the code (the hub and its unlocks, levels, loot, crafting, saves, the
UI conventions) are described in `games/rogue/DESIGN.md`. Read the sections
that touch a change before making it, and update the document when a change
alters what it describes. Decisions taken in a discussion with the owner go
into `DESIGN.md` with the change that implements them, also a decision not
to do something ("Deliberately not done"), so the reason survives the
discussion. Ideas and decisions that are not implemented yet are tracked
outside the repository.

## Layout

| Path | Contents |
| --- | --- |
| `lib/` | The `cxxg` terminal library: screen, rows, colors, input |
| `games/<game>/` | One directory per game, `include/` and `src/` |
| `games/rogue/DESIGN.md` | Rogue's design and the reasons behind it |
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

## Working on Rogue's code

- Services live in the registry context, one entry each (`Context.h`). Ask for
  only what the code uses, e.g. `getService<const ItemDatabase>(Reg)`, and
  register only that in tests with `setService`.
- A window that shows game state rebuilds it in `update()`; `draw()` only
  draws. Tests that draw a window call `Controller::update()` first.
- The window container uses some keys itself (Tab, `V`, `m`, `X`). A window
  that needs one of them claims it with `Widget::capturesKey()`.
- Texts shown to the player are tagged by meaning (`TextMarkup.h`). Pass text
  from the game data through `markup::escape` before it goes into a tagged
  text, a message or a dialog.

## Game data

- Edit the sources in `games/rogue/data/`, never the generated copies in the
  build directory.
- Recipe ids and item ids are positions in `crafting_db.yaml` and in
  `item_prototypes` of `item_db.json`, and save games store them. Add new
  recipes and items at the end. Removing or reordering them changes what
  existing saves hold: do it in one pass and say so in the commit message.
- A recipe can give ingredients back, e.g. `Fire Stone`. Look at the results
  before judging what a recipe costs, or ask `rogue_query recipe <name>`.
- Loot rolls do not put their slot back by default; a table needs one `null`
  slot per roll to drop nothing. Entities with built-in items get them from
  their loot table with weight `-1`, `auto_equip` and `drop_equipment: false`.
  See "Loot" in `DESIGN.md`.
- A new dungeon needs an entry in `level_db.json` (`dungeons`), the templates
  `seal_<id>` and `entrance_<id>` in `entity_db.json`, and both placed in the
  hub's `tiled_maps/default.tmx`. Neither a stand-in (`unlock`) nor its
  replacement may have a `serialization_id`, or saves made after the
  replacement fail to load.
- Every level needs a `level_exit` (where the player arrives) and a
  `level_entry` (the way down). Without a `level_exit` loading fails with
  "Could not find LevelStart in level".
- Generated levels cannot place exactly one of something. Put an entity that
  must exist into a hand-made level.
- `effect_executor` delays are ticks, not player actions; a player action
  takes several ticks. See "Turns and ticks" in `DESIGN.md`.
- Hand-made levels are drawn in Tiled: the sources are
  `data/tiled_maps/*.tmx`, exported to a `.tmj` next to the level config. For a
  new tile add it to `tiles_db.json`; for a new tile or entity run
  `PYTHONPATH=games/rogue/python games/rogue/scripts/setup_tiled_maps.sh build/games/rogue/data games/rogue/data`
  with `.venv/bin` first in `PATH`. It appends to the id map and never
  renumbers, so existing maps keep their tiles.
- Data changes must still validate against the schemas, the
  `rogue_json_schema_*` tests check this. `DataRulesTest` checks rules a
  schema cannot: every loot table is used, and every ingredient no recipe
  makes drops from an entity.

## Analysing the data

- `rogue_query` next to the `rogue` binary answers questions about the data
  with the game's own code; `rogue_query --help` lists its commands. It reads
  the data next to it, `--data <dir>` names another directory, and options
  like `--item-db <file>` replace single databases. Add `--json` to read the
  result in a script, and `--seed <value>` to repeat a simulation.
- Drop chances: `rogue_query loot common_chest 20000` opens a loot table and
  prints each item's chance and average count. `rogue_query item <name>
  <rolls>` prints the variants an item rolls.
- Where things come from: `rogue_query sources <item>` lists every entity and
  table that can drop an item, also through nested tables, with its chance;
  `rogue_query users <table>` the tables and entities that use a table;
  `rogue_query entity <name>` an entity's loot table and what it leaves
  behind. Drops count what the player gets: a creature's built-in equipment
  is not dropped.
- What a run yields: `rogue_query floors <dungeon> [runs]` generates the
  dungeon's floors and counts containers, creatures and their items per floor
  and per run, every creature killed. Breakables (trees, rubble, cocoons:
  health but no AI) are counted apart. Spawned creatures are not counted.
- What an item costs: `rogue_query recipe <name> [runs]` expands a recipe
  down to the materials and gives the runs of each dungeon that gather them.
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
  `crafting_db.yaml`, and `entity_db.json` gets the templates' inheritance
  resolved. Edit the sources, never the generated copies.

## Code style

- Format C++ with `clang-format` **20.1.7** (`.clang-format`, LLVM based). CI
  checks the formatting, and other versions format some constructs differently:
  `pipx install clang-format==20.1.7`.
- Follow the surrounding code: `UpperCamelCase` for types and variables,
  `lowerCamelCase` for functions, `///` doc comments, include guards named after
  the path (`ROGUE_UI_CRAFTING_H`).
- Prefer small, focused changes. Keep logic out of the UI where it can be
  tested on its own, e.g. in `InventoryHandler` instead of a window.
- Write a comment where the code alone does not say why, e.g. a rule the data
  relies on. Put design decisions that span several files into
  `games/rogue/DESIGN.md`.
- In `DESIGN.md`, comments and other documents, name where a value is set
  (a constant, a data key, a function) instead of copying it: starting
  stats, numbers of enemies, recipes or dungeons go stale with the next data
  change. Keep a number only where it is a requirement, like the 80x24
  terminal.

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
  Include the relevant `rogue_query` CLI tests or `pyrogue_tests` when a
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
  `rogue_query loot`.
- **The hub.** Check the map, not only the data: every stand-in reachable from
  the arrival, every entrance only past its seal. See
  `test/rogue/integration/HubTest.cpp`.

## Terminal size and UI

Rogue has to fit into an **80x24** terminal by default: a window is at most
79x22 (see "UI" in `DESIGN.md`).

- Test new windows on an 80x24 `cxxg::Screen`.
- Keep `getInteractMsg()` short, the HUD shows it after about 51 columns of
  player info, and list the full controls in the window.
- Reuse the keys of `ui::Controls` before adding new ones: Esc closes, up/down
  select or scroll, `q` shows info and `e` acts on the selection. In windows
  with tabs and columns Tab selects the next tab and left/right move the focus
  between the columns.

## Commits

- Subject: `<area>: <summary>`, e.g. `rogue: ...`, `cxxg/Screen: ...`, `ci: ...`.
  Bug fixes use `<area>: fix: <summary>`. Lower case, imperative, no period.
- The body explains why. Commit only the files belonging to the change, local
  scratch files and configs in the working tree are not part of the project.
