"""Pack the authored bridge's stationary render surfaces and bake the large panels.

This small importer is intentionally specific to the flat room export. Unknown
transforms, streams and instancing fail the build instead of moving a marker.
The bindings and collision model continue to use the authoring export.
"""
from __future__ import annotations
from dataclasses import dataclass, field
from struct import unpack_from, Struct

from geometry import Face, GLB, Geometry, mul, rgb
from lightmap import bake, chart

RECEIVERS={
    "Room_Wall_Plate": ("alloy", (.786,.806,.825),.11,.63),
    "Room_Ceiling_Plate": ("silver", (.806,.827,.839),.08,.71),
    "Ring coating": ("steel", (.235,.267,.297),.15,.64),
}
DECKS={"Floor_Plates","Ring_Deck_Plates","Captain_Room_Floor"}
TRI=Struct("<12f")


def stream(doc,data,index):
    entry=doc["accessors"][index]
    view=doc["bufferViews"][entry["bufferView"]]
    channels={"SCALAR":1,"VEC2":2,"VEC3":3}[entry["type"]]
    kind={5123:"H",5125:"I",5126:"f"}[entry["componentType"]]
    if "byteStride" in view or "sparse" in entry or view["buffer"]!=0:
        raise ValueError("Unsupported room stream layout")
    return unpack_from(f"<{entry['count']*channels}{kind}",data,
                       entry.get("byteOffset",0)+view.get("byteOffset",0))


@dataclass
class Batch:
    material:int
    owner:int|None
    position:list=field(default_factory=list)
    normal:list=field(default_factory=list)
    uv:list=field(default_factory=list)
    index:list=field(default_factory=list)
    patches:list=field(default_factory=list)

    def add(self,room,shadows,mat,position,normal,uv,index):
        offset=len(self.position)//3
        self.position.extend(position)
        self.normal.extend(normal)
        self.index.extend(offset+i for i in index)
        receiver=RECEIVERS.get(mat["name"])
        self.uv.extend(uv if not receiver else [.001]*len(uv))
        if mat.get("alphaMode","OPAQUE")!="OPAQUE":
            return
        glow=mat.get("emissiveFactor",(0,0,0))
        # Exported flat quads use two triangles with split normals at
        # hard edges. A bevel or a small textured edge only casts a shadow.
        used=set()
        for i in range(0,len(index),6):
            indices=index[i:i+6]
            if receiver and len(indices)==6 and indices[0]==indices[3] and indices[2]==indices[4]:
                corners=indices[:3]+indices[5:]
                n=normal[3*corners[0]:3*corners[0]+3]
                if len(set(corners))==4 and not used.intersection(corners) and all(
                        normal[3*j:3*j+3]==n for j in corners):
                    face=Face(tuple(position[3*j:3*j+3] for j in corners),n)
                    if chart(face,receiver[0]):
                        room.faces[receiver[0]].append(face)
                        self.patches.append((face,tuple(offset+j for j in corners)))
                        used.update(corners)
                        continue
            for j in range(0,len(indices),3):
                a,b,c=[position[t*3:t*3+3] for t in indices[j:j+3]]
                shadows.extend(TRI.pack(*a,*b,*c,*glow))

    def pack(self,glb):
        for face,indices in self.patches:
            for i,uv in zip(indices,face.uv):
                self.uv[2*i:2*i+2]=uv
        attrs=dict(POSITION=glb.accessor(self.position,3,True),
                   NORMAL=glb.accessor(self.normal,3),TEXCOORD_0=glb.accessor(self.uv,2))
        return dict(attributes=attrs,indices=glb.accessor(self.index,1),material=self.material)


def compile_room(doc,data,trim):
    root,=doc["scenes"][doc.get("scene",0)]["nodes"]
    nodes=doc["nodes"]
    if (any(k in doc for k in ("skins","animations")) or
            set(nodes[root].keys())!={"children","name"} or
            sorted(nodes[root]["children"])!=[i for i in range(len(nodes)) if i!=root]):
        raise ValueError("Expected the flat bridge export")
    mats=doc["materials"]
    coating=len(mats)
    mats.append(dict(name="Ring coating",doubleSided=True))
    glb=GLB("Bridge finish")
    glb.doc.update(nodes=nodes,scenes=doc["scenes"],scene=doc.get("scene",0),
                   meshes=[{"name":"Stationary room surfaces","primitives":[]}],
                   materials=mats,samplers=doc["samplers"],textures=doc["textures"],images=[])
    for image in doc["images"]:
        v=doc["bufferViews"][image["bufferView"]]
        start=v.get("byteOffset",0)
        glb.doc["images"].append({**image,"bufferView":glb.view(data[start:start+v["byteLength"]])})
    room=Geometry("bridge")
    shadows=bytearray()
    for name,faces in trim.faces.items():
        if name not in trim.finishes:
            continue
        finish=trim.finishes[name]
        glow=mul(rgb(finish.tint),finish.glow)
        for face in faces:
            v=face.vertices
            for j in range(2,len(v)):
                shadows.extend(TRI.pack(*v[0],*v[j-1],*v[j],*glow))
    batches={}
    original=0
    for i,node in enumerate(nodes):
        if "mesh" not in node:
            continue
        if set(node)-{"mesh","extras","name"}:
            raise ValueError(f"New room transform on {node['name']}")
        mesh=doc["meshes"][node.pop("mesh")]
        for p in mesh["primitives"]:
            if p.get("mode",4)!=4 or set(p["attributes"])!={"POSITION","NORMAL","TEXCOORD_0"}:
                raise ValueError(f"Unexpected topology on {node['name']}")
            original+=1
            material=p["material"]
            if mats[material]["name"]=="Room_Floor_Tread" and node["name"] in DECKS:
                material=coating
            m=mats[material]
            # Keep transparent sorting and sliding components independent.
            unique=(m.get("alphaMode","OPAQUE")!="OPAQUE" or
                    node.get("extras",{}).get("pixie_role")=="sim_joint")
            key=(material,i if unique else None)
            group=batches.setdefault(key,Batch(*key))
            pos,norm,uv=(stream(doc,data,p["attributes"][attr]) for attr in ("POSITION","NORMAL","TEXCOORD_0"))
            index=stream(doc,data,p["indices"])
            group.add(room,shadows,m,pos,norm,uv,index)
    atlas=None
    if room.baker:
        picture,_=bake(room,room.baker,room.rays,occluders=shadows,density=32,max_height=3968)
        if picture is None:
            raise ValueError("Missing bridge lighting")
        atlas=glb.image(picture)
        glb.doc["textures"][atlas]["sampler"]=len(glb.doc["samplers"])
        glb.doc["samplers"].append(dict(magFilter=9729,minFilter=9987,wrapS=33071,wrapT=33071))
    for m in mats:
        key=m["name"]
        if key in RECEIVERS:
            _,color,metal,rough=RECEIVERS[key]
            pbr=dict(baseColorFactor=[*color,1],metallicFactor=metal,roughnessFactor=rough)
            if atlas is not None:
                pbr["baseColorTexture"]=dict(index=atlas)
            m["pbrMetallicRoughness"]=pbr
        elif key=="Room_Scaffold_Steel":
            m["pbrMetallicRoughness"]=dict(baseColorFactor=[.351,.437,.475,1],metallicFactor=.48,roughnessFactor=.41)
    nodes[root]["mesh"]=0
    for group in batches.values():
        primitive=group.pack(glb)
        if group.owner is None:
            glb.doc["meshes"][0]["primitives"].append(primitive)
        else:
            n=nodes[group.owner]
            if "mesh" not in n:
                n["mesh"]=len(glb.doc["meshes"])
                glb.doc["meshes"].append({"name":n["name"],"primitives":[]})
            glb.doc["meshes"][n["mesh"]]["primitives"].append(primitive)
    print(f"Bridge finish: {original} to {len(batches)} draws, "
          f"{sum(len(g.index) for g in batches.values())//3} triangles, "
          f"{sum(len(g.patches) for g in batches.values())} surface charts")
    return glb.bytes()
