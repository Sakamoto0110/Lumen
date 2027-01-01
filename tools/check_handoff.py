"""Compare Lumen development inputs and an optional Release asset list with HEAD.

Run before publication on the source checkout. A new checkout cannot discover
a file that was never committed if a CMake glob also omits it. Pass the source
checkout's generated product declaration to check the same assets elsewhere.
"""
import argparse
import json
from pathlib import Path, PureWindowsPath
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
TREES = ("src/", "tests/", "third_party/", "cmake/", "models/", "scenes/",
         "fonts/", "assets/crew_district/", "docs/", "tools/")
# Include the inputs to the first walkthrough even if conditional targets or
# globs disappear at configure time. Keep private workshops out of this set.
REQUIRED = {
    ".gitattributes", ".gitignore", ".pixie-code/sdk.json", "AGENTS.md", "LICENSE", "README.md", "ROADMAP.md",
    ".governance/tracking/TODO.md", ".governance/tracking/GUIDE.md", ".governance/tracking/checkdocs.json",
    "CMakeLists.txt", "CMakePresets.json", "Lumen.pixie", "scenes/main.scene",
    "docs/HANDOFF.md", "tools/crew_export.py", "tools/check_handoff.py",
    "src/TitanCdcBindings.hpp", "src/BridgeWatch.cpp", "src/BridgeGlass.generated.hpp",
    "tests/BridgeWatchTests.cpp", "models/cdc-room-collision.glb", "models/crew/bridge.glb",
    "models/crew/district-collision.glb", "models/cdc-console-v2.glb",
    "models/cdc-console-v2-chair.glb", "models/crew/duty.glb", "models/crew/duty-iris.glb",
    "assets/cdc_console_v2/cdc-console-v2.glb", "assets/cdc_console_v2/cdc-console-v2-chair.glb",
    "assets/crew_district/bridge_console.py", "assets/crew_district/bridge_glass.py",
    "assets/crew_district/Bridge.md", "assets/crew_district/README.md",
    "assets/npcs/violeta-api/gameplay.glb", "assets/npcs/violeta-api/gameplay.json",
    "assets/npcs/NPC-2.8-20261229/Depth-Long/Iris-long.glb",
    "assets/npcs/iris-gameplay/reference/Iris-depth.reference.json",
    "tests/RuntimeAssets.cmake", "tests/runtime-assets.json", "docs/PROJECTS.md",
    "gdd/doc_rules.md", "gdd/Autoria/gdd_wip.md", "gdd/Autoria/Intermediates/gdd.md",
    "gdd/WorldDocs/Titan Class Design.md", "gdd/WorldDocs/Base do Mundo.md",
    "gdd/WorldDocs/Ship Simulation.md",
    "gdd/Autoria/Intermediates/blueprints/atual/titan-deck-plans.svg",
    "gdd/Autoria/Intermediates/blueprints/atual/titan-decks.svg",
}


def names(*args):
    data = subprocess.check_output(["git", "--no-optional-locks", *args], cwd=ROOT)
    return set(data.decode("utf-8").split("\0")) - {""}


def assets(product):
    doc = json.loads(product.read_bytes())
    items = doc.get("assets") if isinstance(doc, dict) else None
    if not isinstance(items, list) or not items or not all(isinstance(s, str) for s in items):
        raise ValueError("Expected a Lumen product declaration with an assets list")
    for name in items:
        if (not name or "\\" in name or ":" in name or PureWindowsPath(name).anchor
                or any(part in ("", ".", "..") for part in name.split("/"))):
            raise ValueError(f"Expected a project-relative asset path, got {name!r}")
    if len(items) != len(set(items)):
        raise ValueError("Duplicate asset in the product declaration")
    return set(items)


def problem(name):
    path = ROOT / name
    if not path.is_file() or not path.resolve().is_relative_to(ROOT):
        return "missing or external"
    with path.open("rb") as stream:
        prefix = stream.read(80)
    if prefix.startswith(b"version https://git-lfs.github.com/spec/v1"):
        return "LFS pointer"
    if not prefix:
        return "empty"
    return ""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--product", type=Path, help="pixie-export/Release/Lumen.json")
    parser.add_argument("--reference", type=Path, help="Original machine's product for comparison")
    parser.add_argument("--list", action="store_true", help="Show every affected path")
    args = parser.parse_args()
    if args.reference and not args.product:
        parser.error("--reference requires --product")
    declared = assets(args.product) if args.product else set()
    original = assets(args.reference) if args.reference else declared
    omitted, added = original - declared, declared - original
    head = names("ls-tree", "-rz", "--name-only", "HEAD")
    index = names("ls-files", "-z", "--cached")
    other = names("ls-files", "-z", "--others", "--exclude-standard", "--", *TREES)
    # Include both staged and unstaged edits, even when they cancel each other.
    changes = names("status", "--porcelain=v1", "-z", "--no-renames", "--untracked-files=no")
    dirty = {entry[3:] for entry in changes}
    files = REQUIRED | declared | original | other | {p for p in head | index if p.startswith(TREES)}
    problems = {}
    for name in sorted(files):
        issue = problem(name)
        if name not in head:
            reason = "new in index" if name in index else "outside Git"
        elif name not in index:
            reason = "removed from index"
        elif name in dirty:
            reason = "changed"
        else:
            reason = ""
        delta = ""
        if name in omitted:
            delta = "omitted from new export"
        elif name in added:
            delta = "added to new export"
        if issue or reason or delta:
            problems.setdefault(", ".join(filter(None, (issue, reason, delta))), []).append(name)
    if declared:
        print(f"Release assets: {len(declared)} declared, {len(declared - head)} absent from HEAD, "
              f"{len(declared - index)} outside the index, {len(declared & head & dirty)} changed")
    else:
        print("Source check only. Supply --product to include the Release asset list.")
    if args.reference:
        print(f"Asset comparison: {len(omitted)} omitted, {len(added)} added")
    count = sum(map(len, problems.values()))
    print(f"Development inputs: {len(files)} checked, {count} need review")
    for reason, paths in sorted(problems.items()):
        print(f"{reason} ({len(paths)})")
        examples = sorted(paths, key=lambda p: p not in declared)
        for name in examples if args.list else examples[:4]:
            print("  " + ("[Release] " if name in declared else "") + name)
        if not args.list and len(paths) > 4:
            print(f"  ... {len(paths) - 4} more (use --list)")
    return int(bool(problems))


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, subprocess.CalledProcessError) as exc:
        print(f"Handoff check failed: {exc}", file=sys.stderr)
        sys.exit(2)
