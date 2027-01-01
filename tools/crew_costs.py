"""Compare player views and isolated frame costs in a private Lumen build."""
import argparse
import json
import statistics
import time
from pathlib import Path

from crew_benchmark import measure
from crew_tour import HABITAT_KEY, QA, ROOT, Session, lift_to


def configure(s, msaa, smaa, speed=1, run=False):
    g=s.state()["graphics"]
    s.tap(256)
    s.tap(268)  # Home
    for _ in range(smaa):
        s.tap(262)
    s.tap(264)
    s.tap(268)
    for _ in range(g["sampleCounts"].index(msaa)):
        s.tap(262)
    if speed != 1:
        s.tap(258)
        if run:
            s.tap(264)
        s.tap(268)
        for _ in range(round((speed-.5)*4)):
            s.tap(262)
    s.tap(257)
    s.step(6)
    s.tap(256)
    s.step(10)
    current=s.state()
    expected=dict(g,samples=msaa,smaa=smaa)
    if current["graphics"] != expected or current.get("pace",{}).get("run" if run else "walk",1) != speed:
        raise RuntimeError(("Failed to apply controls",current["graphics"],current.get("pace")))
    return expected


def select_probe(s, mode):
    initial=s.state()["probe"]["mode"]
    while True:
        if s.state()["probe"]["mode"] == mode:
            return
        s.tap(261)  # Delete cycles the development probe, never a normal player.
        if s.state()["probe"]["mode"]==initial:
            break
    raise RuntimeError(f"Missing frame probe mode {mode}")


def probe_metrics(result, rows):
    samples = [r["probe"] for r in rows]
    start, end = samples[0], samples[-1]
    ticks = end["flowTicks"]-start["flowTicks"]
    solves = end["solves"]-start["solves"]
    if ticks < 1 or any(s["mode"] != result["mode"] for s in samples):
        raise RuntimeError("No fixed steps or wrong probe mode")
    if (solves > 0) != (result["water"] > 0):
        raise RuntimeError("Unexpected fluid solver activity")
    avg = lambda xs: round(statistics.fmean(xs), 5)
    gpu = [r["streamMs"] for r in samples if r["streamMs"]]
    if not gpu:
        raise RuntimeError("No asynchronous GL timestamps")
    counters = {k:avg(s[k] for s in samples)
                for k in ("waterDrawn","panels","refreshes","feeds","feedPlacements")}
    for key in ("benchTriangles", "benchDraws", "benchCulled", "residentModels", "addedModels", "feedCulled"):
        if key in start:
            counters[key]=avg(s[key] for s in samples)
    expected = result["water"] > 0 and result["eye"][1] < -3.5 and result["mode"] != "no-water"
    if counters["waterDrawn"] != float(expected):
        raise RuntimeError("Surface submission disagrees with the test")
    result["probe"] = dict(counters, solves=solves, ticks=ticks, flowMs=(end["flowMs"]-start["flowMs"])/ticks,
                           scopes=start["visible"], stableScopes=all(s["visible"] == start["visible"] for s in samples),
                           streamMs={k:avg(s[k] for s in gpu) for k in gpu[0]}, gpuSamples=len(gpu))


def run_diagnostics(s, cfg, record):
    if cfg.case == "quality":
        for first in (False, True):
            for i, (msaa,smaa) in enumerate(((16,4),(16,0),(8,4),(4,4),(1,4),(1,0),(16,4))):
                configure(s,msaa,smaa)
                cfg.samples=msaa
                cfg.smaa=smaa
                record(f"{cfg.where}-ms{msaa}-sm{smaa}",first,run=2 if i==6 else 1)
        return
    if cfg.case == "framing":
        for stage in ("dry", "wet"):
            if stage == "wet":
                fill(s)
            for i,eye in enumerate((False, True, True, False)):
                modes = ("normal","no-actors") if i<2 else ("no-actors","normal")
                for mode in modes:
                    record(stage,eye,mode,1+i//2)
        return
    if cfg.case in ("surface", "swim"):
        fill(s, ticks=840 if cfg.case == "swim" else 172)
        for eye in (False, True):
            for i, mode in enumerate(("normal","no-water","no-water","normal")):
                record(cfg.case, eye, mode, 1+i//2)
        return
    modes = ["normal","no-screens","no-console","no-npcs","no-actors","no-mirror","local-only"]
    if cfg.case == "feeds":
        modes = ["normal", "raw-feeds"]
    if cfg.case == "panels":
        modes = ["normal","no-primary","no-bench","no-console","no-screens"]
    if cfg.case == "corridor":
        modes = ["normal", "no-actors","local-only"]
    for run in (1,2):
        for eye in ((False, True) if run==1 else (True, False)):
            for mode in (modes if run==1 else reversed(modes)):
                record(cfg.case,eye,mode,run)


def perspective(s, eye):
    if s.state()["firstPerson"] != eye:
        s.tap("X")
        s.step(48)
    current = s.state()
    if current["firstPerson"] != eye or abs(current["firstPersonWeight"] - int(eye)) > .005:
        raise RuntimeError("Camera transition did not settle")


def fill(s, all_rooms=False, ticks=172):
    s.tap(HABITAT_KEY)  # Habitat terminal, F7.
    if all_rooms:
        s.tap("2")
        s.tap("I")
    if s.state()["habitat"]["inlet"] != (4 if all_rooms else 3):
        raise RuntimeError("Unexpected inlet")
    s.tap("F")
    s.step(23)
    s.tap("F")
    if not s.state()["habitat"]["filling"]:
        raise RuntimeError("Inlet not armed")
    s.step(ticks)
    if s.state()["habitat"]["filling"]:
        s.tap("F")
    s.tap(256)
    s.step(90)
    water = s.state()["habitat"]
    if water["volume"] < 1 or water["filling"]:
        raise RuntimeError(water)
    print("Wet", round(water["volume"], 2), water["levels"], flush=True)


def drain(s):
    s.tap(HABITAT_KEY)
    s.tap("R")
    s.tap(256)
    for _ in range(10):
        if not s.state()["habitat"]["drill"]:
            return
        s.step(80)
    raise RuntimeError("No dry baseline after recovery")


def read_window(path, offset, start, end, expected):
    rows = []
    with path.open("rb") as source:
        source.seek(offset)
        for line in source:
            try:
                r = json.loads(line)
            except ValueError:
                continue
            if start < r["frame"] < end:
                if r["graphics"] != expected or r["terminal"] != "Closed":
                    raise RuntimeError(("Changed graphics or active menu", r["graphics"], r["terminal"]))
                rows.append(r)
    if len(rows) < 5:
        raise RuntimeError("Incomplete render trace")
    return rows


def sample(s, cfg, stage, first, mode, run, photograph):
    perspective(s, first)
    if "probe" in s.state():
        select_probe(s, mode)
    elif mode != "normal":
        raise RuntimeError("No diagnostic counters in this build")
    s.step(8)
    name = f"{stage}-{'1p' if first else '3p'}-{mode}"
    if photograph:
        s.photo(name)
    base = s.state()
    g = base["graphics"]
    if (g["vsync"] is not False or g["menu"] or g["rejected"] or
            g["scale"] != 100 or g["smaa"] != cfg.smaa or g["samples"] != cfg.samples or
            g["output"] != [2560,1080] or g["internal"] != g["output"]):
        raise RuntimeError(g)
    path = s.trace / "frames.jsonl"
    offset = path.stat().st_size
    s.call("resume")
    time.sleep(cfg.warmup)
    start = s.state()["frame"]
    result = measure(s, 3, cfg.span)
    s.call("pause")
    end = s.state()["frame"]
    s.step(2)
    rows = read_window(path, offset, start, end, g)
    gaps = [b["renderMs"]-a["renderMs"] for a,b in zip(rows,rows[1:])]
    if abs(len(gaps)-result["frames"]) > 8:
        raise RuntimeError("Frame counters disagree")
    cuts = statistics.quantiles(gaps, n=100, method="inclusive")
    avg = lambda xs: round(statistics.fmean(xs), 4)
    if any(r["firstPerson"] != first or r["lens"] != -1 or r["observer"] or not r["active"]
           or r["room"] != base["room"] or r["habitat"]["filling"] or r["habitat"]["pumping"]
           or abs(r["habitat"]["volume"]-base["habitat"]["volume"]) > .01 for r in rows):
        raise RuntimeError("Unstable view or fluid inventory")
    work = {k: avg(r["work"][k] for r in rows) for k in ("actorMs","overlayMs")}
    work["triangles"] = [avg(r["work"]["actors"][i]["triangles"] for r in rows) for i in range(3)]
    result.update(name=name, stage=stage, mode=mode, player=base["playerId"], first=first, run=run,
                  room=base["room"], eye=base["cameraEye"], feet=base["feet"], yaw=base["viewYaw"],
                  pitch=base["viewPitch"], responder=base["responder"]["state"], graphics=g,
                  water=round(base["habitat"]["volume"],3), levels=base["habitat"]["levels"],
                  startFrame=start, endFrame=end, work=work,
                  p50=round(cuts[49],3), p95=round(cuts[94],3), p99=round(cuts[98],3),
                  worst=round(max(gaps),3), slow=sum(t>1000/60 for t in gaps), gaps=len(gaps),
                  windowRenders=rows[-1]["panorama"]["windowFrames"]-rows[0]["panorama"]["windowFrames"])
    if "probe" in rows[0]:
        probe_metrics(result, rows)
    print(f"{run} {name}  {result['fps']:.1f} FPS  {result['ups']:.1f} UPS  {result['ms']:.2f} ms  p95 {result['p95']:.2f}  actors {work['actorMs']:.2f}  overlay {work['overlayMs']:.2f}",flush=True)
    return result


def run_case(s, cfg):
    data = {"case":cfg.case, "span":cfg.span, "warmup":cfg.warmup, "samples":[]}
    captured = set()

    def record(stage, eye, mode="normal", run=1):
        key = (stage, eye, mode)
        photo = (key not in captured and mode in ("normal","no-water","no-console","no-actors")
                 and (cfg.case!="quality" or (not eye and cfg.smaa==4 and cfg.samples in (16,4))))
        row = sample(s, cfg, stage, eye, mode, run, photo)
        captured.add(key)
        data["samples"].append(row)
        (s.output/"bench.json").write_text(json.dumps(data, indent=2), encoding="utf-8")

    s.resize(2560,1080)
    if cfg.case != "quality" and cfg.samples != s.state()["graphics"]["samples"]:
        configure(s, cfg.samples, cfg.smaa)
    s.tap(291)
    s.look(-90,-10)
    location = cfg.where if cfg.case == "quality" else cfg.case
    if location in ("engineering","concourse","corridor"):
        s.to(19.75,0)
        s.look(90,-7)
        if location == "engineering":
            s.to(33.35,0)
            s.look(90,4)
    elif location=="mirror":
        s.to(13.62,8.42)
        s.to(5.52,8.42)
        s.to(5.52,9.40)
        s.look(180,-8)
    elif location in ("cabin","swim","surface","framing"):
        s.to(21,0)
        lift_to(s,"1","lower")
        s.to(24,0)
        s.to(24,-6.63)
        s.look(146,-21)
        s.step(85)
    s.call("resume")
    time.sleep(cfg.preheat)
    s.call("pause")
    s.step(3)
    if cfg.probe and "probe" not in s.state():
        raise RuntimeError("Use the local development player for a probe session")
    if cfg.case in ("bridge","engineering","concourse","cabin"):
        for eye in (False, True):
            record("dry",eye)
        fill(s, cfg.all_rooms)
        for eye in (True, False):
            record("wet",eye)
        for eye in (False, True):
            record("wet",eye,run=2)
        drain(s)
        for eye in (True, False):
            record("dry",eye,run=2)
    else:
        run_diagnostics(s, cfg, record)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--player", type=Path, default=ROOT/"bin/Release/Lumen.exe")
    p.add_argument("--source", type=Path, default=ROOT)
    p.add_argument("--tag", required=True)
    p.add_argument("--case", required=True, choices=["bridge","engineering","concourse","cabin","surface","swim","corridor","console","framing","quality","panels","feeds"])
    p.add_argument("--where",choices=["bridge","mirror","concourse","engineering","cabin"],default="bridge",
                   help="Location for the graphics quality comparison")
    p.add_argument("--probe", action="store_true", help="Collect panel, visibility, solver and GL counters")
    p.add_argument("--all-rooms", action="store_true")
    p.add_argument("--samples", type=int, choices=(1,2,4,8,16,32), default=16,
                   help="MSAA sample count for fixed-quality cases")
    p.add_argument("--span", type=float, default=1.45)
    p.add_argument("--warmup", type=float, default=1.4)
    p.add_argument("--preheat", type=float, default=17)
    args = p.parse_args()
    args.smaa = 4
    args.probe = args.probe or args.case in ("console","corridor","surface","swim","framing","panels","feeds")
    session = Session(args.player, args.source, QA/args.tag,"1600x900",probe=args.probe)
    try:
        run_case(session,args)
    finally:
        session.close()
