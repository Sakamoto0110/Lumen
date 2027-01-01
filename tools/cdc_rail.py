"""Writes the rail contract of the V2 console (2026-12-26): where the chair runs, its stops, and the seat, eye and stand at each stop, in the
console's frame and in the room's. Read from the exported files themselves.

    python cdc_rail.py BENCH_INVENTORY.json CHAIR_INVENTORY.json ROOM.glb OUTPUT.json
"""
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from cdc_bindings import markers, turn, unit      # noqa: E402  (cdc_bindings runs main() only with arguments for it)


def main(bench_inv, chair_inv, room_glb, output):
    bench = {i["id"]: i for i in json.loads(Path(bench_inv).read_text(encoding="utf-8"))["items"]}
    chair = {i["id"]: i for i in json.loads(Path(chair_inv).read_text(encoding="utf-8"))["items"]}
    anchor = markers(room_glb)["cdc_console_anchor"]; a_pos, a_rot = anchor[0], unit(anchor[1])
    room = lambda p: [round(x + y, 4) for x, y in zip(a_pos, turn(a_rot, p))]
    root = bench["cdc_console_v2"]["extras"]; axis = root["rail_axis"]
    stops = []
    for tag in ("left", "center", "right"):
        stop = bench["rail_stop_" + tag]; stand = bench["stand_point" + ("" if tag == "center" else "_" + tag)]
        attach = stop["position"]; at = lambda q: [round(attach[i] + q[i], 4) for i in range(3)]
        seat, eye = at(chair["seat_point"]["position"]), at(chair["seat_eye"]["position"])
        stops.append(dict(id="rail_stop_" + tag, offset_m=stop["extras"]["offset_m"], carriage_console=attach, carriage_room=room(attach), seat_point_room=room(seat), seat_eye_room=room(eye),
                          stand_point=stand["id"], stand_room=room(stand["position"])))
    doc = dict(note="V2 console rail, from the exported files. glTF axes, metres. The chair GLB's origin is where the carriage meets the rail; place it at carriage_room and move it along axis_room.",
               chair_file="models/cdc-console-v2-chair.glb", bench_file="models/cdc-console-v2.glb", axis_console=axis, axis_room=[round(v, 6) for v in turn(a_rot, axis)], limits_m=root["rail_limits_m"],
               chair_markers={k: chair[k]["position"] for k in ("seat_point", "seat_eye", "rail_attach")}, stops=stops,
               safe=dict(sit_and_stand="only at a stop: the stand point is behind the chair, on the ring, clear of the bench and of the chair's back",
                         routes="walk along the ring behind the chairs and the rail; the 0.6 m gaps beside the ends of the bench and in front of it are not routes"))
    Path(output).write_text(json.dumps(doc, indent=1), encoding="utf-8")
    print("RAIL stops", [s["offset_m"] for s in stops], "axis in the room", doc["axis_room"])


if __name__ == "__main__":
    main(*sys.argv[1:])
