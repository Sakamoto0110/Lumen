"""How far below its rest elevation each mount can go before a barrel touches the exported hull, all the way round.

Run it with: blender -b --factory-startup --python tools/check_barrel_clearance.py
The game lets the elevation go 30 degrees below rest."""
import bpy, json, math
from pathlib import Path
from mathutils import Matrix, Quaternion, Vector
from mathutils.bvhtree import BVHTree

root = Path(__file__).resolve().parents[1]
models = root / "models"
scene = json.load((root / "scenes/main.scene").open(encoding="utf-8"))
found = {}
def walk(v):
    if isinstance(v, dict):
        if isinstance(v.get("model"), str) and v["model"].endswith(".glb"): found[v["model"].split("/")[-1]] = v
        for c in v.values(): walk(c)
    elif isinstance(v, list):
        for c in v: walk(c)
walk(scene)

def load(name):
    """Vertices (glTF axes) and triangles, per node, in the file's own frame."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=str(models / name))
    back = Matrix(((1, 0, 0), (0, 0, 1), (0, -1, 0))).to_4x4()   # Blender z-up to glTF y-up
    out = []
    for o in bpy.context.scene.objects:
        if o.type != 'MESH': continue
        m = back @ o.matrix_world; o.data.calc_loop_triangles()
        out.append((o.name, [m @ v.co for v in o.data.vertices], [tuple(t.vertices) for t in o.data.loop_triangles]))
    return out
def pose(name):
    m = found[name]
    r = [math.radians(m.get(k, 0)) for k in ("rotationX", "rotationY", "rotationZ")]
    # glm::quat(euler): x, then y, then z applied as in glm
    cx, sx, cy, sy, cz, sz = math.cos(r[0]/2), math.sin(r[0]/2), math.cos(r[1]/2), math.sin(r[1]/2), math.cos(r[2]/2), math.sin(r[2]/2)
    q = Quaternion((cx*cy*cz + sx*sy*sz, sx*cy*cz - cx*sy*sz, cx*sy*cz + sx*cy*sz, cx*cy*sz - sx*sy*cz))
    return Vector((m.get("x", 0), m.get("y", 0), m.get("z", 0))), q

verts, tris, names = [], [], []
hp, hq = pose("titan-gen2-current.glb")
for n, v, t in load("titan-gen2-current.glb"):
    b = len(verts); verts += [hq @ p + hp for p in v]; tris += [tuple(b + i for i in f) for f in t]; names += [n] * len(t)
hull = BVHTree.FromPolygons(verts, tris)
mounts = {"starboard-turret": ((0, 0, -1), (0, -1, 0)), "port-turret": ((0, 0, 1), (0, 1, 0)),
          "front-starboard-gun": ((-.0995, 0, -.995038), (0, -1, 0)), "front-port-gun": ((-.0995, 0, .995038), (0, 1, 0))}
result = {}
for name, (ta, ea) in mounts.items():
    tp, tq = pose(name + "-traverse.glb"); ep, eq = pose(name + "-elevation.glb")
    parts = [(n, v, t) for n, v, t in load(name + "-elevation.glb") if "arrel" in n or "uzzle" in n or "Gun" in n] or load(name + "-elevation.glb")
    pts = [p for n, v, t in parts for p in v]; ptris = []; b = 0
    for n, v, t in parts: ptris += [tuple(b + i for i in f) for f in t]; b += len(v)
    offset = tq.conjugated() @ (ep - tp); rest = tq.conjugated() @ eq
    # The far part of the barrels only: near the pivot they always sit inside the mount's own well.
    far = max(p.length for p in pts); row = []
    for step in range(0, 360, 15):
        low = None
        for e in range(25, -91, -2):
            q = tq @ Quaternion(Vector(ta), math.radians(step))
            eqn = q @ Quaternion(Vector(ea), math.radians(e)) @ rest; origin = tp + q @ offset
            world = [eqn @ p + origin for p in pts]
            hits = hull.overlap(BVHTree.FromPolygons(world, ptris))
            hits = [h for h in hits if min((verts[i] - tp).length for i in tris[h[0]]) > 0 and max(((world[i] - origin).length) for i in ptris[h[1]]) > .35 * far]
            if hits: low = (e, names[hits[0][0]]); break
        row.append((step, low))
    result[name] = row
    worst = max((l[0] for s, l in row if l), default=None)
    print(name, f"barrel {far:.0f} m: first touches the hull {-worst} degrees below its rest elevation" if worst is not None else "never touches the hull", flush=True)
