"""Small deterministic Y-up mesh compiler for the crew district.

A room has two outputs: render primitives grouped by finish, and a deliberately
simple collision skin. Neither requires Blender or the editor at load time.
"""
from __future__ import annotations
from collections import defaultdict
from dataclasses import dataclass
from io import BytesIO
from math import cos, sin, tau, sqrt, radians
from pathlib import Path
from struct import pack, unpack_from
from typing import NamedTuple
from PIL import Image, ImageDraw, ImageFont
import json
import os

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "models/crew"
FONT = ROOT / "fonts/inter-regular.ttf"
X, Y, Z = (1, 0, 0), (0, 1, 0), (0, 0, 1)
AXES = dict(x=X, y=Y, z=Z)
FACING = {"+x": ((0, 0, -1), Y), "-x": (Z, Y),
          "+z": (X, Y), "-z": ((-1, 0, 0), Y),
          "+y": (X, (0, 0, -1)), "-y": (X, Z)}

def add(a, b):
    return a[0]+b[0], a[1]+b[1], a[2]+b[2]

def sub(a, b):
    return a[0]-b[0], a[1]-b[1], a[2]-b[2]

def mul(a, s):
    return a[0]*s, a[1]*s, a[2]*s

def cross(a, b):
    return (a[1]*b[2] - a[2]*b[1], a[2]*b[0] - a[0]*b[2], a[0]*b[1] - a[1]*b[0])

def length(v):
    return sqrt(v[0]**2 + v[1]**2 + v[2]**2)

def norm(v):
    return mul(v, 1 / length(v))

def offset(p, u, a, v, b):
    return add(p, add(mul(u, a), mul(v, b)))

def facing_normal(facing):
    return cross(*FACING[facing])

def rgb(hexcode):
    return tuple(round((int(hexcode[i:i+2], 16)/255)**1.42, 5) for i in (1, 3, 5))

class Finish(NamedTuple):
    tint: str
    glow: float = 0
    metal: float = .1
    rough: float = .6

PALETTE = {
    "ivory":"#e5e4da", "white":"#faf9f5", "silver":"#aab5bf", "alloy":"#738495",
    "slate":"#455369", "graphite":"#29303c", "black":"#101722", "rubber":"#191e27",
    "red":"#b43540", "scarlet":"#ed4850", "amber":"#f19b42", "brass":"#bd9664",
    "oak":"#ae754c", "walnut":"#774934", "navy":"#263855", "teal":"#278582",
    "sage":"#759686", "blue":"#466b9b", "glass":"#13283a", "cloud":"#c4cdd1",
    "mist":"#d0d8dd", "porcelain":"#eee9df", "steel":"#5f6c7a", "forest":"#285750",
    "ochre":"#e7a262",
}
FINISHES = {name: Finish(col) for name, col in PALETTE.items()}
FINISHES.update(
    lamp=Finish("#fbfdff", .76), warm=Finish("#ffcf86", .83),
    ice=Finish("#afeaff", .80), cyan=Finish("#50dce8", .86),
    signal=Finish("#ff9632", .90), rose=Finish("#ff455b", .86), green=Finish("#73edbe", .78),
    brass=Finish("#d5a45e", 0, .62, .31), glass=Finish("#1d3645", .045, .22, .15),
    alloy=Finish("#8799ab", 0, .34, .36), silver=Finish("#aab5bf", 0, .45, .31))

@dataclass(slots=True)
class Face:
    vertices: tuple
    normal: tuple
    uv: tuple = ()

def binary_glb(doc, data):
    header = json.dumps(doc, separators=(",", ":"), ensure_ascii=True, allow_nan=False).encode()
    header += b" " * (-len(header) % 4)
    data = bytes(data) + bytes(-len(data) % 4)
    return (pack("<4sIII4s", b"glTF", 2, 28+len(header)+len(data), len(header), b"JSON")
            + header + pack("<I4s", len(data), b"BIN\0") + data)

def read_glb(path):
    blob = path.read_bytes()
    magic, ver, length_, head, chunk = unpack_from("<4sIII4s", blob)
    if (magic, ver, length_, chunk) != (b"glTF", 2, len(blob), b"JSON"):
        raise ValueError(path)
    return json.loads(blob[20:20+head]), blob[28+head:]

def publish(path, data):
    if path.exists() and path.read_bytes() == data:
        return
    path.parent.mkdir(exist_ok=True, parents=True)
    temp = path.with_name(path.name + ".building-" + str(os.getpid()))
    try:
        temp.write_bytes(data)
        temp.replace(path)
    finally:
        temp.unlink(missing_ok=True)

class GLB:
    def __init__(self, name):
        self.bin = bytearray()
        self.doc = dict(asset={"version":"2.0", "generator":"Lumen / Crew District"},
                        scene=0, scenes=[{"nodes":[0]}], nodes=[{"mesh":0, "name":name}],
                        meshes=[{"primitives":[]}], materials=[], buffers=[],
                        bufferViews=[], accessors=[])

    def view(self, data, target=0):
        self.bin.extend(bytes(-len(self.bin) % 4))
        v = dict(buffer=0, byteOffset=len(self.bin), byteLength=len(data))
        if target:
            v["target"] = target
        self.bin.extend(data)
        self.doc["bufferViews"].append(v)
        return len(self.doc["bufferViews"])-1

    def image(self, picture):
        f = BytesIO()
        picture.save(f, "PNG", compress_level=5)
        index = len(self.doc.setdefault("images", []))
        self.doc["images"].append(dict(bufferView=self.view(f.getvalue()), mimeType="image/png"))
        self.doc.setdefault("samplers", [dict(magFilter=9729, minFilter=9987, wrapS=33071, wrapT=33071)])
        self.doc.setdefault("textures", []).append(dict(source=index, sampler=0))
        return index

    def accessor(self, values, size, bounds=False):
        fmt = "f" if size > 1 else "I"
        data = pack(f"<{len(values)}{fmt}", *values)
        item = dict(bufferView=self.view(data, 34962 if size > 1 else 34963),
                    type="SCALAR" if size == 1 else f"VEC{size}",
                    count=len(values)//size, componentType=5126 if size > 1 else 5125)
        if bounds:
            item["min"] = [min(values[i::size]) for i in range(size)]
            item["max"] = [max(values[i::size]) for i in range(size)]
        self.doc["accessors"].append(item)
        return len(self.doc["accessors"])-1

    def add(self, name, faces, finish, texture=None, mask=False, two_sided=False):
        color = rgb(finish.tint)
        base = [round(c*(1-.65*finish.glow), 5) for c in color]
        pbr = dict(baseColorFactor=[*base, 1], metallicFactor=finish.metal, roughnessFactor=finish.rough)
        if texture is not None:
            pbr["baseColorTexture"] = {"index":texture}
        mat = dict(name=name, pbrMetallicRoughness=pbr, doubleSided=two_sided)
        if finish.glow:
            mat["emissiveFactor"] = [min(1, round(finish.glow*c, 5)) for c in color]
        if mask:
            mat.update(alphaMode="MASK", alphaCutoff=.34)
        self.doc["materials"].append(mat)
        pos, norms, uv, indices = [], [], [], []
        for face in faces:
            start = len(pos)//3
            for i, p in enumerate(face.vertices):
                pos.extend(p)
                norms.extend(face.normal if isinstance(face.normal[0], (float,int)) else face.normal[i])
                if texture is not None:
                    uv.extend(face.uv[i] if face.uv else (.001,.001))
                if i >= 2:
                    indices.extend((start, start+i-1, start+i))
        attrs = dict(POSITION=self.accessor(pos,3,True), NORMAL=self.accessor(norms,3))
        if uv:
            attrs["TEXCOORD_0"] = self.accessor(uv,2)
        self.doc["meshes"][0]["primitives"].append(dict(attributes=attrs, indices=self.accessor(indices,1),
                                                        material=len(self.doc["materials"])-1))

    def bytes(self):
        self.doc["buffers"] = [{"byteLength":len(self.bin)}]
        return binary_glb(self.doc, self.bin)

class Geometry:
    baker = None
    rays = 48

    def __init__(self, name, origin=(0,0,0), collision=None):
        self.name = name
        self.origin = origin
        self.faces = defaultdict(list)
        self.collision = collision
        self.finishes = dict(FINISHES)
        self.lettering = []
        self.decals = {}

    def material(self, name, color, glow=0.0, metal=.1, rough=.6):
        self.finishes[name] = Finish(color, glow, metal, rough)
        return name

    def _face(self, pts, mat, uv=(), normal=None):
        if normal is None:
            normal = norm(cross(sub(pts[1], pts[0]), sub(pts[2], pts[0])))
        self.faces[mat].append(Face(tuple(add(p,self.origin) for p in pts), normal, uv))

    def tri(self, a,b,c,mat):
        self._face((a,b,c),mat)

    def quad(self, a,b,c,d,mat):
        self._face((a,b,c,d),mat)

    def extrude(self, points, vector, mat):
        """Extrude a convex polygon in the direction of its outward normal."""
        if sum(a*b for a,b in zip(cross(sub(points[1],points[0]), sub(points[2],points[1])),vector)) < 0:
            points = list(reversed(points))
        top = [add(p,vector) for p in points]
        self._face(points[::-1],mat)
        self._face(top,mat)
        for i in range(len(points)):
            self.quad(points[i-1], points[i], top[i], top[i-1], mat)

    def box(self, center, size, mat, yaw=0, bevel=0, solid=False):
        x,y,z = center
        a,h,b = mul(size,.5)
        if min(a,b,h) <= 0:
            raise ValueError((center,size,mat))
        r = min(bevel, a*.97, b*.97)
        footprint = ([(-a+r,-b),(a-r,-b),(a,-b+r),(a,b-r),(a-r,b),(-a+r,b),(-a,b-r),(-a,-b+r)]
                     if r > .00001 else [(-a,-b),(a,-b),(a,b),(-a,b)])
        c,s = cos(radians(yaw)),sin(radians(yaw))
        corners = [(x+u*c+v*s,y-h,z+v*c-u*s) for u,v in footprint]
        self.extrude(corners,(0,2*h,0),mat)
        if solid:
            self.block(center, size, yaw)

    def block(self, center, size, yaw=0):
        if self.collision is not None:
            self.collision.box(add(center,self.origin), size, "slate",yaw)

    def rod(self, start, end, radius, mat, sides=8, radius2=None):
        w = norm(sub(end,start))
        u = norm(cross(w, Y if abs(w[1])<.85 else X))
        v = cross(w,u)
        ns = [add(mul(u,cos(tau*i/sides)),mul(v,sin(tau*i/sides))) for i in range(sides)]
        bottom = [add(start,mul(n,radius)) for n in ns]
        top = [add(end,mul(n,radius if radius2 is None else radius2)) for n in ns]
        self._face(bottom[::-1],mat)
        self._face(top,mat)
        for i in range(sides):
            self._face((bottom[i-1],bottom[i],top[i],top[i-1]),mat,normal=(ns[i-1],ns[i],ns[i],ns[i-1]))

    def cyl(self, center, radius, height, mat, axis="y", sides=16, solid=False):
        d = mul(AXES[axis],height*.5)
        self.rod(sub(center,d),add(center,d),radius,mat,sides)
        if solid and self.collision is not None:
            self.collision.cyl(add(self.origin,center),radius,height,"slate",axis,10)

    def sphere(self, center, radii, mat, sides=12, rings=6):
        def ring_point(i,j):
            a, b = tau*i/sides, tau*.5*(j/rings-.5)
            n = (cos(b)*cos(a),sin(b),-cos(b)*sin(a))
            p = tuple(c+u*v for c,u,v in zip(center,n,radii))
            return p, norm(tuple(u/v for u,v in zip(n,radii)))
        rows = [[ring_point(i,j) for i in range(sides)] for j in range(rings+1)]
        for j in range(rings):
            for i in range(sides):
                a,b = rows[j],rows[j+1]
                face = [a[i-1],a[i],b[i],b[i-1]]
                if not j:
                    del face[0]
                if j==rings-1:
                    face.pop()
                self._face([p for p,n in face],mat,normal=tuple(n for p,n in face))

    def card(self, center, width, height, facing, mat, uv=(0,0,1,1)):
        u,v = FACING[facing] if isinstance(facing,str) else facing
        a,b,c,d = uv
        self._face([offset(center,u,x*width,v,y*height) for x,y in
                    ((-.5,-.5),(.5,-.5),(.5,.5),(-.5,.5))],mat,((a,d),(c,d),(c,b),(a,b)))

    def text(self, label, center, height, mat="lamp", facing="+x", *, max_width=None):
        self.lettering.append((label,center,height,mat,facing,max_width))

    def poster(self, image, name, center, width, height, facing):
        # The SDK samples a glTF base map as sRGB and presents linear light.
        # These authored monitor luminances are already in display space.
        if name not in self.decals:
            curve=[round(255*(12.92*x if x<.0031308 else 1.055*x**(1/2.4)-.055))
                   for x in (v/255 for v in range(256))]
            self.decals[name]=image.point(curve*3)
        self.card(center,width,height,facing,name)

    def _atlas(self):
        font = ImageFont.truetype(str(FONT),82)
        rows = {}
        x,y,side,pad = 8,8,2048,8
        for label,*_ in self.lettering:
            if label in rows:
                continue
            bounds = font.getbbox(label,stroke_width=2)
            w,h = bounds[2]-bounds[0], bounds[3]-bounds[1]
            if w >= side-pad*2:
                raise ValueError("Split label: "+label)
            if x+w+pad>side:
                x,y = pad,y+124
            rows[label]=(x,y,w,h,bounds)
            x+=w+pad*2
        height = 1 << (y+128).bit_length()
        pic = Image.new("RGBA",(side,height),(255,255,255,0))
        draw = ImageDraw.Draw(pic)
        for label,(x,y,w,h,b) in rows.items():
            draw.text((x-b[0],y-b[1]),label,font=font,fill="white",stroke_width=2,stroke_fill="white")
        for label,center,h_,mat,facing,limit in self.lettering:
            x,y,w,h,_ = rows[label]
            self.card(center,min(w*h_/64,limit or len(label)*h_*.85),h*h_/64,facing,
                      "type_"+mat,((x-1)/side,(y-1)/height,(x+w+1)/side,(y+h+1)/height))
        return pic

    def build(self):
        glb = GLB(self.name)
        baked=set()
        if self.baker and self.name not in ("district-collision","shaft-a","bridge-trim"):
            from lightmap import bake
            atlas,baked=bake(self,self.baker,self.rays)
            if atlas is not None:
                light=glb.image(atlas)
        if self.lettering:
            text_image = glb.image(self._atlas())
            self.lettering.clear()
        for mat,faces in self.faces.items():
            if mat.startswith("type_"):
                glb.add(mat,faces,self.finishes[mat[5:]],text_image,True)
            elif mat in self.decals:
                glb.add(mat,faces,Finish("#ffffff",0,0,.86),glb.image(self.decals[mat]))
            elif mat in baked:
                glb.add(mat,faces,self.finishes[mat],light)
            else:
                glb.add(mat,faces,self.finishes[mat],two_sided=mat.startswith("foliage") or mat=="glass_sheet")
        return glb.bytes()

    def save(self):
        data = self.build()
        path=OUTPUT/(self.name+".glb")
        publish(path,data)
        tris = sum(len(face.vertices)-2 for faces in self.faces.values() for face in faces)
        print(f"{self.name:24} {tris:6} triangles  {len(self.faces):2} batches  {len(data)/1024:7.1f} KiB")
        return tris
