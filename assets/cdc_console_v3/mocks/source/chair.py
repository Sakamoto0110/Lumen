"""Operator seats for the three full-scale design studies. Coordinates are metres."""

from math import cos, pi, sin

import bpy


def material(name, colour, metallic=0.0, roughness=0.38, upholstery=False, glow=0.0):
    mat = bpy.data.materials.new("Seat / " + name)
    mat.use_nodes = True
    nodes = mat.node_tree.nodes
    surface = nodes.get("Principled BSDF")
    rgb = [int(colour[i : i + 2], 16) / 255 for i in (0, 2, 4)]
    rgba = tuple(((v + 0.055) / 1.055) ** 2.4 if v > 0.04045 else v / 12.92 for v in rgb) + (1,)
    mat.diffuse_color = rgba
    surface.inputs["Base Color"].default_value = rgba
    surface.inputs["Roughness"].default_value = roughness
    surface.inputs["Metallic"].default_value = metallic
    if upholstery:
        grain = nodes.new("ShaderNodeTexNoise")
        grain.inputs["Scale"].default_value = 125
        grain.inputs["Detail"].default_value = 2
        bump = nodes.new("ShaderNodeBump")
        bump.inputs["Strength"].default_value = 0.18
        bump.inputs["Distance"].default_value = 0.0005
        mat.node_tree.links.new(grain.outputs["Fac"], bump.inputs["Height"])
        mat.node_tree.links.new(bump.outputs[0], surface.inputs["Normal"])
    if glow:
        surface.inputs["Emission Color"].default_value = rgba
        surface.inputs["Emission Strength"].default_value = glow
    return mat


def build_chair(parent, variant):
    """Place a mock chair under the eye datum at (0, -1.45, 1.20)."""
    shell, hide, inset, trim, metal = {
        "A": ("4A6275", "273644", "485866", "F6B843", "AAB5B9"),
        "B": ("DFD4B6", "713921", "9C5D3B", "5F694B", "DDD6BF"),
        "C": ("313741", "151D25", "283540", "50D9C7", "D88856"),
    }[variant]
    shell = material("Enamel", shell, 0.32)
    hide = material("Bolsters", hide, roughness=0.55, upholstery=True)
    inset = material("Pleats", inset, roughness=0.49, upholstery=True)
    trim = material("Identification", trim, 0.15, glow=0.85 if variant == "C" else 0)
    metal = material("Alloy", metal, 0.79, roughness=0.25)
    rubber = material("Gaiter", "121B22", roughness=0.70)
    joint = material("Bearing", "303743", 0.65)
    frame = bpy.data.objects.new("Operator seat " + variant, None)
    bpy.context.collection.objects.link(frame)
    frame.parent = parent
    frame.location = (0, -1.45, 0)

    def add(name, data, mat, pos=(0, 0, 0), rotation=(0, 0, 0)):
        obj = bpy.data.objects.new("Seat / " + name, data)
        bpy.context.collection.objects.link(obj)
        obj.parent = frame
        obj.location = pos
        obj.rotation_euler = rotation
        data.materials.append(mat)
        return obj

    def solid(name, points, faces, mat, radius, pos=(0, 0, 0), rotation=(0, 0, 0)):
        mesh = bpy.data.meshes.new("Seat / " + name)
        mesh.from_pydata(points, [], faces)
        obj = add(name, mesh, mat, pos, rotation)
        if radius:
            bevel = obj.modifiers.new("Rolled edge", "BEVEL")
            bevel.width = radius
            bevel.segments = 5 if radius > 0.01 else 2
            bevel.harden_normals = True
            obj.modifiers.new("Panel faces", "WEIGHTED_NORMAL")
        return obj

    def box(name, pos, size, mat, radius=0.008, rotation=(0, 0, 0)):
        p = [(x * size[0] / 2, y * size[1] / 2, z * size[2] / 2)
             for z in (-1, 1) for x, y in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        f = [(3, 2, 1, 0), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5),
             (2, 3, 7, 6), (3, 0, 4, 7)]
        return solid(name, p, f, mat, radius, pos, rotation)

    def cylinder(name, pos, radius, length, mat, sides=32, axis="Z"):
        outline = [(radius*cos(i*2*pi/sides), radius*sin(i*2*pi/sides)) for i in range(sides)]
        p = [(x, y, z) for z in (-length/2, length/2) for x, y in outline]
        f = [tuple(reversed(range(sides))), tuple(range(sides, sides*2))]
        f += [(i, (i+1) % sides, (i+1) % sides+sides, i+sides) for i in range(sides)]
        turn = {"X": (0, pi/2, 0), "Y": (pi/2, 0, 0), "Z": (0, 0, 0)}[axis]
        solid(name, p, f, mat, min(0.004, length/6, radius/6), pos, turn)

    def tube(name, points, radius, mat, smooth=False):
        data = bpy.data.curves.new(name, "CURVE")
        data.dimensions = "3D"
        data.bevel_depth = radius
        data.bevel_resolution = 2
        data.resolution_u = 5
        data.use_fill_caps = True
        spline = data.splines.new("BEZIER" if smooth else "POLY")
        path = spline.bezier_points if smooth else spline.points
        path.add(len(points) - 1)
        for pt, xyz in zip(path, points):
            if smooth:
                pt.co = xyz
                pt.handle_left_type = pt.handle_right_type = "AUTO"
            else:
                pt.co = (*xyz, 1)
        add(name, data, mat)

    # The pan rotates above an eight-bolt mounting flange. The bellows step
    # down to a smaller diameter so the shaft remains visible at its collar.
    n = 8 if variant == "A" else 48
    cylinder("Foot", (0, 0, 0.017), 0.266, 0.034, joint, n)
    cylinder("Flange", (0, 0, 0.043), 0.195, 0.026, shell, n)
    for i in range(8):
        a = pi*i/4
        cylinder("Deck stud", (0.227*cos(a), 0.227*sin(a), 0.041), 0.014, 0.014, metal, 6)
    cylinder("Collar", (0, 0, 0.081), 0.138, 0.062, metal)
    cylinder("Ram", (0, 0, 0.206), 0.077, 0.206, metal)
    for i in range(7):
        cylinder("Boot", (0, 0, 0.115+i*0.016), 0.137-0.004*i, 0.0155, rubber)
    cylinder("Thrust race", (0, 0, 0.290), 0.163, 0.049, joint, n)
    cylinder("Race band", (0, 0, 0.304), 0.166, 0.011, trim, n)
    box("Swivel", (0, 0.01, 0.333), (0.38, 0.38, 0.052), joint, 0.014)
    box("Pan", (0, 0.034, 0.38), (0.55, 0.566, 0.075), shell, 0.032)
    box("Seat", (0, 0.052, 0.442), (0.509, 0.54, 0.098), hide, 0.045)
    for i in range(5):
        box("Seat pleat", (0, -0.118+0.089*i, 0.483), (0.399, 0.088, 0.039), inset, 0.018)

    # Positive pitch leans the shoulder toward the ring behind the operator.
    pitch = 0.16
    lean = (pitch, 0, 0)

    def back(z, offset=0):
        return -0.226 - (z - 0.46)*0.1614 + offset

    def shell_panel(name, profile, depth, offset, mat, radius):
        # Profile runs from the waist to the shoulder along the right side.
        rim = profile + [(-x, z) for x, z in reversed(profile)]
        p = [(x, back(z, y+offset), z) for y in (-depth/2, depth/2) for x, z in rim]
        count = len(rim)
        f = [tuple(range(count)), tuple(reversed(range(count, 2*count)))]
        f += [(i, i+count, (i+1) % count+count, (i+1) % count) for i in range(count)]
        solid(name, p, f, mat, radius)

    profiles = {
        "A": [(0.21, 0.39), (0.259, 0.48), (0.235, 0.80), (0.281, 1.01),
              (0.243, 1.115), (0.137, 1.161)],
        "B": [(0.198, 0.422), (0.229, 0.467), (0.259, 0.975), (0.245, 1.039),
              (0.211, 1.077), (0.17, 1.086)],
        "C": [(0.19, 0.405), (0.232, 0.51), (0.182, 0.728), (0.192, 0.852),
              (0.274, 1.01), (0.253, 1.127), (0.175, 1.207), (0.151, 1.32),
              (0.10, 1.365)],
    }
    shell_panel("Back shell", profiles[variant], 0.091, 0, shell, 0.022)
    box("Back cushion", (0, back(0.765, 0.08), 0.765), (0.389, 0.101, 0.593), hide, 0.043, lean)
    if variant == "B":
        for i in range(-3, 4):
            box("Leather roll", (i*0.054, back(0.776, 0.118), 0.776),
                (0.053, 0.062, 0.539), inset, 0.025, lean)
    else:
        for i in range(6):
            z = 0.553+i*0.089
            box("Rib", (0, back(z, 0.119), z), (0.325, 0.06, 0.086), inset, 0.024, lean)

    for s in (-1, 1):
        box("Thigh bolster", (s*0.224, 0.052, 0.496), (0.087, 0.522, 0.096), hide, 0.04)
        cylinder("Hinge", (s*0.269, -0.15, 0.428), 0.075, 0.088, joint, 24, "X")
        cylinder("Index", (s*0.314, -0.15, 0.428), 0.055, 0.011, metal, 24, "X")
        cylinder("Hub", (s*0.322, -0.15, 0.428), 0.032, 0.012, trim, 8, "X")
        box("Side cushion", (s*0.213, back(0.79, 0.106), 0.79),
            (0.088, 0.15, 0.536), hide, 0.04, (pitch, s*0.052, -s*0.13))
        tube("Seat piping", [(s*0.246, y, z) for y, z in
             [(-0.151, 0.539), (0.22, 0.539), (0.294, 0.525), (0.307, 0.49)]], 0.0025, trim, True)
        if variant == "A":
            box("Cantilever", (s*0.284, -0.098, 0.547), (0.063, 0.102, 0.249),
                shell, 0.016, (-0.38, 0, 0))
            tube("Grab", [(s*x, back(z, y), z) for x, y, z in (
                (0.218, -0.024, 0.89), (0.23, -0.091, 0.89), (0.23, -0.091, 1.009),
                (0.177, -0.091, 1.088), (0.126, -0.091, 1.088), (0.126, -0.026, 1.088)
            )], 0.016, trim)
            box("Cheek", (s*0.241, back(0.97, 0.085), 0.97), (0.082, 0.165, 0.204),
                shell, 0.026, (pitch, -s*0.18, 0))
            box("Restraint slot", (s*0.14, back(1.043, -0.046), 1.043),
                (0.095, 0.015, 0.043), rubber, 0.007, lean)
            box("Spine", (s*0.182, back(0.722, -0.048), 0.722),
                (0.036, 0.048, 0.481), joint, 0.008, lean)
        elif variant == "B":
            tube("Chrome loop", [(s*0.293, y, z) for y, z in
                 [(-0.16, 0.413), (-0.186, 0.563), (-0.115, 0.617),
                  (0.221, 0.617), (0.239, 0.496), (0.16, 0.395), (-0.16, 0.413)]],
                 0.016, metal, True)
            tube("Headrest post", [(s*0.092, back(z, 0.015), z) for z in (1.041, 1.216)],
                 0.012, metal)
            tube("Welting", [(s*x, back(z, -0.041), z) for x, z in profiles["B"]],
                 0.006, trim, True)
        else:
            tube("Sweep", [(s*x, y, z) for x, y, z in
                 [(0.185, 0.015, 0.355), (0.287, -0.162, 0.427),
                  (0.29, -0.15, 0.61), (0.29, 0.011, 0.648), (0.29, 0.244, 0.641)]],
                 0.026, metal, True)
            tube("Shoulder arc", [(s*(x - 0.022), back(z, -0.041), z)
                 for x, z in profiles["C"][1:-1]], 0.013, metal, True)
            tube("Inset tracer", [(s*(x - 0.045), back(z, -0.046), z)
                 for x, z in profiles["C"][2:7]], 0.005, trim, True)
        box("Arm plate", (s*0.29, 0.078, 0.654), (0.107, 0.401, 0.039), shell, 0.017)
        box("Arm pad", (s*0.29, 0.078, 0.684), (0.102, 0.39, 0.057),
            inset if variant == "B" else hide, 0.025)
        if variant != "B":
            tube("Arm inlay", [(s*0.342, y, 0.654) for y in (0.026, 0.23)], 0.0042, trim)

    # Rear service cover and adjustable headrest remain visible from the ring.
    if variant != "C":
        box("Headrest frame", (0, back(1.197, 0.03), 1.197), (0.326, 0.116, 0.193),
            shell, 0.043 if variant == "B" else 0.022, lean)
    box("Headrest pad", (0, back(1.192, 0.112), 1.192), (0.313, 0.129, 0.18),
        inset if variant == "B" else hide, 0.053, lean)
    if variant == "A":
        box("Head band", (0, back(1.22, -0.027), 1.22), (0.253, 0.012, 0.034), trim, 0.005, lean)
    if variant == "B":
        box("Map pocket", (0, back(0.717, -0.055), 0.717), (0.322, 0.054, 0.288),
            hide, 0.023, lean)
        box("Map pocket cuff", (0, back(0.835, -0.063), 0.835), (0.33, 0.056, 0.045),
            inset, 0.015, lean)
    else:
        box("Rear cassette", (0, back(0.731, -0.053), 0.731),
            (0.248, 0.053, 0.454), joint, 0.021, lean)
        for i in range(7):
            z = 0.566+0.024*i
            box("Louvre", (0, back(z, -0.081), z), (0.164, 0.018, 0.011),
                metal if variant == "C" else shell, 0.004, (0.53, 0, 0))
        box("Plate", (0, back(0.845, -0.082), 0.845), (0.192, 0.008, 0.12), shell, 0.003, lean)
        for x in (-0.103, 0.103):
            for z in (0.531, 0.918):
                cylinder("Fastener", (x, back(z, -0.082), z), 0.007, 0.009, metal, 6, "Y")
        sign = bpy.data.curves.new("Seat mark", "FONT")
        sign.body = "02"
        sign.align_x = sign.align_y = "CENTER"
        sign.size = 0.116
        sign.extrude = 0.0007
        add("Mark", sign, trim, (0, back(0.845, -0.087), 0.845), (pi/2+pitch, 0, 0))
    return frame
