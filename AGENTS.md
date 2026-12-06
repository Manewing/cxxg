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
| `third-party/` | Git submodules: entt, ymir, rapidjson, cereal, googletest |

Rogue uses an entity component system (entt). Components live in
`games/rogue/include/rogue/Components/`, systems in `.../Systems/` and the UI
windows in `.../UI/`.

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
  (Windows). Keep the code free of warnings and portable.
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

- Add or update tests with every change in behavior. Unit tests sit next to the
  code they test in `test/<game>/`.
- Rogue's UI windows can be tested without a terminal: create a
  `cxxg::Screen` on a `std::stringstream`, drive the window through
  `ui::Controller::handleInput` and check the drawn text and colors. See
  `test/rogue/UI/CraftingTest.cpp`, which also uses the real game data from
  `ROGUE_DATA_DIR`.

## Terminal size

Rogue has to fit into an **80x24** terminal by default.

- The HUD uses the first two rows. Windows start at column 1, row 2, so a
  window is at most 79x22.
- The HUD shows the hint of the active window after about 51 columns of player
  info. Keep `getInteractMsg()` short and list the full controls in the window.
- Test new windows on an 80x24 `cxxg::Screen`.

## Commits

- Subject: `<area>: <summary>`, e.g. `rogue: ...`, `cxxg/Screen: ...`, `ci: ...`.
  Bug fixes use `<area>: fix: <summary>`. Lower case, imperative, no period.
- The body explains why. Commit only the files belonging to the change, local
  scratch files and configs in the working tree are not part of the project.
