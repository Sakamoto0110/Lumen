"""Time continuous on-foot travel, including door crossings and turns."""
import argparse
from bisect import bisect_right
import json
import math
import statistics
import time
from pathlib import Path

from crew_costs import configure, perspective
from crew_tour import QA, ROOT, Session, lift_to


def summarize(views, ticks):
    """Include real turns and hitches. Never mix setup or menu frames with play."""
    frames=[r["renderMs"] for r in views]
    gaps=[b-a for a,b in zip(frames,frames[1:])]
    if any(g<0 for g in gaps):
        raise RuntimeError("Capture clock moved backwards")

    def peak(start, stop):
        index=max(range(start,stop), key=gaps.__getitem__)
        r=views[index+1]
        probe=r.get("probe",{})
        return dict(ms=round(gaps[index],3),frame=r["frame"],view=r["room"],
                    xyz=[round(x,2) for x in r["feet"]],angle=round(math.degrees(r["viewYaw"]),1),
                    actorMs=round(r["work"]["actorMs"],3), overlayMs=round(r["work"]["overlayMs"],3),
                    panels=probe.get("panels"), placements=probe.get("feedPlacements"),
                    addedModels=probe.get("addedModels"), benchDraws=probe.get("benchDraws"))

    def window(start,stop):
        # Use elapsed time so a long hitch cannot move the midpoint by hundreds of ms.
        r=views[bisect_right(frames,frames[start]+250,start,stop)-1]
        return dict(fps=round((stop-start)*1000/(frames[stop]-frames[start]),2),
                    xyz=[round(x,2) for x in r["feet"]], angle=round(math.degrees(r["viewYaw"]),1),
                    tilt=round(math.degrees(r["viewPitch"]),1),view=r["room"],
                    frame=r["frame"], time=round((frames[start]+250-frames[0])*.001,3),
                    duration=round((frames[stop]-frames[start])*.001,4), peak=peak(start,stop),
                    motion=r["gait"], actorMs=round(statistics.fmean(v["work"]["actorMs"] for v in views[start:stop]),3),
                    overlayMs=round(statistics.fmean(v["work"]["overlayMs"] for v in views[start:stop]),3),
                    triangles=[int(a["triangles"]) for a in r["work"]["actors"]],
                    scopes=r.get("probe",{}).get("visible"), panels=r.get("probe",{}).get("panels"))
    bins=[]
    begin=0
    for i,t in enumerate(frames):
        if t-frames[begin]>=500:
            bins.append(window(begin,i))
            begin=i
    if not bins:
        raise RuntimeError("No half-second window")
    cuts=statistics.quantiles(gaps,n=100,method="inclusive")
    streak=longest=0
    for part in bins:
        streak=streak+1 if part["fps"]<60 else 0
        longest=max(longest,streak)
    worst=sorted(bins,key=lambda r:r["fps"])
    separated=[]
    for item in worst:
        if all(abs(item["time"]-prior["time"])>1.2 for prior in separated):
            separated.append(item)
        if len(separated)>=8:
            break
    return dict(fps=round(len(gaps)*1000/sum(gaps),2),ups=round(1000*ticks/sum(gaps),2),
                frames=len(gaps),duration=round(sum(gaps)*.001,3),p50=round(cuts[49],3),p95=round(cuts[94],3),
                p99=round(cuts[98],3),worstMs=round(max(gaps),3),over16ms7=sum(g>1000/60 for g in gaps),
                under60=sum(p["fps"]<60 for p in bins),under65=sum(p["fps"]<65 for p in bins),
                longestSlowBins=longest,peak=peak(0,len(gaps)),lowest=separated,bins=bins)


class Walk:
    def __init__(self, s, speed, run):
        self.s=s
        self.speed=speed*(4 if run else 1.6)
        self.run=run
        self.points=[]

    def turn(self, degrees, pitch=-7):
        s=self.s
        target=math.radians(degrees)
        desired=math.radians(pitch)
        for _ in range(3):
            v=s.state()
            yaw=math.remainder(target-v["viewYaw"],math.tau)
            delta=desired-v["viewPitch"]
            if max(abs(delta),abs(yaw))<.005:
                return
            n=max(2,round(abs(yaw)*8))
            start=time.perf_counter()
            for k in range(n):
                s.cursor[0]+=yaw/(n*.0025)
                s.cursor[1]-=delta/(n*.0025)
                s.call("cursor",x=s.cursor[0],y=s.cursor[1])
                time.sleep(max(0,start+.023*(k+1)-time.perf_counter()))
            time.sleep(.23)
        if abs(math.remainder(target-s.state()["viewYaw"],math.tau))>.05:
            raise RuntimeError("Failed to turn")

    def move(self,x,z):
        s=self.s
        for _ in range(4):
            feet=s.state()["feet"]
            dx,dz=x-feet[0],z-feet[2]
            distance=math.hypot(dx,dz)
            if distance<max(.14,self.speed*.04):
                break
            self.turn(math.degrees(math.atan2(dx,-dz)))
            if self.run:
                s.key(340,True)
            s.key("W",True)
            start=time.perf_counter()
            try:
                time.sleep(max(0,distance/self.speed-.22))
                while time.perf_counter()-start < distance/self.speed+1.25:
                    state=s.state()
                    at=state["feet"]
                    ahead=((x-at[0])*dx+(z-at[2])*dz)/distance
                    if ahead<=self.speed*.022:
                        break
                    time.sleep(.011)
            finally:
                s.key("W",False)
                if self.run:
                    s.key(340,False)
            time.sleep(.11)
        state=s.state()
        self.points.append({"target":[x,z],"actual":state["feet"],"frame":state["frame"]})
        print("Waypoint",x,z,[round(v,2) for v in state["feet"]],flush=True)
        if math.hypot(x-state["feet"][0],z-state["feet"][2])>max(.24,self.speed*.05):
            raise RuntimeError(f"Walk blocked on the way to {x} {z}")

    def bridge(self):
        self.turn(-90,-10)
        self.turn(-40,-6)
        self.turn(-135,-4)
        self.move(13.62,8.42)
        self.move(5.52,8.42)
        self.turn(-58,-5)
        self.move(5.52,9.40)
        self.turn(180,-8)
        self.turn(115,-6)
        self.move(5.52,8.42)
        self.move(13.62,8.42)
        self.turn(-120,-6)
        self.move(13.69,0)
        self.turn(-90,-10)
        self.move(17.98,0)
        self.turn(-90,-5)
        self.move(19.75,0)
        self.move(33.35,0)
        self.turn(90,4)
        self.turn(-90,-5)
        self.move(24,0)
        self.move(24,-5.16)
        self.turn(-45,-7)
        self.move(24,0)
        self.move(13.75,0)
        self.turn(-90,-10)

    def doorway(self):
        # Exercise both the first exposure of the bridge panels and warm revisits.
        self.move(17.98,0)
        for _ in range(4):
            self.turn(-90,-5)
            time.sleep(1.)
            self.turn(90,-5)
            time.sleep(.7)
        self.move(13.75,0)
        self.turn(-90,-10)

    def upper(self):
        self.move(30.06,0)
        self.move(39.89,0)
        self.turn(90,8)
        self.turn(109,12)
        for x,z in [(31.3,-5.91),(20.44,-6.21),(9.18,-6.44)]:
            self.move(x,0)
            self.move(x,z)
            self.turn(0,7)
            self.turn(36,-8)
            self.move(x,0)
        self.move(-.41,0)
        self.turn(-137,-8)
        self.move(10.74,0)
        self.move(10.74,5.82)
        self.turn(180,9)
        self.turn(131,2)
        self.turn(-132,3)
        self.move(10.74,0)
        self.move(21,0)

    def lower(self):
        self.move(24,0)
        self.move(24,-6.63)
        self.turn(146,-21)
        self.turn(15,0)
        self.move(24,0)
        self.move(13.39,0)
        self.move(7,0)
        self.turn(-90,4)
        self.move(1.2,0)
        self.turn(-90,15)
        self.turn(90,-8)
        self.move(21,0)


def run(s, cfg):
    s.resize(2560,1080)
    s.tap(291)
    if cfg.route in ("lower","upper"):
        s.to(21,0)
        lift_to(s,"1" if cfg.route=="lower" else "3",cfg.route)
    graphics=configure(s,cfg.msaa,cfg.smaa,cfg.speed,cfg.run)
    perspective(s,cfg.first)
    s.look(-90,-10)
    s.call("resume")
    time.sleep(cfg.preheat)
    walker=Walk(s,cfg.speed,cfg.run)
    trace=s.trace/"frames.jsonl"
    offset=trace.stat().st_size
    first=s.state()
    if not first["active"] or first["terminal"]!="Closed":
        raise RuntimeError("Input is not routed to the player")
    getattr(walker,cfg.route)()
    last=s.state()
    s.call("pause")
    with trace.open("rb") as f:
        f.seek(offset)
        f.readline()  # Discard a possible partial record at the start.
        rows=[json.loads(line) for line in f if line.strip()]
    rows=[r for r in rows if first["frame"]<r["frame"]<=last["frame"]]
    if (any(r["graphics"]!=graphics or r["firstPerson"]!=cfg.first or not r["active"]
            or r["terminal"]!="Closed" or r["lens"]!=-1 for r in rows)
            or len(rows)<last["frame"]-first["frame"]-3):
        raise RuntimeError("Inconsistent route trace")
    summary=summarize(rows,rows[-1]["tick"]-rows[0]["tick"])
    summary.update(route=cfg.route,first=cfg.first,speed=cfg.speed,run=cfg.run,
                   controls=graphics,waypoints=walker.points,player=first["playerId"])
    (s.output/"walk.json").write_text(json.dumps(summary,indent=2),encoding="utf-8")
    print("Route summary", {k:v for k,v in summary.items() if not isinstance(v,(dict,list))})
    print("Lowest windows",summary["lowest"][:3])


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--player",type=Path,default=ROOT/"bin/Release/Lumen.exe")
    parser.add_argument("--source",type=Path,default=ROOT)
    parser.add_argument("--tag",required=True)
    parser.add_argument("--route",choices=["bridge","lower","upper","doorway"],default="bridge")
    parser.add_argument("--first",action="store_true")
    parser.add_argument("--probe",action="store_true")
    parser.add_argument("--vsync",action="store_true",help="Keep the player's launch VSync setting")
    parser.add_argument("--run",action="store_true")
    parser.add_argument("--speed",type=float,choices=[i*.25 for i in range(2,17)],default=1.)
    parser.add_argument("--msaa",type=int,default=16)
    parser.add_argument("--smaa",type=int,choices=range(5),default=4)
    parser.add_argument("--preheat",type=float,default=17)
    args=parser.parse_args()
    session=Session(args.player,args.source,QA/args.tag,"1600x900",probe=args.probe,
                    launch_vsync=None if args.vsync else "off")
    try:
        run(session,args)
    finally:
        session.close()
