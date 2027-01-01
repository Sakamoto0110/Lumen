"""Author a separate skinned operations uniform with the local IRIS workshop.

Run in Blender with --factory-startup and pass --workshop <Procedural-01>.
The committed GLB is enough to build and run Lumen without the workshop.
"""
import argparse
import json
import math
from pathlib import Path
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
APPEARANCE = {
    # Matte indigo base with lavender side tape, pale shoulders and brass trim.
    "teal": "8875bc", "teal light": "e1dbfe", "teal shade": "6a5794",
    "teal dark": "3a355f", "teal seam": "61578f",
    "navy": "494964", "navy shade": "363752", "navy seam": "2d2a42",
    "navy light": "626789", "navy cuff": "42405e",
    "accent": "c5b7ff", "gold": "f4c670", "canvas": "4d506d",
    "canvas hi": "747899", "canvas dark": "30334a", "rubber": "30334b",
    "sole": "1f2334", "pale": "f2edef",
}
MEDICAL = {
    "teal": "48a5a9", "teal light": "e2f7ee", "teal shade": "35787c",
    "teal dark": "2a474e", "teal seam": "345d68", "navy": "465a6a",
    "navy light": "637688", "accent": "8aede2", "gold": "ffbb70",
}


def boot(sign, side):
    """A cuff tied to the shin and a segmented flexible sole tied to the toes."""
    from geometry import Surface, mix, smooth
    from layout import LEG
    x = LEG[side][2][0]
    def bind(point):
        foot = mix("foot." + side, "toes." + side, smooth(-41, -97, point.z))
        return mix("calf." + side, foot, smooth(1302, 1361, point.y))

    o = Surface("11 • Deck boot." + side, "canvas", bind)
    # The ankle fits inside the quarter. A separate shaft overlaps the pants.
    shin = x + 3.5 * sign
    cuff = [
        (1179, shin, 10, 40, 41, 52), (1184, shin, 10, 42, 43, 53),
        (1193, shin, 10, 42, 43, 53), (1212, shin, 11, 40, 42, 46),
        (1221, shin, 11, 38, 40, 44), (1246, shin, 11, 35, 38, 42),
        (1299, x, 12, 28, 33, 36), (1321, x, 12, 28, 33, 35),
        (1335, x, 12, 29, 36, 34), (1355, x, 8, 28, 39, 37),
        (1373, x, 6, 28, 42, 37), (1395, x, 6, 27, 40, 36),
    ]

    def fabric(h, angle):
        if h < 1194:
            return "rubber"
        if h < 1203:
            return "accent"
        if h < 1214:
            return "navy light"
        if 1318 < h < 1336:
            return "gold" if sign * math.sin(angle) > .91 else "rubber"
        if math.cos(angle) > .72 and h < 1315:
            return "canvas hi"
        return "canvas"

    o.loft(cuff, fabric, N=24, steps=2)
    # Cross sections run heel to toe. Keep sole height identical to the base rig.
    last = None
    for d, w, h in [(51, 13, 1394), (46, 23, 1379), (28, 29, 1372), (4, 32, 1365),
                    (-20, 31, 1367), (-38, 30, 1377), (-49, 30, 1382), (-59, 30, 1390),
                    (-69, 33, 1394), (-88, 36, 1400), (-100, 37, 1401), (-121, 36, 1405),
                    (-139, 31, 1410), (-149, 20, 1418), (-152, 8, 1429)]:
        mid = x + sign * (1.2 - .052 * d)
        profile = [(-1, 1461), (-1, 1450), (-1, 1444), (-.94, 1437),
                   (-.92, .4 * 1437 + .6 * h), (-.76, h + 4), (-.45, h), (.45, h),
                   (.76, h + 4), (.92, .4 * 1437 + .6 * h), (.94, 1437),
                   (1, 1444), (1, 1450), (1, 1461), (.82, 1465), (-.82, 1465)]
        row = [o.vert((mid + a * w, y, d)) for a, y in profile]
        if last is None:
            o.poly(row, "canvas dark")
        else:
            vamp = "rubber" if d <= -100 else "navy light" if d in (-49, -69) else "canvas"
            edge = "accent" if -110 < d < -40 else "navy light"
            materials = ["sole", edge, "rubber"] + [vamp]*7 + ["rubber", edge] + ["sole"]*4
            o.connect(last, row, lambda i: materials[i])
        last = row
    o.poly(list(reversed(last)), "rubber")
    return o


def tailor(top):
    import wardrobe
    # A broad ivory yoke and unit number are readable from the follow camera.
    pi = math.pi
    panel = wardrobe._panel
    for s in (-1, 1):
        panel(top, "pale", [(336, s*.62, s*2.5), (352, s*.54, s*2.62),
                            (368, s*.72, s*2.86), (379, s*1.21, s*2.98)], 3.1)
        panel(top, "teal light", [(473, s*1.95, s*2.02), (531, s*2.16, s*2.24),
                                  (590, s*2.09, s*2.16)], 2.8)
        panel(top, "navy", [(584, s*1.56, s*2.11), (634, s*1.58, s*2.08)], 9.8)
        panel(top, "navy light", [(583, s*1.55, s*2.12), (603, s*1.56, s*2.11)], 11.2)
        panel(top, "gold", [(599, s*1.81, s*1.88), (608, s*1.81, s*1.88)], 12.6)
    panel(top, "navy", [(377, pi-.44, pi+.44), (445, pi-.42, pi+.42)], 2.6)
    # Reading left to right on the back corresponds to increasing angle.
    for a, b, y, z in [(-.29,-.22,393,429),(-.22,-.06,422,429),
                      (.015,.267,393,400),(.195,.267,400,422),
                      (.05,.195,408,414),(.015,.267,422,429)]:
        panel(top, "pale", [(y, pi+a, pi+b), (z, pi+a, pi+b)], 4.4)
    panel(top, "gold", [(449, pi-.275, pi+.275), (454, pi-.275, pi+.275)], 2.5)
    panel(top, "accent", [(386, -.59, -.26), (394, -.59, -.26)], 3.1)
    panel(top, "navy", [(396, -.59, -.26), (414, -.59, -.26)], 2.8)


def author(workshop, source, actor):
    sys.path.insert(0, str(workshop / "generator"))
    import geometry
    recipe = json.loads((workshop / "recipes" / (actor + ".json")).read_text(encoding="utf8"))
    recipe.pop("reference", None)
    recipe.update(outfit="flight", top="#6b5d98", bottom="#282942")
    # Always measure before importing the modules which cache converted lengths.
    geometry.measurements(recipe)
    import build
    import character
    import delivery
    import skeleton
    import wardrobe

    scene = build.setup()
    character.palette(recipe)
    geometry.palette.update(APPEARANCE)
    if actor == "iris":
        geometry.palette.update(MEDICAL)
    outfit = [o for o in wardrobe.make("flight") if o.name[:2] in {"07", "08", "09", "10"}]
    outfit.extend([boot(-1, "R"), boot(1, "L")])
    if len(outfit) != 8:
        raise ValueError([o.name for o in outfit])
    for part in outfit:
        if part.name.startswith("08 "):
            part.assign[:] = ["accent" if m == "teal" else m for m in part.assign]
            part.assign[:13*40] = ["pale"] * (13*40)
        elif part.name.startswith("07 "):
            tailor(part)
    collection = build.collection("L3 duty")
    rig = skeleton.create(collection)
    for part in outfit:
        part.build(collection, rig)
    scene.frame_start, scene.frame_end = 1, 2
    delivery.export_glb(scene, rig, source)


def package(workshop, source, output, avatar):
    import numpy as np
    sys.path.insert(0, str(workshop / "optimization"))
    import optimize
    from pixie.glb import Glb

    actor = Glb(ROOT / "assets/npcs" / avatar)
    item = Glb(source)
    if len(item.joints) != 62 or len(set(item.joint_names)) != len(item.joints):
        raise ValueError("Unexpected joint layout")
    bind = actor.inverse_bind()[[actor.joint_names.index(name) for name in item.joint_names]]
    difference = abs(bind - item.inverse_bind()).max()
    print(f"Rest matrices, maximum absolute delta {difference:.8f}", flush=True)
    if difference > .0001:
        raise ValueError("Attachment uses a different rest pose")
    with optimize.simplifier() as worker:
        stats = optimize.transform(source, output, "play", worker)
    item = Glb(output)
    # Retain just the bind pose. The actor provides every animated transform.
    item.json["animations"] = []
    optimize.compact(item)
    del item.json["animations"]
    if item.json.get("images") or item.json.get("textures"):
        raise ValueError("Unexpected external material dependency")
    for mesh in item.json["meshes"]:
        for prim in mesh["primitives"]:
            weights = item.read(prim["attributes"]["WEIGHTS_0"])
            if not np.allclose(weights.sum(axis=1), 1., atol=.001):
                raise ValueError("Bad weights in " + mesh["name"])
    item.save(output)
    for row in stats:
        print(row["mesh"], row["triangles"], "->", row["outputTriangles"])
    print("Total", sum(r["outputTriangles"] for r in stats), "triangles", output.stat().st_size, "bytes")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--workshop", type=Path, required=True)
    parser.add_argument("--actor", choices=("violeta-api", "iris"), default="violeta-api")
    args = parser.parse_args(sys.argv[sys.argv.index("--") + 1:])
    cache = ROOT / "build/lumen"
    cache.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="uniform-", dir=cache) as tmp:
        source = Path(tmp) / "authored.glb"
        output = Path(tmp) / "duty.glb"
        iris = args.actor == "iris"
        author(args.workshop.resolve(), source, args.actor)
        package(args.workshop.resolve(), source, output,
                "iris-gameplay/Iris-gameplay.glb" if iris else "violeta-api/gameplay.glb")
        output.replace(ROOT / "models/crew" / ("duty-iris.glb" if iris else "duty.glb"))


if __name__ == "__main__":
    main()
