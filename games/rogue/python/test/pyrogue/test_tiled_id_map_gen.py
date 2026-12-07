#!/usr/bin/env python3

import importlib.util
import pathlib
import unittest

SCRIPTS_DIR = pathlib.Path(__file__).resolve().parents[3] / "scripts"
SCRIPT = SCRIPTS_DIR / "tiled_id_map_gen.py"


def load_script():
    spec = importlib.util.spec_from_file_location("tiled_id_map_gen", SCRIPT)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


# Pillow is in requirements-tools.txt, the build requirements lack it
@unittest.skipUnless(
    importlib.util.find_spec("PIL"), "Pillow is needed by the tile set"
)
class TestTileSetGenerator(unittest.TestCase):
    def test_entity_without_template_keeps_its_place(self) -> None:
        gen = load_script()
        tile = {"char": "#", "color": "#ffffff"}
        id_map = gen.TilesIdMap(
            [
                gen.EntityTileInfo(key="first", tile=tile),
                gen.EntityTileInfo(key="removed_door"),
                gen.ConfigTileInfo(key="wall", tile=tile),
            ]
        )
        generator = gen.TileSetGenerator(id_map, num_tiles_x=16)

        self.assertEqual(generator.generate_tileset(), 3)

        # The removed entity's tile is marked, not empty
        removed = generator.image.crop((128, 0, 256, 128))
        self.assertIsNotNone(removed.getbbox())

    def test_update_keeps_entities_without_template(self) -> None:
        gen = load_script()
        tile = {"char": "#", "color": "#ffffff"}
        id_map = gen.TilesIdMap(
            [
                gen.EntityTileInfo(key="removed_door"),
                gen.EntityTileInfo(key="kept"),
            ]
        )

        id_map.update([gen.EntityTileInfo(key="kept", tile=tile)])

        self.assertEqual([x.key for x in id_map], ["removed_door", "kept"])
        self.assertIsNone(list(id_map)[0].tile)


if __name__ == "__main__":
    unittest.main()
