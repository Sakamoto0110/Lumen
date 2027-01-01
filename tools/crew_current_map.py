"""Turn LumenCrewWaterTests' optional velocity patch into an offline comparison."""
from __future__ import annotations

import argparse
import base64
import csv
import json
import math
from pathlib import Path
import struct

# Mirrors WritePatch in tests/CrewWaterTests.cpp. Each field is sampled at
# the centre of a cell every fourth tick, with frame zero before release.
WIDTH, HEIGHT = 26, 23
FIELDS = ["tick", "aperture", "x", "z", "free_depth", "free_vx", "free_vz",
          "prone_depth", "prone_vx", "prone_vz"]


def read_pair(path: Path) -> dict:
    samples = bytearray()
    gates = []
    stride = WIDTH * HEIGHT
    with path.open(encoding="utf-8-sig", newline="") as source:
        reader = csv.reader(source)
        if next(reader, []) != FIELDS:
            raise ValueError("Expected paired field CSV from LumenCrewWaterTests")
        for index, row in enumerate(reader):
            frame, offset = divmod(index, stride)
            z, x = divmod(offset, WIDTH)
            tick, gate, u, v, *vectors = map(float, row)
            if (not all(math.isfinite(n) for n in (tick, gate, u, v)) or
                    tick != frame * 4 or not (0 <= gate <= 1) or
                    abs(u - (21.5 + x * .2)) > .001 or abs(v - (-2.7 + z * .2)) > .001):
                raise ValueError(f"Inconsistent sample position at line {index + 2}")
            if not offset:
                gates.append(gate)
            if gate != gates[frame] or len(vectors) != 6:
                raise ValueError(f"Missing or inconsistent data at line {index + 2}")
            if not all(math.isfinite(n) and abs(n) < 32 for n in vectors) or min(vectors[::3]) < 0:
                raise ValueError(f"Invalid physical field at line {index + 2}")
            # Millimetres and millimetres per second. Explicit little endian
            # keeps the standalone viewer independent of the machine.
            samples.extend(struct.pack("<6h", *(round(n * 1000) for n in vectors)))
    if len(gates) != 50 or len(samples) != stride * len(gates) * 12:
        raise ValueError("Incomplete door release")
    return {"width": WIDTH, "height": HEIGHT, "aperture": gates,
            "data": base64.b64encode(samples).decode("ascii")}


def main() -> None:
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("profile", type=Path)
    cli.add_argument("output", type=Path)
    cli.add_argument("--guide", action="store_true", help="Link back to the field guide in this folder")
    opt = cli.parse_args()
    if opt.output.suffix.lower() != ".html" or opt.output.resolve() == Path(__file__).with_suffix(".html").resolve():
        cli.error("Use a separate HTML output path")
    data = read_pair(opt.profile)
    template = Path(__file__).with_suffix(".html").read_text(encoding="utf-8")
    if template.count("__FIELD_DATA__") != 1:
        raise ValueError("Invalid report template")
    page = template.replace("__FIELD_DATA__", json.dumps(data, separators=(",", ":")))
    if not opt.guide:
        page = page.replace('<a href="index.html">Field guide ↗</a>', '')
    opt.output.write_text(page, encoding="utf-8")
    print(f"{opt.output} · {len(data['aperture'])} time slices · {WIDTH} × {HEIGHT} cells per case")


if __name__ == "__main__":
    main()
