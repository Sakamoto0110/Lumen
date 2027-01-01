"""Generate the Titan Pulse study and the single static game mesh.

Run in Blender's Python with this script's __file__ set. A separate scene is
written as a library, then discarded from the running Blender session. Open
titan-pulse.blend and render frame 1 to reproduce the studio view.
"""

from collections import Counter
from math import cos, sin, pi, hypot, radians
from pathlib import Path
import json
import struct

import bpy
from mathutils import Vector


HERE = Path(__file__).resolve().parent
MODEL = HERE.parents[2] / "models" / "titan-pulse.glb"
BLEND = HERE / "titan-pulse.blend"
NAME = "Titan Pulse"
ONYX, EDGE, GOLD, EMBER, HEAT, STAR = range(6)
# Tint, metallic fraction, roughness, linear emission. Emission factors stay
# within the standard glTF 2.0 range, including the brightest incandescent facets.
FINISHES = (
    ("Tungsten", "40332E", .66, .31, (.026, .006, .001)),
    ("Firelit titanium", "AC7252", .68, .30, (.16, .033, .004)),
    ("Marigold", "FFBB27", .58, .28, (.71, .224, .009)),
    ("Ember", "FF6814", .08, .22, (1., .090, .002)),
    ("Incandescent yellow", "FFF2A2", .06, .21, (1., .665, .122)),
    ("Star white", "FFFEEC", .03, .24, (1., .976, .796)),
)


def tint(hex_code):
    return tuple(((int(hex_code[i:i+2], 16) / 255 + .055) / 1.055) ** 2.4 for i in (0, 2, 4))


def polar(x, radius, angle, offset=0):
    return (x, radius*cos(angle) - offset*sin(angle), radius*sin(angle) + offset*cos(angle))


class Crystal:
    """Build closed, independently editable facet groups in a single mesh."""

    def __init__(self):
        self.points = []
        self.faces = []
        self.colors = []

    def ring(self, points):
        first = len(self.points)
        self.points.extend(points)
        return list(range(first, len(self.points)))

    def face(self, corners, color):
        self.faces.append(tuple(corners))
        self.colors.append(color)

    def link(self, a, b, colors):
        for i, color in enumerate(colors):
            j = (i + 1) % len(a)
            self.face((a[i], a[j], b[j], b[i]), color)

    def heart(self):
        # Two unequal tips with a staggered octagonal belt. Every triangular
        # fracture has its own colour and a flat normal.
        rings = []
        for x, radius, twist in ((-1.38, .248, 16), (-.72, .450, 5), (.37, .522, 18),
                                 (.97, .389, 12), (1.36, .31, 24)):
            rings.append(self.ring(polar(x, radius, i*pi/4 + radians(twist)) for i in range(8)))
        aft, forward = self.ring([(-2., 0., 0.), (2., 0., 0.)])
        for i in range(8):
            j = (i+1) % 8
            self.face((aft, rings[0][j], rings[0][i]), [STAR, HEAT, EMBER, HEAT][i%4])
            self.face((forward, rings[-1][i], rings[-1][j]), [HEAT, STAR, EMBER, HEAT][i%4])
            for k, (a, b) in enumerate(zip(rings, rings[1:])):
                self.face((a[i], a[j], b[j]), [HEAT, EMBER, STAR, HEAT][(i+k)%4])
                self.face((a[i], b[j], b[i]), [STAR, HEAT, EMBER, STAR][(i+2*k)%4])

    def petal(self, angle, sections, palette, caps, twist=0):
        # A hexagonal section forms folded, chamfered plates and bright splinters.
        loops = []
        for x, inner, outer, half_width in sections:
            bevel = (outer-inner)*.26
            section = ((inner, -.63), (outer-bevel, -1), (outer, -.55),
                       (outer, .55), (outer-bevel, 1), (inner, .63))
            loops.append(self.ring(polar(x, r, angle + twist*x, half_width*t) for r, t in section))
        self.face(reversed(loops[0]), caps[0])
        for a, b, colors in zip(loops, loops[1:], palette):
            self.link(a, b, colors)
        self.face(loops[-1], caps[1])

    def construct(self):
        self.heart()
        carbon = (ONYX, EDGE, ONYX, EDGE, ONYX, ONYX)
        gold = (GOLD, GOLD, GOLD, GOLD, GOLD, ONYX)
        light = (EMBER, HEAT, STAR, HEAT, EMBER, HEAT)
        for i in range(4):
            a = i*pi/2
            # Four flared petals leave full-length windows into the crystal.
            self.petal(a, [
                (-1.62, .862, .968, .054),
                (-1.31, .731, 1., .176),
                (-1.16, .669, .964, .21),
                (-.74, .494, .798, .276),
                (-.47, .489, .706, .258),
            ], [carbon, gold, carbon, carbon], (GOLD, EDGE))
            self.petal(a, [
                (-.448, .490, .69, .25),
                (-.23, .492, .712, .213),
                (.278, .486, .80, .193),
                (.37, .481, .789, .185),
                (.534, .46, .745, .184),
            ], [carbon, carbon, gold, carbon], (ONYX, EDGE))
            self.petal(a, [
                (.568, .475, .722, .171),
                (.804, .425, .664, .153),
                (1.35, .312, .412, .073),
                (1.48, .289, .315, .022),
            ], [carbon, carbon, gold], (GOLD, GOLD))
            # A white-hot vein follows each shifting crest.
            self.petal(a, [
                (-1.05, .902, .924, .037),
                (-.744, .793, .81, .054),
                (-.542, .72, .738, .028),
            ], [light, light], (HEAT, EMBER))
            self.petal(a, [
                (-.389, .683, .709, .032),
                (-.226, .692, .724, .045),
                (.175, .768, .792, .012),
            ], [light, light], (EMBER, HEAT))
            # Four detached, skewed crystals make a second star from the rear.
            self.petal(a+pi/4, [
                (-1.708, .60, .635, .026),
                (-1.118, .472, .675, .118),
                (-.82, .453, .579, .113),
                (-.67, .454, .519, .036),
            ], [light, (EMBER, EMBER, HEAT, STAR, EMBER, HEAT), gold], (STAR, GOLD), twist=.156)
            self.petal(a+pi/4, [
                (.082, .53, .569, .043),
                (.22, .498, .609, .090),
                (.405, .496, .618, .091),
                (1.072, .38, .412, .022),
            ], [gold, carbon, light], (GOLD, STAR), twist=.156)
        return self


def _game_xyz(point):
    x, y, z = point
    return x, z, -y


def export(mesh):
    """Write only the faceted surface and standard PBR factors to the game."""
    mesh.calc_loop_triangles()
    binary = bytearray()
    views, accessors, primitives, materials = [], [], [], []

    def stream(rows, fmt, component, kind, position=False):
        while len(binary) % 4:
            binary.append(0)
        start = len(binary)
        pack = struct.Struct("<"+fmt).pack
        for row in rows:
            binary.extend(pack(*row))
        views.append(dict(buffer=0, byteOffset=start, byteLength=len(binary)-start,
                          target=34963 if kind == "SCALAR" else 34962))
        data = dict(bufferView=len(views)-1, componentType=component, count=len(rows), type=kind)
        if position:
            data.update(min=list(map(min, zip(*rows))), max=list(map(max, zip(*rows))))
        accessors.append(data)
        return len(accessors)-1

    for slot, (label, color, metal, rough, glow) in enumerate(FINISHES):
        pbr = dict(baseColorFactor=[*tint(color), 1], metallicFactor=metal, roughnessFactor=rough)
        materials.append(dict(name=label, pbrMetallicRoughness=pbr, emissiveFactor=glow))
        indices, vertices = [], {}
        for tri in mesh.loop_triangles:
            if tri.material_index != slot:
                continue
            a, b, c = (mesh.vertices[i].co for i in tri.vertices)
            n = (b-a).cross(c-a)
            assert n.length > 1.e-7
            normal = _game_xyz(n.normalized())
            for corner in (a,b,c):
                data = _game_xyz(corner), normal
                indices.append((vertices.setdefault(data, len(vertices)),))
        points, normals = zip(*vertices)
        pos = stream(points, "3f", 5126, "VEC3", True)
        norm = stream(normals, "3f", 5126, "VEC3")
        idx = stream(indices, "H", 5123, "SCALAR")
        primitives.append(dict(attributes=dict(POSITION=pos, NORMAL=norm), indices=idx, material=slot))
    while len(binary) % 4:
        binary.append(0)
    tree = dict(asset={"version":"2.0", "generator":"Lumen / Titan Pulse"}, scene=0,
                scenes=[dict(nodes=[0])], nodes=[dict(name=NAME, mesh=0)],
                meshes=[dict(name=NAME, primitives=primitives)], materials=materials,
                buffers=[dict(byteLength=len(binary))], bufferViews=views, accessors=accessors)
    text = bytearray(json.dumps(tree, separators=(",", ":")).encode())
    text.extend(b" " * (-len(text) % 4))
    file = struct.pack("<4sII", b"glTF", 2, 28+len(text)+len(binary))
    file += struct.pack("<I4s", len(text), b"JSON") + text
    file += struct.pack("<I4s", len(binary), b"BIN\0") + binary
    if not MODEL.is_file() or MODEL.read_bytes() != file:
        MODEL.write_bytes(file)
    return dict(triangles=len(mesh.loop_triangles), bytes=len(file))


def _backdrop(world):
    """Low-intensity star field and amber haze, confined to the studio world."""
    world.use_nodes = True
    tree = world.node_tree
    nodes, connect = tree.nodes, tree.links.new
    src = nodes.new("ShaderNodeTexCoord")
    src.location = (-1350, 170)
    origin = nodes.new("ShaderNodeVectorMath")
    origin.operation = "SUBTRACT"
    origin.inputs[1].default_value = (.42, .47, 0.)
    origin.location = (-1110, 170)
    connect(src.outputs["Window"], origin.inputs[0])
    scale = nodes.new("ShaderNodeVectorMath")
    scale.operation = "MULTIPLY"
    scale.location = (-900, 170)
    scale.inputs[1].default_value = (1.65, 1., 0.)
    connect(origin.outputs[0], scale.inputs[0])
    distance = nodes.new("ShaderNodeVectorMath")
    distance.location = (-670, 430)
    distance.operation = "LENGTH"
    connect(scale.outputs[0], distance.inputs[0])
    halo = nodes.new("ShaderNodeValToRGB")
    halo.location = (-435, 430)
    halo.color_ramp.interpolation = "EASE"
    halo.color_ramp.elements[0].color = (.23, .039, .004, 1.)
    halo.color_ramp.elements[1].color = (.003, .001, .001, 1.)
    halo.color_ramp.elements.new(.45).color = (.038, .008, .003, 1.)
    halo.color_ramp.elements.new(.77).color = (.007, .004, .004, 1.)
    connect(distance.outputs["Value"], halo.inputs[0])
    specks = nodes.new("ShaderNodeTexVoronoi")
    specks.location = (-670, 20)
    specks.voronoi_dimensions = "2D"
    specks.inputs["Scale"].default_value = 12.
    connect(scale.outputs[0], specks.inputs["Vector"])
    sparks = nodes.new("ShaderNodeValToRGB")
    sparks.location = (-435, 20)
    sparks.color_ramp.elements[0].color = (3., .78, .19, 1.)
    sparks.color_ramp.elements[1].color = (0., 0., 0., 1.)
    sparks.color_ramp.elements[1].position = .016
    connect(specks.outputs["Distance"], sparks.inputs[0])
    add = nodes.new("ShaderNodeMixRGB")
    add.location = (-130, 230)
    add.blend_type = "ADD"
    add.inputs[0].default_value = 1.
    connect(halo.outputs[0], add.inputs[1])
    connect(sparks.outputs[0], add.inputs[2])
    background = nodes["Background"]
    background.location = (100, 220)
    nodes["World Output"].location = (345, 220)
    connect(add.outputs[0], background.inputs["Color"])


def _glow(scene, own):
    tree = own(bpy.data.node_groups.new("Pulse | Incandescence", "CompositorNodeTree"))
    scene.compositing_node_group = tree
    tree.interface.new_socket(name="Image", in_out="OUTPUT", socket_type="NodeSocketColor")
    output = tree.nodes.new("NodeGroupOutput")
    output.location = (520, 120)
    render = tree.nodes.new("CompositorNodeRLayers")
    render.location = (-400, 120)
    render.scene = scene
    previous = render.outputs["Image"]
    for i, (size, amount, threshold, hue) in enumerate((
        (.25, .47, 1.75, (1., .62, .18, 1.)),
        (.77, .39, 1.45, (1., .29, .036, 1.)),
    )):
        glare = tree.nodes.new("CompositorNodeGlare")
        glare.location = (i*245 - 100, 120)
        glare.inputs["Type"].default_value = "Fog Glow"
        glare.inputs["Quality"].default_value = "High"
        glare.inputs["Size"].default_value = size
        glare.inputs["Strength"].default_value = amount
        glare.inputs["Threshold"].default_value = threshold
        glare.inputs["Tint"].default_value = hue
        tree.links.new(previous, glare.inputs["Image"])
        previous = glare.outputs["Image"]
    tree.links.new(previous, output.inputs[0])



def studio(scene, own):
    """Use an isolated camera and studio lamps for the Blender presentation."""
    def place(label, data, at):
        ob = own(bpy.data.objects.new(label, data))
        scene.collection.objects.link(ob)
        ob.location = at
        ob.rotation_euler = (-Vector(at)).to_track_quat("-Z", "Y").to_euler()
        return ob

    lens = own(bpy.data.cameras.new("Pulse • Hero"))
    lens.type = "ORTHO"
    lens.ortho_scale = 5.30
    lens.shift_y = -.047
    scene.camera = place("Pulse • Hero", lens, (-5.1, -10.7, 5.7))
    scene.camera.rotation_euler.rotate_axis("Z", -.14)
    for label, at, power, size, hue in (
        ("Key", (-2., -3., 5.), 580, 4., (1., .95, .85)),
        ("Gold rim", (1., 3., 3.), 1120, 3., (1., .63, .19)),
        ("Copper edge", (-3., 1., -2.), 750, 2., (1., .44, .14)),
        ("Bounce", (3., -4., -3.), 400, 2., (1., .32, .04)),
    ):
        lamp = own(bpy.data.lights.new("Pulse • " + label, "AREA"))
        lamp.energy, lamp.size, lamp.color = .67 * power, size, hue
        place("Pulse • " + label, lamp, at)
    scene.world = own(bpy.data.worlds.new("Pulse • Midnight"))
    _backdrop(scene.world)
    _glow(scene, own)
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 20
    scene.cycles.use_denoising = True
    scene.cycles.max_bounces = 4
    scene.render.resolution_x = 1920
    scene.render.resolution_y = 1080
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGB"
    scene.render.filepath = "//titan-pulse.png"
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"
    scene.view_settings.exposure = -1.07


def build():
    owned = []

    def own(data):
        owned.append(data)
        return data

    try:
        scene = own(bpy.data.scenes.new("Titan Pulse | Crystal"))
        form = Crystal().construct()
        edges = Counter(tuple(sorted(pair)) for face in form.faces
                        for pair in zip(face, face[1:]+face[:1]))
        assert set(edges.values()) == {2}
        assert max(hypot(y, z) for _, y, z in form.points) <= 1.01
        unit = max(hypot(y, z) for _, y, z in form.points)
        mesh = own(bpy.data.meshes.new(NAME))
        mesh.from_pydata([(x,y/unit,z/unit) for x,y,z in form.points], [], form.faces)
        for label, color, metal, rough, glow in FINISHES:
            material = own(bpy.data.materials.new("Pulse • " + label))
            material.diffuse_color = (*tint(color), 1)
            material.use_nodes = True
            shader = material.node_tree.nodes["Principled BSDF"]
            shader.inputs["Base Color"].default_value = material.diffuse_color
            shader.inputs["Metallic"].default_value = metal
            shader.inputs["Roughness"].default_value = rough
            shader.inputs["Emission Color"].default_value = (*glow, 1)
            shader.inputs["Emission Strength"].default_value = (1., 1., 1.3, 2.2, 4., 9.)[len(mesh.materials)]
            mesh.materials.append(material)
        for polygon, color in zip(mesh.polygons, form.colors):
            polygon.material_index = color
        mesh.update()
        body = own(bpy.data.objects.new(NAME, mesh))
        scene.collection.objects.link(body)
        studio(scene, own)
        result = export(mesh)
        bpy.data.libraries.write(str(BLEND), {scene}, fake_user=True, compress=True)
        return result
    finally:
        bpy.data.batch_remove(ids=owned)


if __name__ == "__main__":
    print(build())
