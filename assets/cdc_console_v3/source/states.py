"""Seated review renders. Execute in the completed Kestrel production scene.

choose_state("fault") keeps the review pose in the viewport. choose_state(None)
restores the export pose. render_states() restores it even if rendering stops.
"""

_review_names = ("quiet", "combat", "fault", "dark")


def _capture_review():
    """Preserve the local rest transforms, including the nested controls."""
    children = defaultdict(list)
    for ob in scene.objects:
        children[ob.parent].append(ob)
    moving = {}
    variants = []
    for identifier, ob in parts.items():
        meta = json.loads(ob["kestrel_json"])
        if meta.get("pixie_role") in ("control", "drum", "needle"):
            # frames are relative to the bench. Rotation needs the pivot in
            # the immediate parent's frame, even for a button on a stick.
            local = frames[ob]
            if ob.parent in frames:
                local = frames[ob.parent].inverted() @ local
            moving[identifier] = (ob, meta, local.copy(), ob.matrix_basis.copy())
        if identifier in spec["LAMPS"]:
            for state in (None, *spec["LAMPS"][identifier]):
                group_node = ob if state is None else parts[identifier + " / " + state]
                for child in children[group_node]:
                    if child.type in ("MESH", "CURVE", "FONT"):
                        variants.append((identifier, state, child, child.hide_viewport, child.hide_render))
    # Limit changes to the current scene. Screen emission is handled by glass.py.
    bench = set()
    pending = [root]
    while pending:
        ob = pending.pop()
        bench.add(ob)
        pending.extend(children[ob])
    lit_glass = {m for m, strength in _glass_materials.values()}
    hardware, room, lights = set(), set(), {}
    for ob in scene.objects:
        if ob.type == "LIGHT":
            lights[ob.data] = (ob.data.energy, 0.0 if ob in bench else .032)
        elif ob.type in ("MESH", "CURVE", "FONT"):
            group = hardware if ob in bench else room
            group.update(slot.material for slot in ob.material_slots if slot.material)
    emission = []
    for material in (hardware | room) - lit_glass:
        if material.node_tree is None:
            continue
        for node in material.node_tree.nodes:
            key = {"BSDF_PRINCIPLED": "Emission Strength", "EMISSION": "Strength"}.get(node.type)
            if key:
                socket = node.inputs[key]
                if socket.default_value > 0:
                    emission.append((socket, socket.default_value, 0.0 if material in hardware else .032))
    if scene.world.node_tree:
        for node in scene.world.node_tree.nodes:
            if node.type == "BACKGROUND":
                socket = node.inputs["Strength"]
                emission.append((socket, socket.default_value, .04))
    return moving, variants, lights, emission, tuple(scene.world.color)


# A second execution in the same live scene must not record a preview as rest.
if globals().get("_review_owner") is not root:
    _review_snapshot = _capture_review()
    _review_owner = root


def _review_lighting(dark):
    _, _, lights, emission, ambient = _review_snapshot
    for light_data, (level, fraction) in lights.items():
        light_data.energy = level * fraction if dark else level
    for socket, level, fraction in emission:
        socket.default_value = level * fraction if dark else level
    scene.world.color = tuple(x * .04 for x in ambient) if dark else ambient


def _review_pose(state):
    moving, variants, _, _, _ = _review_snapshot
    quiet, fault = state == "quiet", state == "fault"
    lit = {}
    if state in ("quiet", "combat", "fault"):
        for n in (1, 2, 3):
            lit[f"lamp_barrel_state_{n}"] = "reload" if n == 2 and not quiet else "ready"
        if not quiet:
            lit["lamp_solution_valid"] = "on"
        if fault:
            for name in ("lamp_tripped_a", "lamp_tie_closed", "lamp_load_cut", "master_caution"):
                lit[name] = "on"
    for name, variant, ob, viewport, render in variants:
        hidden = lit.get(name) != variant
        ob.hide_viewport = hidden if state else viewport
        ob.hide_render = hidden if state else render

    # Static review readings, not a second simulation. The fault plate uses
    # the same selection as combat and the two cut loads remain visible.
    readings = {}
    if quiet:
        readings.update(turret_rpm=0, cadence=0, motor_load=6, coolant_temp=18,
                        distributor_a=19, distributor_b=16, distributor_a_temp=28,
                        distributor_b_temp=29, barrel_temp_1=21, barrel_temp_2=23, barrel_temp_3=21)
    if fault:
        readings.update(distributor_a=0, distributor_b=95, distributor_b_temp=156)
    positions = {
        "indicator_gear": "none" if quiet else "3",
        "radar_mode": "search" if quiet else "track",
        "lock_mode": "off" if quiet else "solution",
        "master_arm": "safe" if quiet else "armed",
        "distributor_a": "off" if fault else "on", "distributor_b": "on",
        "bus_tie": "closed" if fault else "auto",
        "shed_reserve_charging": "cut" if fault else "keep",
        "shed_idle_stations": "cut" if fault else "keep",
        "display_page_main": "main_camera", "display_page_1": "target_data",
        "display_page_2": "log_weapons", "display_page_3": "log_hull",
        "display_page_4": "log_power", "display_page_5": "log_cooling",
    }
    for identifier, (ob, meta, pivot, rest) in moving.items():
        ob.matrix_basis = rest
        if state is None:
            continue
        angle = preview_angles.get(identifier)
        if identifier in positions:
            stops = {p["name"]: p["at"] for p in meta["positions"]}
            angle = stops[positions[identifier]]
        if identifier.startswith("gauge_") and identifier[6:] in readings:
            low, high = meta["values"]
            a, b = meta["angles"]
            angle = a + (b-a) * (readings[identifier[6:]] - low) / (high-low)
        if angle is not None:
            # Inverse of gl_vector() in assembly.py. Apply the rotation on
            # the right so each part keeps the native axis of its own pivot.
            x, y, z = meta["axis"] if "axis" in meta else meta["axes"][0]["axis"]
            ob.matrix_basis = pivot @ Matrix.Rotation(radians(angle), 4, Vector((x, -z, y)))


def choose_state(state):
    """Show a review state in the seated camera, or restore the neutral asset."""
    if state is not None and state not in _review_names:
        raise ValueError(f"Unknown Kestrel review state {state!r}")
    if scene.frame_current != 1:
        scene.frame_set(1)
    scene.camera = eye
    _review_pose(state)
    _review_lighting(state == "dark")
    glass_preview(state)
    bpy.context.view_layer.update()


def render_states(states=_review_names, width=1920, samples=12):
    """Render one or more full-frame seated PNGs at the same exposure and FOV."""
    if isinstance(states, str):
        states = (states,)
    states = tuple(states)
    if not states or any(s not in _review_names for s in states):
        raise ValueError("Expected quiet, combat, fault or dark")
    folder = asset / "renders"
    folder.mkdir(exist_ok=True)
    render = scene.render
    before = [(render, name, getattr(render, name)) for name in
              ("filepath", "resolution_x", "resolution_y", "resolution_percentage",
               "use_border", "use_file_extension")]
    before += [(render.image_settings, "file_format", render.image_settings.file_format),
               (render.image_settings, "color_mode", render.image_settings.color_mode),
               (scene.cycles, "samples", scene.cycles.samples)]
    saved = []
    try:
        render.resolution_x, render.resolution_y = width, round(width*9/16)
        render.resolution_percentage = 100
        render.use_border, render.use_file_extension = False, True
        render.image_settings.file_format, render.image_settings.color_mode = "PNG", "RGB"
        scene.cycles.samples = samples
        for state in states:
            choose_state(state)
            path = folder / (state + ".png")
            render.filepath = str(path)
            print(f"Rendering {state} to {path}", flush=True)
            result = bpy.ops.render.render(write_still=True, scene=scene.name)
            if "FINISHED" not in result:
                raise RuntimeError(f"Render stopped in {state}")
            saved.append(str(path))
    finally:
        for owner, name, value in before:
            setattr(owner, name, value)
        choose_state(None)
    return saved
