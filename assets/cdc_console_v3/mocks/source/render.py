"""Rebuild the non-production concept plates with Python, Pillow and Blender 5.3.

    python -B render.py

Use --blender with the full path to the Blender executable if needed.
The study never saves a .blend or writes a game asset.
"""
from argparse import ArgumentParser
from pathlib import Path
import shutil
import subprocess
import sys

HERE = Path(__file__).resolve().parent
DEFAULT = r"C:\Program Files\Blender Foundation\Blender 5.3\blender.exe"

def render():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("--blender", default=shutil.which("blender") or DEFAULT)
    args = parser.parse_args()
    subprocess.run([sys.executable, "-B", HERE / "art.py", "ABC"], check=True)
    for variant in "ABCD":
        subprocess.run([
            args.blender, "--background", "--factory-startup", "--python-exit-code", "1",
            "-t", "10", "-P", HERE / "study.py", "--", variant, "1920",
            "seated,detail,bridge,port,starboard", "16"
        ], check=True)
    subprocess.run([sys.executable, "-B", HERE / "plates.py", "final"], check=True)

if __name__ == "__main__":
    render()
