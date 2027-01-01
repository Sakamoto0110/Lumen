"""Offline textures for the commons outlook and the exterior sky."""
from __future__ import annotations
import subprocess
from hashlib import sha256
from io import BytesIO
from pathlib import Path
from PIL import Image
from PIL.PngImagePlugin import PngInfo

from geometry import OUTPUT, ROOT, publish

compiler=ROOT/"build/lumen/LumenCrewBake.exe"

def render(key,program=None):
    exe=Path(program) if program else compiler
    size={"outlook":(2560,1120),"weather":(2560,1120),"panorama":(4096,2048)}[key]
    if not exe.exists():
        raise FileNotFoundError(f"Build LumenCrewBake first. Missing {exe}")
    path=(OUTPUT/(key+".png") if key in ("panorama","weather") else
          exe.parent/"crew-lightmaps"/"outlook.png")
    # Cache the expensive offline render. Copy the authored panorama to the
    # game, bake the simulated wall directly inside the commons GLB.
    digest=sha256()
    digest.update(Path(__file__).with_name("sky.inc").read_bytes())
    digest.update(Path(__file__).with_name("bake.cpp").read_bytes())
    digest.update(key.encode())
    fingerprint=digest.hexdigest()
    if path.is_file():
        try:
            with Image.open(path) as cached:
                if cached.info.get("input")==fingerprint and cached.size==size and cached.mode=="RGB":
                    return cached.copy()
        except (OSError,ValueError,SyntaxError):
            pass
    data=subprocess.run([str(exe),"--"+key],stdout=subprocess.PIPE,check=True).stdout
    if len(data)!=size[0]*size[1]*3:
        raise ValueError("Incomplete celestial texture")
    picture=Image.frombytes("RGB",size,data)
    with BytesIO() as buffer:
        info=PngInfo()
        info.add_text("input",fingerprint)
        picture.save(buffer,format="PNG",pnginfo=info,compress_level=6)
        publish(path,buffer.getvalue())
    return picture

if __name__=="__main__":
    for key in ("outlook","panorama","weather"):
        print(key,render(key).size,flush=True)
