# cxxg
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](./LICENSE) ![GitHub CI](https://img.shields.io/github/actions/workflow/status/Manewing/cxxg/build.yml)

A set of C++ console games for Linux, macOS and Windows together with a small library for accessing and modifying the terminal screen.

List of games:
- 2048
- MasterMind
- Tetris
- Rogue, a roguelike, see [its design](games/rogue/DESIGN.md)

# Build
In order to build `cxxg` you need a C++17 compiler, `cmake (version >= 3.20)` and Python (version >= 3.11).

1. Initialize submodules
    ```
    git submodule update --init --recursive
    ```

2. Install `cmake`:
    ```
    sudo apt install cmake # Ubuntu
    brew install cmake # Mac OS (brew)
    ```

3. Set up Python (version >= 3.11). The build runs Python scripts to generate
   the data of `rogue` and to validate it in the tests:
    ```
    python3 -m venv .venv
    .venv/bin/python -m pip install -r requirements.txt
    ```

4. Configure and build `cxxg`, default `BUILD_TESTS=OFF`. Without
   `PYTHON_EXECUTABLE` CMake uses the first Python 3 it finds, which needs the
   packages from `requirements.txt`:
    ```
    cd cxxg;
    mkdir build && cd build;
    cmake ../ -DBUILD_TESTS=[ON/OFF] -DPYTHON_EXECUTABLE=$PWD/../.venv/bin/python
    make
    ```
   Compiler warnings are only treated as errors with `-DCXXG_WERROR=ON`. The
   build type defaults to `Debug`, pass `-DCMAKE_BUILD_TYPE=Release` for an
   optimized build.

## Python requirements
| File | Used for |
| --- | --- |
| `requirements.txt` | Build and tests |
| `requirements-tools.txt` | Editors and viewers in `games/rogue/scripts`, includes the build requirements |

Both files are generated from the matching `.in` file and pin every package to
an exact version. To change or update a package, edit the `.in` file and
regenerate both files with [uv](https://docs.astral.sh/uv/), add `--upgrade` to
move all pins forward:
```
uv pip compile --universal --python-version 3.11 requirements.in -o requirements.txt
uv pip compile --universal --python-version 3.11 requirements-tools.in -o requirements-tools.txt
```

The editors and viewers need Tk and the Python modules in `games/rogue/python`:
```
.venv/bin/python -m pip install -r requirements-tools.txt
PYTHONPATH=games/rogue/python .venv/bin/python games/rogue/scripts/loot_viewer.py build/games/rogue/data/item_db.json build/games/rogue
```

# Formatting
The C++ sources are formatted with `clang-format` (version 20.1.7, configuration
in `.clang-format`), CI checks it:
```
git ls-files '*.cpp' '*.h' | xargs clang-format -i
```

# Screenshots
## 2048
![Screenshot 2048](doc/screenshots/2048.png)
## MasterMind
![Screenshot MasterMind](doc/screenshots/mastermind.png)
