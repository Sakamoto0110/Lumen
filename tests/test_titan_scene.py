"""Exercise the Blender exporters' shared scene writer without loading Blender."""

import json
import os
from pathlib import Path
import re
import runpy
import sys
import unittest
from unittest.mock import MagicMock, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from titan_scene import BRIDGE, GEN27_ONLY, INSTALLABLE, MAIN_SCENE, SPACE, check_hull, check_weapons, merge_titan_scene, read_glb, stage_main_scene


def placement(key, x=0):
    return {"id": key, "components": {"StaticModel3D": {"model": "shared.glb", "x": x}}}


class InstalledTitanTests(unittest.TestCase):
    def test_hull_matches_the_authored_generation_and_layout(self):
        project = MAIN_SCENE.parents[1]
        scene = json.loads(MAIN_SCENE.read_text(encoding="utf-8"))
        hull, = (e for e in scene["entities"] if e["id"] == "151d83d3204b71b5")
        self.assertEqual(hull["sceneScope"], SPACE)
        if hull["name"] == "Titan Gen2":
            self.skipTest("The legacy 2.5 export has no generation tag")
        version = hull["name"].removeprefix("Titan Gen")
        self.assertIn(version, ("2.7", "2.8"))
        with patch.dict(os.environ, TITAN_GEN=version):
            layout = runpy.run_path(str(project / "assets/titan/source/fuso_layout.py"))
        glb = project / hull["components"]["StaticModel3D"]["model"]
        check_hull(glb, layout)
        other = "2.8" if version == "2.7" else "2.7"
        with self.assertRaisesRegex(ValueError, "generation"):
            check_hull(glb, {**layout, "GEN": other})
        with self.assertRaisesRegex(ValueError, "radiator"):
            check_hull(glb, {**layout, "RADIATORS_TOP": [("Mismatch", [1], 0, 0)]})

    def test_the_game_starts_with_few_weapons(self):
        project = MAIN_SCENE.parents[1]
        with patch.dict(os.environ, TITAN_GEN="2.8"):
            layout = runpy.run_path(str(project / "assets/titan/source/fuso_layout.py"))
        glb = project / "models/titan-gen2-current.glb"
        check_weapons(glb, layout, "start")
        with self.assertRaisesRegex(ValueError, "PDCs"):
            check_weapons(glb, layout, "full")
        header = (project / "src/TitanWeaponBindings.hpp").read_text(encoding="utf-8")
        guns = [(int(now), int(most)) for now, most in re.findall(r'(\d+), (\d+), "[^"]*"}', header)]
        start, most = layout["MAIN_GUNS"]["start"], layout["MAIN_GUNS"]["most"]
        self.assertEqual(guns, [(start, most), (start, most), (1, 1), (1, 1)])
        for side in ("starboard", "port"):
            names = [n["name"] for n in read_glb(project / f"models/{side}-turret-elevation.glb")["nodes"] if "mesh" in n]
            self.assertEqual(len(names), start)
            self.assertIn(f'"models/{side}-turret-outer-guns.glb"', header)
        # What the game can install is in the scene once, out of sight, and the empty side sets show their doors.
        placed = {e["id"]: e["components"]["StaticModel3D"] for e in json.loads(MAIN_SCENE.read_text(encoding="utf-8"))["entities"]
                  if e["id"] in INSTALLABLE.values()}
        self.assertEqual({key: model["model"] for key, model in placed.items()}, {key: f"models/{name}.glb" for name, key in INSTALLABLE.items()})
        for model in placed.values():
            self.assertTrue((project / model["model"]).is_file())
            self.assertEqual(model["visible"], model["model"].endswith("-empty.glb"))


class TitanSceneTests(unittest.TestCase):
    def setUp(self):
        self.hull = placement("151d83d3204b71b5", 5)
        self.authored = [
            {**placement("0000000000000001"), "sceneScope": BRIDGE},
            {**placement("0000000000000002"), "sceneScope": SPACE},
        ]
        previous = {**placement(self.hull["id"]), "sceneScope": SPACE}
        previous["components"]["Custom"] = {"v": 1}
        self.scene = {
            "format": "pixie-scene", "version": 2, "seed": 42, "worldDimension": "3d",
            "sceneScopes": [{"id": SPACE, "name": "Space"}, {"id": BRIDGE, "name": "Bridge"}],
            "entities": [previous, *self.authored],
        }

    def test_switch_generations_preserves_authored_entities_and_components(self):
        large = [self.hull, *(placement(key) for key in sorted(GEN27_ONLY))]
        upgraded = merge_titan_scene(self.scene, large)
        self.assertEqual(upgraded, merge_titan_scene(upgraded, large))
        self.assertEqual(upgraded["entities"][-2:], self.authored)
        extras = upgraded["entities"][1:-2]
        self.assertEqual({e["id"] for e in extras}, GEN27_ONLY)
        self.assertTrue(all(e["sceneScope"] == SPACE for e in extras))

        installable = merge_titan_scene(upgraded, [*large, *(placement(key) for key in INSTALLABLE.values())])
        self.assertEqual(len(installable["entities"]), len(upgraded["entities"]) + len(INSTALLABLE))
        self.assertEqual(merge_titan_scene(installable, large), upgraded)
        small = merge_titan_scene(upgraded, [self.hull])
        expected = json.loads(json.dumps(self.scene))
        expected["entities"][0]["components"]["StaticModel3D"]["x"] = 5
        self.assertEqual(small, expected)
        self.assertEqual(merge_titan_scene(small, large), upgraded)

    def test_invalid_input_never_replaces_a_different_scope(self):
        with self.assertRaises(ValueError):
            merge_titan_scene(self.scene, [self.authored[0]])
        with self.assertRaises(ValueError):
            merge_titan_scene(self.scene, [self.hull, self.hull])
        with self.assertRaises(ValueError):
            merge_titan_scene(self.scene, [])
        for change in ({"version": 1}, {"sceneScopes": self.scene["sceneScopes"][:1]}):
            with self.assertRaises(ValueError):
                merge_titan_scene({**self.scene, **change}, [self.hull])

    def test_writer_reads_canonical_scene_and_writes_only_to_stage(self):
        stage = MagicMock()
        with patch("titan_scene.MAIN_SCENE") as canonical:
            canonical.read_text.return_value = json.dumps(self.scene)
            stage_main_scene(stage, [self.hull])
            canonical.write_text.assert_not_called()
        target = stage / "main.scene"
        target.read_text.assert_not_called()
        written = json.loads(target.write_text.call_args.args[0])
        self.assertEqual(written, merge_titan_scene(self.scene, [self.hull]))


if __name__ == "__main__":
    unittest.main()
