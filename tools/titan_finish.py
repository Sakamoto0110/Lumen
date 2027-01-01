"""Federation refit, painted in ship coordinates on the export copy of Titan 2.8."""

import numpy as np

# Two metres per texel. Reserve a gutter around each chart for the mip chain.
WIDTH, HEIGHT = 5120, 3072
CENTRES = {"dorsal": 512, "ventral": 1536, "port": 2304, "starboard": 2816}
BAYS = (-5000, -4400, -3710, -3000, -2460, -1900, -1250, -600, 40, 700,
        1350, 2000, 2510, 3000, 3500, 4000, 4500, 5060)

# Each cluster is a group of whole replacement plates, not a stain or a crater.
# (first bay, last bay, transverse limits in metres). The two flanks have different histories.
RENEWED = {
    "dorsal": ((4, 5, -820, -340), (6, 7, -930, -55), (8, 8, -790, -210),
               (11, 12, 220, 430), (14, 15, -240, 140)),
    "ventral": ((1, 2, 20, 310), (8, 10, -110, 565), (13, 14, -730, -300)),
    "port": ((4, 5, 60, 315), (6, 7, -110, 360), (8, 8, 65, 290), (12, 13, -290, 30)),
    "starboard": ((2, 3, -180, 100), (9, 10, 30, 230), (14, 15, -160, 185)),
}


def uv(p, normal):
    """Project sloped shoulders with their decks. Keep opposing faces independent."""
    x, y, z = p
    if abs(normal.x) > 0.9:
        # End faces use a quiet portion of the underside, clear of red access panels.
        return (0.55 + y / (2 * WIDTH), (CENTRES["ventral"] + z * 0.5) / HEIGHT)
    if abs(normal.z) >= 0.60:
        chart, v = ("dorsal" if normal.z > 0 else "ventral"), y
    else:
        chart, v = ("starboard" if normal.y > 0 else "port"), z
    return ((x + 5120) / (2 * WIDTH), (CENTRES[chart] + v * 0.5) / HEIGHT)


def _panel(surface, colour, rng, old=False, new=False):
    """Rolled edges, an inset joint and a few local scars on retained plate stock."""
    h, w = surface.shape[:2]
    surface[:] = colour
    surface[:2] = surface[:, :2] = (54, 60, 68)
    surface[2] = surface[:, 2] = colour + (27 if new else 16)
    surface[-1] = surface[:, -1] = colour - 15
    if min(h, w) < 22:
        return
    if new:
        # Clean sealant and paired, nearly flush latches on the new stock.
        surface[4:6, 6:-5] = colour - 8
        for x in (7, w - 10):
            for y in (7, h - 9):
                surface[y:y+2, x:x+4] = colour - 34
                surface[y+2, x:x+4] = colour + 21
    else:
        # Staggered service strips survive only on the older pressure shell.
        if rng.random() < 0.36:
            x = w - 12
            surface[5:-4, x:x+5] = colour - 18
            surface[7:-6:9, x:x+4] = colour + 14
        if rng.random() < 0.42:
            surface[5:7, 7:w//2] = colour - 20
            surface[7, 7:w//2] = colour + 16
    if not old:
        return
    # Loss of coating follows an exposed edge. The darker drag stops at the joint.
    for _ in range(rng.integers(3, 10)):
        x = int(rng.integers(4, w - 7))
        length = int(rng.integers(2, min(21, w - x)))
        y = int(rng.choice((3, h - 5)))
        broken = rng.random(length) > 0.28
        surface[y, x:x+length][broken] = (145, 144, 139)
        surface[y+1, x:x+length] = colour + rng.integers(-15, 32, (length, 1))
    if rng.random() < 0.56:
        x, y = int(rng.integers(4, w//3)), int(rng.integers(9, h - 7))
        length = int(rng.integers(8, w//2))
        xs = np.arange(length)
        ys = np.clip(y + (xs * rng.uniform(-0.32, 0.32)).astype(int), 5, h-6)
        surface[ys+1, x+xs] = colour - 27
        surface[ys, x+xs] = colour + rng.integers(16, 55, (length, 1))


def _stripped_patch(panel, rng):
    """Scuffed, repainted steel beside the renewed plates. No open impact damage."""
    h, w = panel.shape[:2]
    y, x = np.mgrid[:h, :w]
    x, y = x / w, y / h
    # A rubbed patch of remaining oxide under the original coating and a few
    # fine drags, with uneven feathering where the old face was ground back.
    variation = rng.random((h, w))
    falloff = np.exp(-8 * ((x-0.6)**2 + (y-0.38 + 0.28*x)**2))
    grain = rng.uniform(0.2, 1.0, (h, 1)) * variation
    panel[:] = panel * (1 - 0.27 * falloff[..., None]) + (falloff * grain)[..., None] * (50, 25, 9)
    for _ in range(13):
        line = abs(y + 0.28*x - rng.uniform(0.29, 0.52))
        mask = (line < rng.uniform(0.005, 0.023)) & (variation < falloff)
        panel[mask] = 0.56 * panel[mask] + np.array((70, 67, 61))


def _coaming(a, x0, x1, y0, y1):
    """Recessed edge around a service opening. Red ceramic clamps mark its two ends."""
    h, w = a.shape[:2]
    if not (0 <= x0 < x1 <= w and 0 <= y0 < y1 <= h):
        raise ValueError("Service opening outside the finish atlas")
    bed = a[y0:y1, x0:x1]
    bed[:3] = bed[-3:] = bed[:, :3] = bed[:, -3:] = (51, 58, 68)
    bed[3:5] = bed[-5:-3] = (147, 151, 155)
    for edge in (bed, bed[:, ::-1]):
        edge[3:-3, 3:15] = (170, 60, 57)
        edge[4:-4, 4:6] = (205, 92, 78)
        edge[7:10, 6:12] = edge[-10:-7, 6:12] = (88, 51, 53)


def atlas(layout):
    rng = np.random.default_rng(2815)
    image = np.full((HEIGHT, WIDTH, 3), (76, 84, 94), dtype=np.uint8)
    stations = np.asarray(layout["stations"]())
    for name, centre in CENTRES.items():
        deck = name in ("dorsal", "ventral")
        high = 512 if deck else 256
        chart = image[centre-high:centre+high]
        for bay, (start, stop) in enumerate(zip(BAYS, BAYS[1:])):
            x0, x1 = (start + 5120)//2, (stop + 5120)//2
            # Broad graphite courses at the scale of the chase camera. The keel and
            # longitudinal service channels are darker than the chamfered shoulders.
            rows = ([-1024, -780, -638, -394, -264, -84, 84, 264, 394, 638, 780, 1024]
                    if deck else [-512, -305, -228, -78, 78, 228, 305, 512])
            for low, upper in zip(rows, rows[1:]):
                y0, y1 = high + low//2, high + upper//2
                middle = (low + upper) / 2
                fresh = any(a <= bay <= b and c < middle < d for a, b, c, d in RENEWED[name])
                base = np.array((100, 108, 119)) + int(rng.integers(-6, 7))
                if abs(middle) < 95 or (deck and 280 < abs(middle) < 390):
                    base -= 15
                if fresh:
                    base = np.array((118, 129, 141)) + int(rng.integers(-4, 5))
                elif deck and abs(middle) < 85:
                    base -= 6
                # Fewer joints on the prefabricated refit panels.
                n = 2 if fresh else int(rng.integers(2, 5))
                cuts = np.linspace(x0, x1, n+1, dtype=int)
                cuts[1:-1] += rng.integers(-12, 13, n-1)
                for left, right in zip(cuts, cuts[1:]):
                    tint = base + int(rng.integers(-4, 5) if fresh else rng.integers(-8, 9))
                    old = not fresh and (bay in (1, 3, 9, 13, 16) or rng.random() < 0.06)
                    _panel(chart[y0:y1, left:right], tint, rng, old, fresh)
                if (name, bay, low) in {("dorsal", 5, -394), ("dorsal", 8, -264),
                                       ("port", 9, 78), ("starboard", 8, -228), ("ventral", 7, 394)}:
                    _stripped_patch(chart[y0+3:y1-1, cuts[0]+3:cuts[1]-1], rng)
                if fresh:
                    chart[y0:y1, x0+3:x0+5] = (157, 160, 160)
            # Recessed expansion joint between two production blocks.
            chart[:, x0:x0+4] = (58, 66, 75)
            chart[:, x0+5] = (148, 151, 152)
            if deck:
                # The edge itself stays graphite. The red removable covers sit
                # inboard along the service channels, clear of the outer panels.
                xs = np.arange(x0+9, x1-9)
                metres = xs * 2 - 5120
                shoulder = np.interp(metres, stations[:, 0], stations[:, 1] - stations[:, 3])
                for sign in (-1, 1):
                    red = bay in ((3, 6, 8, 9) if name == "dorsal" else (2, 8, 13))
                    width = 18
                    border = high + sign * (shoulder / 2 - 4).astype(int)
                    cover = (77, 86, 95)
                    for step in range(width):
                        tint = cover
                        if step in (0, 1, width-2, width-1):
                            tint = (55, 61, 67)
                        elif step == 3:
                            tint = (143, 150, 156)
                        elif step == width - 5:
                            tint = (56, 63, 69)
                        chart[border - sign * step, xs] = tint
                    for i in (9, len(xs)//2, len(xs)-12):
                        chart[border[i]-sign*np.arange(width)[:, None], xs[i:i+3]] = (60, 64, 69)
                    if red:
                        # A darker batch of replacement enamel interrupts the old run.
                        y0 = high + sign * 147
                        for part in np.array_split(xs, 3):
                            patch = chart[y0-18:y0+19, part[0]:part[-1]]
                            tint = (155, 50, 49) if bay == 6 and sign == -1 else (183, 59, 53)
                            _panel(patch, np.array(tint), rng, old=bay == 3, new=bay == 6)
        if name == "dorsal":
            for _, xs, y0, y1 in layout["RADIATORS_TOP"]:
                for lo, hi in ((y0, y1), (-y1, -y0)):
                    _coaming(chart, (5120 + min(xs))//2 - 19, (5120 + max(xs))//2 + 19,
                             high + lo//2 - 8, high + hi//2 + 8)
            for _, x, y, half in layout["CARGO_PORTS"]:
                u, v, r = (5120+x)//2, high+y//2, half//2 + 17
                _coaming(chart, u-r, u+r, v-r, v+r)
    # Soft variation in coating density across the length of a plate. Work in
    # blocks so the atlas doesn't need a second full-size floating point copy.
    for start in range(0, HEIGHT, 128):
        patch = image[start:start+128]
        grain = rng.normal(0, 1.1, (128, WIDTH//32)).round().astype(np.int16)
        patch[:] = patch + grain.repeat(32, axis=1)[:, :, None]
    return image


def cassette():
    """Unmarked graphite ceramic. Use shallow relief, with no contrasting trim."""
    y, x = np.indices((384, 128))
    values = np.full(x.shape, 96)
    values += np.rint(3 * np.cos(y * np.pi / 64)).astype(int)
    values[y % 6 == 0] -= 6
    values[y % 6 == 1] += 6
    values[(y % 64 < 2) | (x % 64 < 2)] -= 12
    return (values[..., None] + (0, 8, 19)).astype(np.uint8)


def graphite_cap():
    """Recessed circular inserts without paint marks."""
    y, x = np.indices((256, 256)) - 127.5
    r = np.hypot(x, y)
    values = np.full(x.shape, 88)
    for radius, tone in ((118, 115), (112, 71), (104, 97), (98, 56), (88, 76), (66, 49)):
        values[r < radius] = tone
    values[(r < 85) & (r % 7 < 2)] -= 12
    return (values[..., None] + (0, 7, 16)).astype(np.uint8)


def trim_sheet():
    """Two square insets and two continuous strips, shared by the surface fittings."""
    rng = np.random.default_rng(517)
    plate = np.full((512, 512, 3), (71, 79, 86), np.uint8)
    disk, lid = plate[:256, :256], plate[:256, 256:]
    y, x = np.indices((256, 256)) - 127.5
    octagon = np.maximum(np.maximum(abs(x), abs(y)), (abs(x) + abs(y)) * 0.7071)
    for radius, color in (
            (124, (138, 145, 150)), (119, (88, 94, 101)), (112, (60, 66, 72)),
            (108, (114, 121, 133)), (94, (85, 94, 107)), (76, (48, 57, 69)),
            (71, (125, 134, 146)), (68, (92, 102, 115))):
        disk[octagon < radius] = color
    disk[(abs(x) > 32) & (abs(x) < 59) & (abs(y) > 92) & (octagon < 109)] = (166, 59, 52)
    disk[(abs(x) < 2) & (octagon < 68)] = (63, 71, 83)
    for angle in np.arange(16) * np.pi / 8:
        dx, dy = x - 87 * np.cos(angle), y - 87 * np.sin(angle)
        disk[dx**2 + dy**2 < 23] = (45, 50, 56)
        disk[dx**2 + (dy-1)**2 < 9] = (138, 143, 146)
    lid[5:-5, 5:-5] = (138, 143, 150)
    lid[8:-8, 8:-8] = (50, 56, 64)
    lid[12:-12, 12:-12] = (99, 108, 122)
    lid[octagon < 111] = (78, 89, 100)
    lid[octagon < 107] = (119, 126, 133)
    lid[octagon < 104] = (101, 109, 119)
    for side in (lid, lid[::-1, ::-1]):
        side[10:29, 39:115] = (166, 55, 50)
        side[13:16, 43:111] = (202, 88, 76)
        side[40:74:5, 68:188] = (58, 64, 72)
        side[41:75:5, 68:188] = (132, 138, 146)
        side[105:151, 30:44] = (56, 60, 68)
        side[110:145, 33:41] = (136, 142, 146)
    # Brushed steel alternating with painted sleeves, then a wide modular rail.
    strip, rail = plate[256:384], plate[384:]
    for start, end, tint in ((0, 34, 72), (34, 94, 130), (94, 121, 87), (121, 169, 166),
                             (169, 415, 102), (415, 465, 129), (465, 512, 83)):
        strip[:, start:end] = (tint, tint+7, tint+14)
        strip[:, start:start+4] = (51, 56, 61)
        strip[:, start+4:start+6] = (169, 172, 176)
    strip[:, 97:117] = (159, 54, 51)
    strip[12:116, 189:390] = (82, 91, 102)
    strip[14:18, 192:386] = (135, 142, 152)
    strip[108:115, 192:386] = (47, 52, 62)
    strip[20:108:13, 196:383] = (106, 113, 123)
    for k in range(4):
        _panel(rail[4:-4, 128*k:128*k+128], np.array((93, 103, 115)) + (k%3)*6, rng, k == 2)
    rail[81:106, 24:488] = (61, 68, 77)
    rail[84:104, 28:484] = (116, 127, 136)
    rail[89:100, 32:480] = (81, 88, 97)
    rail[82:106, 280:372] = (163, 54, 49)
    rail[84:86, 280:372] = (204, 83, 72)
    noise = rng.normal(0, 2, (512, 32)).astype(np.int16).repeat(16, axis=1)
    return (plate + noise[:, :, None]).astype(np.uint8)


def material(name, rgb=(255, 255, 255), pixels=None, roughness=0.68, metallic=0.12):
    import bpy

    mat = bpy.data.materials.new("Federation_" + name)
    if mat.node_tree is None:
        mat.use_nodes = True
    tree = mat.node_tree
    shader = next(node for node in tree.nodes if node.type == "BSDF_PRINCIPLED")
    linear = tuple(((c / 255 + 0.055) / 1.055) ** 2.4 for c in rgb)
    shader.inputs["Base Color"].default_value = (*linear, 1)
    shader.inputs["Metallic"].default_value = metallic
    shader.inputs["Roughness"].default_value = roughness
    mat.diffuse_color = (*linear, 1)
    if pixels is not None:
        h, w = pixels.shape[:2]
        image = bpy.data.images.new(mat.name + "_BaseColor", w, h, alpha=False)
        rgba = np.ones((h, w, 4), np.float32)
        np.divide(pixels, 255.0, out=rgba[..., :3])
        image.pixels.foreach_set(rgba.ravel())
        image.pack()
        tex = tree.nodes.new("ShaderNodeTexImage")
        tex.image = image
        tree.links.new(tex.outputs["Color"], shader.inputs["Base Color"])
    return mat


def _box_uv(mesh):
    """Fit one cassette to the two largest axes of each local panel."""
    axes = np.array([v.co[:] for v in mesh.vertices])
    size = np.ptp(axes, axis=0)
    v, u = np.argsort(-size)[:2]
    coords = (axes[:, [u, v]] - axes.min(axis=0)[[u, v]]) / size[[u, v]]
    layer = mesh.uv_layers.active or mesh.uv_layers.new(name="Cassette")
    for loop in mesh.loops:
        layer.data[loop.index].uv = coords[loop.vertex_index]


def _trim_uv(mesh, slot, *, plain=False):
    """Fit the face in its own plane, so sloping panels don't get stretched decals."""
    layer = mesh.uv_layers.active or mesh.uv_layers.new(name="Trim")
    for poly in mesh.polygons:
        if poly.material_index != slot:
            continue
        points = [mesh.vertices[i].co for i in poly.vertices]
        tangent = max((q - p for p, q in zip(points, points[1:] + points[:1])), key=lambda d: d.length_squared)
        tangent.normalize()
        across = poly.normal.cross(tangent).normalized()
        us = [p.dot(tangent) for p in points]
        vs = [p.dot(across) for p in points]
        left, bottom = min(us), min(vs)
        w, h = max(max(us)-left, 1e-6), max(max(vs)-bottom, 1e-6)
        if plain or w/h > 2.1:
            rect = (0, 384, 512, 128) if plain else (0, 256, 512, 128)
        else:
            rect = (0 if len(points) >= 6 else 256, 0, 256, 256)
        x, y, width, height = rect
        for index, u, v in zip(poly.loop_indices, us, vs):
            layer.data[index].uv = ((x+3 + (width-6)*(u-left)/w)/512,
                                    (y+3 + (height-6)*(v-bottom)/h)/512)


def exterior(scene):
    """Replace only exterior diagram paints on the working scene, including detachable covers."""
    materials = {
        "Carbon": material("Carbon", (78, 85, 94)),
        "Graphite": material("Graphite", (106, 115, 125)),
        "Steel": material("Steel", (136, 144, 151), roughness=0.49),
        "Ceramic": material("Ceramic", (92, 77, 78)),
        "Insert": material("Insert", pixels=graphite_cap(), roughness=0.58, metallic=0.35),
        "Glass": material("Glass", pixels=cassette(), roughness=0.30, metallic=0.24),
        "Cassette": material("Cassette", pixels=cassette(), roughness=0.49),
        "Alloy": material("Alloy", pixels=trim_sheet(), roughness=0.47, metallic=0.39),
    }
    replacements = {
        "Dock_armor": "Alloy", "Dock_structure": "Carbon", "Dock_moving": "Steel",
        "Dock_passive": "Cassette", "Dock_lock": "Glass", "T2_Lens": "Glass",
        "T2_Hardpoint_Outline": "Steel", "T2_Hardpoint_Cover": "Alloy",
        "T2_Radiators": "Ceramic", "T2_Thruster": "Insert", "T2_Collar": "Alloy",
        "T2_Coil": "Steel", "T2_PDC_Door": "Graphite", "T2_Start_Plate": "Alloy",
        "T2_Gun": "Alloy", "T2_Turret": "Alloy", "T2_Side_Joint": "Steel",
    }
    for obj in scene.objects:
        if obj.type != "MESH":
            continue
        mesh = obj.data
        for i, mat in enumerate(mesh.materials):
            if mat is None:
                continue
            paint = replacements.get(mat.name)
            if obj.name.startswith("Lock_") and mat.name == "Dock_armor":
                paint = "Cassette"
            elif obj.name.startswith("Shutter_"):
                paint = "Alloy"
            elif mat.name in ("T2_Defense", "T2_Gimbal") and not obj.name.startswith("CDC_"):
                paint = "Alloy"
            elif obj.name.startswith("Nozzle_") and mat.name == "T2_Drive":
                paint = "Carbon"
            elif obj.name.startswith("Hangar_") and mat.name == "T2_Door":
                paint = "Graphite"
            if paint:
                if paint in ("Cassette", "Glass", "Insert"):
                    _box_uv(mesh)
                elif paint == "Alloy":
                    _trim_uv(mesh, i, plain=mat.name in ("T2_Collar", "T2_Start_Plate", "T2_Shield"))
                mesh.materials[i] = materials[paint]
