"""Rename glTF nodes 'PREFIX.Outline' / 'PREFIX.Base' / 'PREFIX.Cap' to 'Outline' / 'Base' / 'Cap'.
Blender needs unique object names; the Pixie spec wants these exact child names. Rewrites the GLB in place."""
import json, re, struct, sys

PAT = re.compile(r"^.+\.(Outline|Base|Cap)$")

def rewrite(path):
    b = open(path, "rb").read()
    magic, ver, _ = struct.unpack_from("<4sII", b, 0)
    assert magic == b"glTF" and ver == 2
    clen, ctype = struct.unpack_from("<I4s", b, 12)
    assert ctype == b"JSON"
    js = json.loads(b[20:20 + clen])
    rest = b[20 + clen:]                      # BIN chunk (header + data), untouched
    n = 0
    for node in js.get("nodes", []):
        m = PAT.match(node.get("name", ""))
        if m:
            node["name"] = m.group(1)
            n += 1
    # drop the MCP addon's own scene flag, which is not part of the asset
    for sc in js.get("scenes", []):
        ex = sc.get("extras")
        if isinstance(ex, dict):
            for k in [k for k in ex if k.startswith("blendermcp")]:
                del ex[k]
            if not ex:
                del sc["extras"]
    out = json.dumps(js, separators=(",", ":")).encode("utf-8")
    out += b" " * ((4 - len(out) % 4) % 4)
    total = 12 + 8 + len(out) + len(rest)
    with open(path, "wb") as f:
        f.write(struct.pack("<4sII", b"glTF", 2, total))
        f.write(struct.pack("<I4s", len(out), b"JSON"))
        f.write(out)
        f.write(rest)
    print("%-28s renamed %2d nodes" % (path.replace("\\", "/").split("/")[-1], n))

for p in sys.argv[1:]:
    rewrite(p)
