"""Export the current Lumen district to a new local Pixie development bundle.

Uses the installed SDK and tools selected by the Release preset. The optional
workshop can supply validated lower-detail actors for a second standalone copy.
Neither build contains developer captures or the source workshop.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import shutil
import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
MANIFEST = "pixie-test-build.json"
REQUIRED_NOTICES = frozenset({"LICENSE", "fonts/inter-license.txt", "third_party/nlohmann-json/LICENSE.MIT"})


def cache(build: Path) -> dict[str, Path]:
    result = {}
    sdk_paths = {}
    configuration = None
    for line in (build / "CMakeCache.txt").read_text(encoding="utf-8").splitlines():
        if line.startswith(("#", "//")) or "=" not in line:
            continue
        key, value = line.split("=", 1)
        key = key.split(":", 1)[0]
        if key == "CMAKE_BUILD_TYPE":
            configuration = value
        elif key in ("LUMEN_RESOLVED_SDK_ROOT", "PIXIE_SDK_ROOT") and value:
            sdk_paths[key] = value
        elif key in ("CMAKE_HOME_DIRECTORY", "CMAKE_COMMAND", "CMAKE_MAKE_PROGRAM",
                     "CMAKE_TOOLCHAIN_FILE") and value:
            result[key] = Path(value).resolve(strict=True)
    if configuration != "Release" or result.get("CMAKE_HOME_DIRECTORY") != ROOT:
        raise ValueError("Use a Release cache configured in this checkout")
    # Older builds record the input path only when the SDK was selected explicitly.
    selected = sdk_paths.get("LUMEN_RESOLVED_SDK_ROOT") or sdk_paths.get("PIXIE_SDK_ROOT")
    if not selected or not Path(selected).is_absolute() or not (Path(selected) / "sdk.json").is_file():
        raise ValueError("Missing resolved Pixie SDK. Run cmake --preset lumen again before exporting.")
    result["PIXIE_SDK_ROOT"] = Path(selected).resolve(strict=True)
    return result


def inputs(build: Path) -> set[Path]:
    declaration = build / "pixie-export/Release/Lumen.json"
    product = json.loads(declaration.read_bytes())
    if not product.get("development") or not product.get("dev_channel"):
        raise ValueError("Expected a private development product")
    paths = {"CMakeLists.txt", "Lumen.pixie", ".pixie-code/sdk.json",
             "assets/crew_district/bake.cpp", *product["assets"]}
    for folder in ("src", "tests", "third_party", "cmake", "scenes", "models"):
        for p in (ROOT / folder).rglob("*"):
            if p.suffix.lower() in {".cpp", ".hpp", ".h", ".cmake", ".scene", ".glb", ".json", ".png"}:
                paths.add(p.relative_to(ROOT).as_posix())
    resolved = set()
    for name in paths:
        path = (ROOT / name).resolve(strict=True)
        if not path.is_relative_to(ROOT) or not path.is_file() or path.relative_to(ROOT).as_posix() != name:
            raise ValueError(f"Expected a regular project file at {name}")
        resolved.add(path)
    return resolved


def validate(bundle: Path) -> None:
    doc = json.loads((bundle / MANIFEST).read_bytes())
    if (doc["format"], doc["distributionClass"], doc["player"], doc["profile"]) != (
            "pixie-test-build", "local-private", "Lumen.exe", "local-development"):
        raise ValueError("Expected a local Lumen development package")
    files = {p.relative_to(bundle).as_posix(): p for p in bundle.rglob("*") if p.is_file()}
    members = {entry["path"] for entry in doc["files"]}
    if len(members) != len(doc["files"]) or set(files) != members | {MANIFEST}:
        raise ValueError("Package manifest does not match contents")
    missing_notices = REQUIRED_NOTICES - members
    if missing_notices:
        raise ValueError(f"Missing license notices {sorted(missing_notices)}")
    required = {"Lumen.exe", "Lumen.pixie", "scenes/main.scene", "pixie.dll",
                "models/crew/bridge.glb", "models/crew/duty.glb", "models/crew/duty-iris.glb",
                "models/crew/district-collision.glb", "models/crew/panorama.png"}
    missing = required - members
    if missing:
        raise ValueError(f"Missing district inputs {sorted(missing)}")
    total = 0
    for entry in doc["files"]:
        item = files[entry["path"]]
        with item.open("rb") as f:
            digest = hashlib.file_digest(f, "sha256").hexdigest()
        if digest != entry["sha256"] or item.stat().st_size != entry["size"]:
            raise ValueError(f"Unexpected contents at {item}")
        total += entry["size"]
    print(f"Verified {len(members)} files, {total/2**20:.1f} MiB in {bundle}", flush=True)


def export(args: argparse.Namespace) -> None:
    build = args.build.resolve(strict=True)
    tools = cache(build)
    toolchain = tools["CMAKE_TOOLCHAIN_FILE"]
    cmake = tools["CMAKE_COMMAND"]
    sdk = tools["PIXIE_SDK_ROOT"]
    exporter = (args.exporter or toolchain.parents[2] / "tools/test-build/export_test_build.py").resolve(strict=True)
    base = args.output.resolve()
    destinations = [base]
    if args.play is not None:
        destinations.append(args.play.resolve())
    for target in destinations:
        if target.exists() or not target.is_relative_to(ROOT / "build"):
            raise ValueError("Choose new names under the checkout's ignored build directory")
        if any(target.is_relative_to(parent) for parent in destinations if parent != target):
            raise ValueError("Packages must be siblings or separate trees")
    if len(set(destinations)) != len(destinations):
        raise ValueError("Choose two different package names")
    if args.workshop:
        workshop = args.workshop.resolve(strict=True)
        stage = (workshop / "stage.py").resolve(strict=True)
        variants = (workshop / "release/play").resolve(strict=True)
    env = dict(os.environ)
    env["CMAKE_BUILD_PARALLEL_LEVEL"] = str(args.jobs)
    env["PATH"] = os.pathsep.join((str(cmake.parent), str(tools["CMAKE_MAKE_PROGRAM"].parent), env["PATH"]))
    env["PIXIE_SDK_ROOT"] = str(sdk)

    # The SDK requires a new output outside its input. A bounded snapshot
    # isolates the build from authoring data and avoids copying build/ into itself.
    with TemporaryDirectory(dir=build, prefix="deck-") as temp:
        snapshot = Path(temp)
        for source in sorted(inputs(build)):
            dest = snapshot / source.relative_to(ROOT)
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(source, dest)
        subprocess.run([sys.executable, "-B", exporter, "--sdk", sdk, "--cmake", cmake,
                        "--toolchain", toolchain, snapshot, base], check=True, env=env)
    validate(base)
    if args.play:
        plan = [sys.executable, "-B", stage, "--base", base, "--variants", variants]
        for mode in ("--output", "--verify"):
            subprocess.run([*plan, mode, destinations[1]], check=True, env=env)
        validate(destinations[1])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", type=Path, default=ROOT / "build/lumen")
    parser.add_argument("--exporter", type=Path, help="Pixie export_test_build.py")
    parser.add_argument("--jobs", type=int, default=5)
    parser.add_argument("--workshop", type=Path, help="Local IRIS optimization directory")
    parser.add_argument("--play", type=Path, help="New directory for the optimized package")
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument("--output", type=Path, help="New directory for the original-detail package")
    group.add_argument("--verify", type=Path, help="Verify one existing package without a build")
    options = parser.parse_args()
    if bool(options.workshop) != bool(options.play) or (options.verify and options.play):
        parser.error("Use --play together with --workshop and --output")
    if options.jobs < 1:
        parser.error("--jobs must be positive")
    if options.verify:
        validate(options.verify.resolve(strict=True))
    else:
        export(options)
