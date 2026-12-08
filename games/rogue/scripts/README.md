# Rogue scripts

All scripts need the Python modules in `games/rogue/python` on `PYTHONPATH`
(the `.env` file in the repository root sets it for editors that read it).
The build passes it automatically.

## Used by the build and the tests

These only need the packages from `requirements.txt`.

| Script | Purpose |
| --- | --- |
| `schema_processor.py` | Resolves the references between the JSON schemas in `data/schemas` |
| `yaml_json.py` | Converts a YAML file to JSON and back, used for `crafting_db.yaml` |
| `entity_db_post_process.py` | Resolves the inheritance between entity templates in `entity_db.json` |
| `validator.py` | Validates JSON files against a schema, used by the schema tests |

## Editors and viewers

These are started by hand and need the packages from `requirements-tools.txt`
and a Python with Tk. `<bin dir>` is `games/rogue` in the build directory, it
holds the `rogue`, `rogue_query` and `map_viewer` binaries.

| Script | Purpose |
| --- | --- |
| `entity_viewer.py --item_db <file> --entity_db <file> --bin_dir <bin dir>` | Views and edits the entity database |
| `loot_viewer.py <item db> <bin dir>` | Views and edits items, item effects and loot tables |
| `schema_ui.py --schema-files <files> --path <schema path>` | Opens the editor generated for one object of a schema |
| `tiled_id_map_gen.py` | Generates the tile set image and the id map for the Tiled map editor |
| `setup_tiled_maps.sh <build data dir> <source data dir>` | Runs `tiled_id_map_gen.py` for the files in `data/tiled_maps` |

## Helpers

| Script | Purpose |
| --- | --- |
| `clean_cfg.py <files>` | Sorts the keys of JSON and YAML files and indents them, in place |
| `rgb.py <hex>` or `rgb.py <r> <g> <b>` | Converts a color and prints it in the terminal |
