"""Kestrel glass, changeable legends and page selectors.

Executed in the production study namespace immediately before revision().
Screen keys describe the artwork shown at rest. The registered IDs describe
the physical glass, which stays in place when the page changes.
"""

_fixed_art = art
_glass_images = repo / "assets" / "cdc_console_v3" / "review" / "screens"
_glass_sources = {
    "camera_main": "display_main",
    "contact": "display_1",
    "log_weapons": "display_2",
    "log_hull": "display_3",
    "log_power": "display_4",
    "log_cooling": "display_5",
    "radar": "radar",
    "thermal": "thermal",
    "limit_line": "limit_line",
    "plate_radar_mode": "plate_radar_mode",
    **{f"plate_display_{i}": f"plate_display_{i}" for i in range(1, 6)},
}
_glass_materials = {}


def _set_glass_image(source, state):
    material, intensity = _glass_materials[source]
    tree = material.node_tree
    image_node = tree.nodes["Review image"]
    path = _glass_images / (state or "combat") / (source + ".png")
    image_node.image = bpy.data.images.load(str(path), check_existing=True)
    shader = tree.nodes["Principled BSDF"]
    emission = shader.inputs["Emission Color"]
    for link in list(emission.links):
        tree.links.remove(link)
    # Only the offline review uses textured emission. In the game, rendering
    # replaces each screen individually using its registered dimensions.
    if state:
        tree.links.new(image_node.outputs["Color"], emission)
    shader.inputs["Emission Strength"].default_value = intensity if state else 0.0


def glass_preview(state=None):
    """Set a presentation state, or restore exportable, base-color-only glass."""
    for source in _glass_materials:
        _set_glass_image(source, state)


def _glass_finish(source, identifier, strength):
    material = bpy.data.materials.new("Glass / " + identifier)
    material.use_nodes = True
    tree = material.node_tree
    shader = tree.nodes["Principled BSDF"]
    shader.inputs["Specular IOR Level"].default_value = .105
    shader.inputs["Roughness"].default_value = .36
    texture = tree.nodes.new("ShaderNodeTexImage")
    texture.name = "Review image"
    texture.label = source
    texture.extension = "EXTEND"
    texture.location = (-405, 300)
    tree.links.new(texture.outputs["Color"], shader.inputs["Base Color"])
    _glass_materials[source] = material, strength
    _set_glass_image(source, None)
    return material


def _scope_mask(frame, side):
    """Close the four exposed corners behind the original circular metal rim."""
    # The glass remains a rectangle with four independent UV corners. A solid
    # graphite surround hides its corners, even under the oblique seat view.
    half = side / 2
    n = 64
    vertices, faces = [], []
    for i in range(n):
        a = 2*pi*i/n
        u, v = cos(a), sin(a)
        outside = min((half+.008) / max(abs(u), abs(v)),
                      (side+.008) / (abs(u)+abs(v)))
        for radius, depth in ((half-.005, -.0015), (outside, -.0015),
                              (outside, .063), (half-.005, .063)):
            vertices.append((u*radius, depth, v*radius))
    for i in range(n):
        p, q = 4*i, 4*((i+1) % n)
        for k in range(4):
            j = (k+1) % 4
            faces.append((p+k, p+j, q+j, q+k))
    mesh = bpy.data.meshes.new("Radar corner mask")
    mesh.from_pydata(vertices, [], faces)
    mesh.materials.append(seal)
    obj(mesh, frame, "Radar corner mask")


def art(t, x, y, z, w, h, file, strength=1.45, disk=False):
    if file not in _glass_sources:
        return _fixed_art(t, x, y, z, w, h, file, strength, disk)
    identifier = _glass_sources[file]
    frame = t @ pose(x, y, z)
    if file == "radar":
        _scope_mask(frame, w)
    mesh = bpy.data.meshes.new(identifier)
    corners = [(-1, -1), (1, -1), (1, 1), (-1, 1)]
    mesh.from_pydata([(a*w/2, 0, b*h/2) for a, b in corners], [], [(0, 1, 2, 3)])
    uv = mesh.uv_layers.new(name="UVMap")
    for i, (u, v) in enumerate(corners):
        # Blender's top-left (0,1) becomes (0,0) in glTF.
        uv.data[i].uv = ((u+1)/2, (v+1)/2)
    mesh.materials.append(_glass_finish(file, identifier, strength))
    ob = obj(mesh, frame, identifier)
    # Preserve the world-space rectangle but use local +Z normal and +Y up.
    # Blender's Y-up export maps these to glTF +Y normal and -Z up.
    ob.data.transform(Matrix.Rotation(-pi/2, 4, "X"))
    ob.matrix_basis = ob.matrix_basis @ Matrix.Rotation(pi/2, 4, "X")
    register(ob, identifier, "screen", width_m=w, height_m=h, aspect=w/h)
    surface_lookup[file] = ob
    screen_keys[identifier] = file
    return ob


def _glass_plate(t, x, z, w, h, source):
    box(t, x, -.004, z, w+.007, .010, h+.006, seal, .004)
    box(t, x, -.011, z, w+.002, .007, h+.002, iron, .002)
    return art(t, x, -.015, z, w, h, source, .72)


def track_plate(t, x, z, w, h):
    return _glass_plate(t, x, z, w, h, "plate_radar_mode")


def page(t, num, caption, z, w):
    a = t @ pose(0, -.002, z)
    x = -w/2+.051
    box(a, 0, -.007, 0, w, .015, .076, body, .007)
    text(a, x, -.016, 0, f"{num:02}", .025, white, .055, True)
    _glass_plate(a @ pose(0, -.02, 0), -.006, 0, min(.442, w-.211), .052,
                 "plate_display_" + str(num))
    box(a, x+.047, -.017, 0, .004, .003, .049, trim, 0)
    dt = a @ pose(w/2-.055, -.01, 0)
    cyl(dt, 0, -.015, 0, .041, .022, seal)
    for angle in range(0, 360, 36):
        box(dt @ pose(roll=angle), 0, -.028, .036, .003, .005, .009, white, .0005)
    with group(part("display_page_" + str(num), "control", dt,
                    axis=[0, 1, 0], positions=list(range(0, 360, 36)))):
        cyl(dt, 0, -.038, 0, .027, .028, knob, 12)
        box(dt, 0, -.054, .013, .007, .005, .027, key, .002)
