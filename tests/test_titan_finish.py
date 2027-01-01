"""Check embedded materials on the actual exported Titan 2.8 without importing Blender."""

import json
from pathlib import Path
import sys
import unittest

PROJECT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(PROJECT / "tools"))
from titan_scene import MAIN_SCENE, SPACE, read_glb


def paints(doc, node):
    for primitive in doc["meshes"][node["mesh"]]["primitives"]:
        yield doc["materials"][primitive["material"]], primitive


class ExportedFinish(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        scene = json.loads(MAIN_SCENE.read_text(encoding="utf-8"))
        cls.paths = {e["id"]: PROJECT / e["components"]["StaticModel3D"]["model"]
                     for e in scene["entities"] if e.get("sceneScope") == SPACE and
                     "StaticModel3D" in e["components"]}
        cls.ship = read_glb(cls.paths["151d83d3204b71b5"])
        if not any(n.get("extras", {}).get("titan_generation") == "2.8" for n in cls.ship["nodes"]):
            raise unittest.SkipTest("This paint belongs to the 2.8 export")

    def check_texture(self, doc, mat, primitive):
        self.assertIn("TEXCOORD_0", primitive["attributes"])
        texture = mat["pbrMetallicRoughness"]["baseColorTexture"]
        self.assertEqual(texture.get("texCoord", 0), 0)
        image = doc["images"][doc["textures"][texture["index"]]["source"]]
        self.assertEqual(image["mimeType"], "image/png")
        self.assertNotIn("uri", image)
        self.assertGreater(doc["bufferViews"][image["bufferView"]]["byteLength"], 0)

    def test_hull_and_unmarked_ceramic(self):
        nodes = self.ship["nodes"]
        shell, = (n for n in nodes if n["name"] == "Hull")
        panels = [n for n in nodes if n["name"].startswith("Sensor_Passive_")]
        self.assertTrue(panels)
        for node in [shell, *panels]:
            for mat, primitive in paints(self.ship, node):
                self.assertEqual(mat["name"], "Federation_Refit" if node is shell else "Federation_Cassette")
                self.assertFalse(any(mat.get("emissiveFactor", [])))
                self.check_texture(self.ship, mat, primitive)

    def test_fittings_have_local_textures_even_when_hidden_at_start(self):
        # Scope this check to Titan assets so it also works with other ships in Space.
        paths = [path for path in self.paths.values() if path.stem.startswith(
            ("front-", "port-turret-", "starboard-turret-", "top-gun-", "rear-gun-", "side-guns-"))
            and not path.stem.endswith("-empty")]
        self.assertTrue(paths)
        for path in paths:
            with self.subTest(asset=path.name):
                doc = read_glb(path)
                alloy = [(mat, p) for n in doc["nodes"] if "mesh" in n
                         for mat, p in paints(doc, n) if mat["name"] == "Federation_Alloy"]
                self.assertTrue(alloy)
                for mat, primitive in alloy:
                    self.check_texture(doc, mat, primitive)


if __name__ == "__main__":
    unittest.main()
