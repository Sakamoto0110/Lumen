"""Chart packing and native, deterministic diffuse occlusion for stationary surfaces."""
from __future__ import annotations
from struct import pack
from math import ceil
from hashlib import sha256
from pathlib import Path
from tempfile import NamedTemporaryFile
import subprocess
from PIL import Image

from geometry import cross, mul, sub, add, norm, length, rgb

PAD=3
def finish_for(name, n):
    if name in {"walnut","oak","timber","ash"}:
        return 1
    if name in {"mat","rug","linen","duvet","terracotta","moss","brick","sage","teal"}:
        return 2
    if name in {"graphite","alloy","silver","slate","steel","cloud","brass"}:
        return 4 if n[1]>.94 else 3
    return 0

def dot(u,v):
    return u[0]*v[0]+u[1]*v[1]+u[2]*v[2]

def chart(face,mat):
    if face.uv or not isinstance(face.normal[0],(float,int)):
        return None
    pts=face.vertices
    a=pts[0]
    length_sq,axis=max(((dot(d,d),d) for d in [sub(p,pts[i-1]) for i,p in enumerate(pts)]),
                       key=lambda v:v[0])
    if length_sq<.012:
        return None
    u=norm(axis)
    v=cross(face.normal,u)
    flats=[(dot(sub(p,a),u),dot(sub(p,a),v)) for p in pts]
    x,y=[min(s) for s in zip(*flats)]
    dx,dy=[max(s)-start for s,start in zip(zip(*flats),(x,y))]
    if min(dx,dy)<.052 or dx*dy<.018:
        return None
    corner=add(a,add(mul(u,x),mul(v,y)))
    uv=tuple(((i-x)/dx,(j-y)/dy) for i,j in flats)
    return (face,mat,corner,mul(u,dx),mul(v,dy),dx,dy,uv)

def layout(surfaces,width,density):
    rects=[]
    for surface in surfaces:
        face,mat,corner,u,v,dx,dy,uv=surface
        # Small furniture gets proportionally finer detail than large panels.
        density_here=density*min(1.85,max(.65,1.43/(dx*dy)**.145))
        w=max(3,min(width-2*PAD-1,ceil(dx*density_here)))
        h=max(3,ceil(dy*density_here))
        rects.append((w,h,surface))
    rects.sort(key=lambda item:(item[1],item[0]),reverse=True)
    x,y,tall=0,20,0
    output=[]
    for w,h,surface in rects:
        if x+w+2*PAD>width:
            x,y,tall=0,y+tall,0
        output.append((x+PAD,y+PAD,w,h,surface))
        tall=max(tall,h+2*PAD)
        x+=w+2*PAD
    return ceil((y+tall)/64)*64,output

def bake(room,program,rays,*,occluders=b"",density=21,max_height=2048):
    surfaces=[]
    triangles=bytearray(occluders)
    names=set()
    for mat,faces in room.faces.items():
        if mat not in room.finishes:
            continue
        finish=room.finishes[mat]
        glow=mul(rgb(finish.tint),finish.glow)
        for face in faces:
            points=face.vertices
            for i in range(2,len(points)):
                triangles.extend(pack("<12f", *points[0],*points[i-1],*points[i],*glow))
            if finish.glow==0 and mat not in ("black","rubber") and not mat.startswith("foliage"):
                patch=chart(face,mat)
                if patch:
                    surfaces.append(patch)
                    names.add(mat)
    if not surfaces:
        return None,set()
    width=2048 if len(surfaces)>350 else 1024
    while True:
        height,packed=layout(surfaces,width,density)
        if height<=max_height or density<=8:
            break
        density*=.88
    blob=bytearray(pack("<7I",1,width,height,len(triangles)//48,len(packed),rays,PAD))
    blob.extend(triangles)
    for x,y,w,h,(face,mat,corner,u,v,dx,dy,uv) in packed:
        face.uv=tuple(((x+.5+(w-1)*i)/width,(y+.5+(h-1)*j)/height) for i,j in uv)
        blob.extend(pack("<5I12f",x,y,w,h,finish_for(mat,face.normal),*corner,*u,*v,*face.normal))
    # Reuse only exact matches. A moved chair, light, finish, ray budget or
    # native baker change invalidates the affected room, never its neighbours.
    cache=Path(program).parent/"crew-lightmaps"
    cache.mkdir(exist_ok=True)
    digest=sha256(Path(program).read_bytes())
    digest.update(blob)
    path=cache/f"{room.name}-{rays}.png"
    if path.is_file():
        try:
            with Image.open(path) as previous:
                if (previous.mode=="RGB" and previous.size==(width,height)
                        and previous.info.get("input")==digest.hexdigest()):
                    return previous.copy(),names
        except (OSError,ValueError,SyntaxError):
            pass
    data=subprocess.run([str(program)],check=True,input=blob,stdout=subprocess.PIPE).stdout
    if len(data)!=width*height*3:
        raise ValueError(f"Incomplete lighting atlas for {room.name}")
    from PIL.PngImagePlugin import PngInfo
    image=Image.frombytes("RGB",(width,height),data)
    metadata=PngInfo()
    metadata.add_text("input",digest.hexdigest())
    with NamedTemporaryFile(dir=cache,delete=False) as file:
        pending=Path(file.name)
    try:
        image.save(pending,"PNG",pnginfo=metadata,compress_level=2)
        pending.replace(path)
    finally:
        pending.unlink(missing_ok=True)
    return image,names
