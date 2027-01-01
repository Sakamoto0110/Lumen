"""Wall-clock measurements in a hidden native player, away from capture frames."""
import argparse
import json
import statistics
from pathlib import Path
import time

from crew_tour import HABITAT_KEY, QA, ROOT, Session, lift_to


def measure(s, spans, duration):
    # Running stats count completed presentations, not simulation ticks.
    def mark():
        state = s.call("stats")
        stamp = time.perf_counter()
        assert not state["value"]["paused"]
        return stamp, state["frame"], state["value"]["steps"]

    def between(a, b):
        dt, n, updates = [y-x for x, y in zip(a, b)]
        return {"fps": round(n / dt, 2), "ups": round(updates / dt, 2),
                "ms": round(1000 * dt / n, 3), "seconds": dt, "frames": n}

    measurements = [mark()]
    for _ in range(spans):
        time.sleep(duration)
        measurements.append(mark())
    return {**between(measurements[0], measurements[-1]),
            "windows": [between(a, b) for a, b in zip(measurements, measurements[1:])]}


def benchmark(s, cfg):
    w, h = map(int, cfg.size.split("x"))
    s.resize(w,h)
    graphics = s.state()["graphics"]
    print("Measured framebuffer",graphics,flush=True)
    if (graphics["internal"] != [w, h] or graphics["output"] != [w, h] or
            graphics["scale"] != 100 or graphics["samples"] != cfg.msaa or graphics["smaa"] != 4):
        raise RuntimeError(graphics)
    report = {"graphics": graphics, "samples": []}

    def record(name, action=None, *, vsync=None, photo=True):
        s.step(27)
        if photo:
            s.photo(name)
        expected = graphics if vsync is None else dict(graphics, vsync=vsync)
        if s.state()["graphics"] != expected:
            raise RuntimeError(f"Unexpected graphics settings before {name}")
        # Seek from the last paused frame. Re-reading a whole tour between
        # passes stalls the player for increasingly long periods.
        trace_file = s.trace / "frames.jsonl"
        offset = trace_file.stat().st_size
        s.call("resume")
        time.sleep(cfg.warmup)
        if action:
            s.key(action, True)
        start = s.state()["frame"]
        samples = measure(s, 3, cfg.span)
        s.call("pause")
        if action:
            s.key(action, False)
        s.step(2)
        state = s.state()
        if state["graphics"] != expected:
            raise RuntimeError(f"Unexpected graphics settings after {name}")
        row = dict(name=name, **samples, room=state["room"], lens=state["lens"],
                   bridge=state["bridgeVisible"], outfit=state["uniform"],
                   water=round(state["habitat"]["volume"], 1),
                   responder=state["responder"]["state"])
        if vsync is not None:
            row.update(vsync=vsync, startFrame=start, endFrame=state["frame"]-1,
                       feet=state["feet"], yaw=state["viewYaw"], pitch=state["viewPitch"],
                       player=state["playerId"], npcs=state["bridgeBystanders"])
        if "work" in state:
            # Trace command submission separately from GPU time. Include waits
            # for the worker pass in actorMs, never add parallel worker times.
            work, times, draws = [], [], []
            with trace_file.open("rb") as source:
                source.seek(offset)
                for line in source:
                    try:
                        trace = json.loads(line)
                    except ValueError:
                        continue
                    if start < trace["frame"] < state["frame"] - 1:
                        if vsync is not None and trace["graphics"] != expected:
                            raise RuntimeError(f"Settings changed during {name}")
                        work.append(trace["work"])
                        if "renderMs" in trace:
                            times.append(trace["renderMs"])
                            draws.append(trace["panorama"]["windowFrames"])
            if work:
                avg = lambda xs: round(statistics.fmean(xs), 3)
                row["work"] = {key: avg(v[key] for v in work) for key in ("actorMs", "overlayMs")}
                row["work"]["actors"] = [
                    {key: avg(v["actors"][i][key] for v in work) for key in actor}
                    for i, actor in enumerate(work[0]["actors"])]
            if len(times) > 3:
                # Time between consecutive render callbacks, excluding setup, capture and pause.
                gaps = [b-a for a,b in zip(times, times[1:])]
                cuts = statistics.quantiles(gaps,n=100,method="inclusive")
                row["renderIntervals"] = {
                    "frames": len(gaps), "p50ms": round(cuts[49],3), "p95ms": round(cuts[94],3),
                    "p99ms": round(cuts[98],3), "worstMs": round(max(gaps),3),
                    "over16ms7": sum(g > 1000/60 for g in gaps),
                    "windowHz": round((draws[-1]-draws[0])*1000/(times[-1]-times[0]),2)}
        report["samples"].append(row)
        print(name, "vsync", expected.get("vsync"), row["fps"], "fps", row["ups"], "ups",
              [p["fps"] for p in samples["windows"]], flush=True)
        (s.output / "bench.json").write_text(json.dumps(report, indent=2), encoding="utf-8")

    def compare(name, first):
        if cfg.compare_vsync and name not in cfg.compare_vsync:
            return
        # Counterbalance warm-up and clock drift in the same view. Set every
        # interval through Esc and Apply, then compare the driver's readback.
        reference = None
        for i, enabled in enumerate((first, not first, not first, first)):
            s.tap(256)  # Escape
            s.tap(265)  # Up from SMAA to VSync
            s.tap(269 if enabled else 268)  # End / Home
            s.tap(257)  # Apply
            if s.state()["graphics"] != dict(graphics, menu=True, vsync=enabled):
                raise RuntimeError(f"VSync did not apply in {name}")
            s.tap(256)
            record(name, vsync=enabled, photo=i == 0)
            row = report["samples"][-1]
            view = [row[key] for key in ("room", "feet", "yaw", "pitch", "player", "npcs", "outfit", "bridge")]
            if reference is not None and view != reference:
                raise RuntimeError(f"Scene changed during {name}")
            reference = view

    def wall():
        s.to(6.7, 0)
        s.look(-90, 3)
        s.tap(HABITAT_KEY)
        s.tap("2")
        s.step(109)
        s.tap(256)
        record("commons")
        s.tap(HABITAT_KEY)
        s.tap("7")
        s.step(59)
        s.tap(256)
        record("exterior-wall")
        s.look(90, 3)
        record("exterior-unseen")
        s.tap(HABITAT_KEY)
        s.tap("7")
        s.step(59)
        s.tap(256)
        s.look(-90, 3)
        record("landscape-restored")
        assert not s.state()["panorama"]["live"]

    s.tap(291)
    if cfg.compare_vsync is not None:
        if graphics.get("vsync") is not True:
            raise RuntimeError("The player's default interval should be On")
        s.look(-90, -10)
        compare("bridge", False)
        if cfg.compare_vsync == ["bridge"]:
            return
        s.to(13.62, 8.42)
        s.to(5.52, 8.42)
        s.to(5.52, 9.40)
        s.look(180, -8)
        compare("mirror", True)
        s.to(5.52, 8.42)
        s.to(13.62, 8.42)
        s.to(13.7, 0)
        s.to(19.75, 0)
        compare("concourse", False)
        s.to(33.35, 0)
        s.look(90, 4)
        compare("engineering", True)
        return
    if cfg.wall_only:
        s.to(21, 0)
        lift_to(s, "1", "zero")
        wall()
        return
    s.look(-90, -10)
    record("bridge")
    s.tap(295)
    record("blazer")
    s.tap(295)
    s.to(13.62, 8.42)
    s.to(5.52, 8.42)
    s.to(5.52, 9.40)
    s.look(180, -8)
    record("mirror")
    if cfg.bridge_only:
        s.look(-90, -3)
        record("gallery")
        s.look(87, -4)
        record("return")
        return
    s.to(5.52, 8.42)
    s.to(13.62, 8.42)
    s.to(13.7, 0)
    s.to(19.75, 0)
    record("concourse")
    s.to(33.35, 0)
    s.look(90, 4)
    record("engineering")
    s.tap("Q")
    assert s.state()["terminal"] == "Desk"
    record("desk")
    s.tap("Q")
    s.to(21, 0)
    lift_to(s, "3", "nine")
    s.to(10.74, 0)
    s.to(10.74, 5.18)
    s.look(177, 3)
    record("greenhouse")
    s.to(10.74, 0)
    lift_to(s, "1", "zero")
    wall()
    s.to(24, 0)
    s.to(24, -6.63)
    s.look(146, -21)
    record("cabin")
    s.tap(HABITAT_KEY)
    s.tap("F")
    s.step(24)
    s.tap("F")
    s.step(176)
    s.tap("F")
    s.tap(256)
    record("wade")
    s.tap(HABITAT_KEY)
    # Same confirmed exercise. F resumes the inlet immediately.
    s.tap("F")
    assert s.state()["habitat"]["filling"]
    s.step(879)
    s.tap(256)
    s.look(180, -6)
    assert s.state()["habitat"]["swim"] > .93
    record("swim")
    s.key(341, True)
    s.step(102)
    s.look(145, 7)
    record("dive")
    s.key(341, False)
    s.tap(HABITAT_KEY)
    s.tap("R")
    s.step(475)
    s.tap(256)
    s.to(24, 0)
    s.to(21, 0)
    s.look(-90, -10)
    s.tap(HABITAT_KEY)
    s.tap("2")
    s.tap("H")
    s.tap("K")
    s.tap("F")
    s.step(22)
    s.tap("F")
    s.step(1205)
    assert s.state()["habitat"]["head"] > 36
    s.tap("3")
    s.select_lens(8)
    s.tap(291)
    record("dry-drill")
    record("release", "O")
    assert s.state()["responder"]["drift"] > 2.
    record("flow")
    s.tap("2")
    s.tap("R")
    s.step(470)
    assert not s.state()["habitat"]["drill"]


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--player", type=Path, default=ROOT/"bin/Release/Lumen.exe")
    parser.add_argument("--source", type=Path, default=ROOT)
    parser.add_argument("--tag", required=True)
    parser.add_argument("--size", default="2560x1080")
    parser.add_argument("--msaa", type=int, default=16)
    route = parser.add_mutually_exclusive_group()
    route.add_argument("--bridge-only", action="store_true")
    route.add_argument("--wall-only", action="store_true")
    route.add_argument("--compare-vsync", nargs="*", metavar="VIEW",
                       choices=["bridge", "mirror", "concourse", "engineering"],
                       help="Compare Off/On via the menu in all views or only the named views")
    parser.add_argument("--span", type=float, default=1.4)
    parser.add_argument("--warmup", type=float, default=1.5)
    options = parser.parse_args()
    session = Session(options.player, options.source, QA / options.tag, "1600x900",
                      launch_vsync=None if options.compare_vsync is not None else "off")
    try:
        benchmark(session, options)
    finally:
        session.close()
