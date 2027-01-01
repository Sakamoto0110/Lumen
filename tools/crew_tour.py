"""Reproduce crew routes in the native Pixie development player (Windows).

Only queues game input through the opted-in developer channel. No desktop focus,
OS input, game-memory edits, scene replacement or debug camera is needed.
"""
import argparse
import json
import math
import os
from pathlib import Path
import subprocess
import time
import uuid
from datetime import datetime

ROOT=Path(__file__).resolve().parents[1]
HABITAT_KEY=296  # F7. Pixie reserves the telemetry shortcut.
QA=ROOT/".governance/state/qualification/crew-district"
def full_size(pid, width, height):
    # Windowed OS bounds can truncate the requested area by the height of
    # the title bar. Only remove the chrome on this process's hidden window.
    import ctypes as ct
    from ctypes import wintypes as wt
    user = ct.WinDLL("user32", use_last_error=True)
    user.SetProcessDpiAwarenessContext(ct.c_void_p(-4))
    user.GetWindowLongW.argtypes = [wt.HWND, ct.c_int]
    user.SetWindowLongW.argtypes = [wt.HWND, ct.c_int, wt.LONG]
    user.SetWindowPos.argtypes = [wt.HWND, wt.HWND, ct.c_int, ct.c_int, ct.c_int, ct.c_int, wt.UINT]
    user.GetWindowThreadProcessId.argtypes = [wt.HWND, ct.POINTER(wt.DWORD)]
    user.GetClientRect.argtypes = [wt.HWND, ct.POINTER(wt.RECT)]
    user.GetClassNameW.argtypes = [wt.HWND, wt.LPWSTR, ct.c_int]
    user.IsWindowVisible.argtypes = [wt.HWND]
    found = []

    @ct.WINFUNCTYPE(wt.BOOL, wt.HWND, wt.LPARAM)
    def visit(window, unused):
        ident = wt.DWORD()
        user.GetWindowThreadProcessId(window, ct.byref(ident))
        if ident.value != pid:
            return True
        kind = ct.create_unicode_buffer(128)
        user.GetClassNameW(window, kind, len(kind))
        if kind.value != "GLFW30" or user.IsWindowVisible(window):
            return True
        bounds = wt.RECT()
        user.GetClientRect(window, ct.byref(bounds))
        if bounds.right < 700:
            return True
        style = user.GetWindowLongW(window, -16)
        user.SetWindowLongW(window, -16, style & ~0x00CF0000)
        if user.SetWindowPos(window, None, 0, 0, width, height, 0x0034):
            found.append(window)
        return False

    user.EnumWindows(visit, 0)
    if len(found) != 1:
        raise RuntimeError("No resizable game framebuffer")


class Session:
    def __init__(self, player, source, output, size, *, launch_vsync="off", probe=False, launch_fps=0):
        self.source=Path(source).resolve()
        self.output=Path(output).resolve()
        self.output.mkdir(parents=True,exist_ok=False)
        self.trace=self.output/"data"
        self.trace.mkdir()
        self.captures=self.output/"captures"
        self.captures.mkdir()
        self.cursor=[0,0]
        self.index=0
        self.events=(self.output/"actions.jsonl").open("w",encoding="utf-8")
        self.pipe=None
        channel="crew"+uuid.uuid4().hex[:12]
        env=dict(os.environ)
        env.update(LUMEN_CAPTURE_DIR=str(self.trace))
        for key in ("LUMEN_F10_DEMO","LUMEN_IRIS_CROWD","LUMEN_FRAME_PROBE"):
            env.pop(key,None)
        if probe:
            env["LUMEN_FRAME_PROBE"]="1"
        args=[str(Path(player).resolve()),"--project",str(self.source),"--dev-channel",channel,
              "--dev-hidden","on","--dev-capture-dir",str(self.captures),"--size",size,
              "--fps",str(launch_fps),"--ups","60","--quit-after","240"]
        if launch_vsync is not None:
            args.extend(["--vsync", launch_vsync])
        with (self.output/"player.log").open("wb") as log:
            self.proc=subprocess.Popen(args,cwd=self.source,env=env,creationflags=subprocess.CREATE_NO_WINDOW,
                                       stdout=log,stderr=subprocess.STDOUT)
        try:
            for _ in range(650):
                if self.proc.poll() is not None:
                    raise RuntimeError((self.output/"player.log").read_text(errors="replace")[-1500:])
                try:
                    self.pipe=open(r'\\.\pipe\pixie-'+channel,"r+b",buffering=0)
                    break
                except OSError:
                    time.sleep(.05)
            if not self.pipe:
                raise RuntimeError("Missing development pipe")
            self.call("hello")
            time.sleep(.76)
            self.call("pause")
            self.step(6)
            print("Graphics",self.state()["graphics"],flush=True)
        except Exception:
            self.close()
            raise

    def resize(self,w,h):
        """Resize the hidden client area, even for a full desktop resolution."""
        full_size(self.proc.pid,w,h)
        self.call("resume")
        time.sleep(.88)
        self.call("pause")
        for _ in range(4):
            self.step(2)
        g=self.state()["graphics"]
        if g["internal"]!=[w,h] or g["output"]!=[w,h]:
            raise RuntimeError(g)
        print("Output",g,flush=True)

    def close(self):
        if self.pipe:
            self.pipe.close()
        if self.proc.poll() is None:
            self.proc.terminate()
        self.proc.wait(timeout=12)
        self.events.close()

    def call(self,method,**params):
        self.index+=1
        payload=dict(jsonrpc="2.0",id=self.index,method="world."+method,params=params)
        self.pipe.write((json.dumps(payload)+"\n").encode())
        line=self.pipe.readline()
        if not line:
            raise RuntimeError("Player disconnected, see "+str(self.output/"player.log"))
        result=json.loads(line)
        self.events.write(json.dumps({"call":payload,"reply":result})+"\n")
        self.events.flush()
        if "error" in result:
            raise RuntimeError(result)
        return result["result"]

    def state(self):
        with (self.trace/"frames.jsonl").open("rb") as reader:
            reader.seek(0,2)
            reader.seek(max(0,reader.tell()-32768))
            for line in reversed(reader.read().splitlines()):
                try:
                    return json.loads(line)
                except (ValueError,UnicodeDecodeError):
                    pass
        raise ValueError("No complete capture record")

    def step(self,n=1):
        while n>0:
            self.call("step",count=min(96,n))
            n-=96
        self.call("stats")

    def key(self,code,value):
        self.call("key",key=ord(code) if isinstance(code,str) else code,down=value)

    def tap(self,code,ticks=1):
        self.key(code,True)
        self.step(ticks)
        self.key(code,False)
        self.step()

    def click(self,x,y):
        w,h=self.state()["graphics"]["output"]
        scale=min(w/(1160+28),h/(650+28),1.75)
        self.cursor=[round((w-1160*scale)/2+x*scale),round((h-650*scale)/2+y*scale)]
        self.call("cursor",x=self.cursor[0],y=self.cursor[1])
        self.step()
        self.call("mouse_button",button=0,down=True)
        self.step(2)
        self.call("mouse_button",button=0,down=False)
        self.step()

    def select_lens(self,index):
        assert 0<=index<18
        if index<10:
            self.click(73+112.7*index,590)
        else:
            self.click(158+120*(index-10),627)
        assert self.state()["lens"]==index

    def look(self,yaw,pitch=0):
        self.call("cursor",x=self.cursor[0],y=self.cursor[1])
        self.step(1)
        # Leaving a panel deliberately rebases the first pointer event. Re-read
        # the actual heading before walking, even if the initial delta was ignored.
        for attempt in range(2):
            s=self.state()
            dx=math.remainder(math.radians(yaw)-s["viewYaw"],math.tau)
            dy=math.radians(pitch)-s["viewPitch"]
            if attempt and max(abs(dx),abs(dy))<.003:
                break
            self.cursor[0]+=dx/.0025
            self.cursor[1]-=dy/.0025
            self.call("cursor",x=self.cursor[0],y=self.cursor[1])
            self.step(40)

    def photo(self,name):
        self.call("capture",name=name)
        s=self.state()
        print(name,*[round(v,3) for v in s["feet"]],round(math.degrees(s["viewYaw"]),1),flush=True)
        return s

    def walk(self,steps,run=False,key="W"):
        if run:
            self.key(340,True)
        self.key(key,True)
        self.step(steps)
        self.key(key,False)
        if run:
            self.key(340,False)
        self.step(4)
        return self.state()["feet"]

    def to(self,x,z,run=True,pitch=-7,tolerance=.117):
        for _ in range(4):
            feet=self.state()["feet"]
            dx,dz=x-feet[0],z-feet[2]
            d=math.hypot(dx,dz)
            if d<tolerance:
                return feet
            self.look(math.degrees(math.atan2(dx,-dz)),pitch)
            ticks=max(1,round(d*60/(4 if run else 1.6)))
            self.walk(ticks,run)
        feet=self.state()["feet"]
        if math.hypot(x-feet[0],z-feet[2])>tolerance:
            self.photo("route-error")
            raise RuntimeError(f"Could not walk to {x}, {z} from {feet}")
        return feet

def bridge(s):
    """Inspect the ring, room surfaces, passage and lighting with a fixed route."""
    s.tap(291)
    s.look(-90,-6)
    s.photo("ring")
    s.tap("X")
    s.step(37)
    for yaw,pitch,tag in [(-90,-2,"main"),(-54,-13,"stairs"),(-135,4,"gallery"),
                          (-11,0,"rail"),(90,5,"exit"),(-90,35,"ceiling")]:
        s.look(yaw,pitch)
        s.photo(tag)
    s.to(13.62,8.42)
    s.look(-86,-1)
    s.photo("walkway")
    s.to(5.52,8.42)
    s.look(-58,-5)
    s.photo("cross")
    for mode,label in [("N","quiet"),("U","emergency"),("B","work")]:
        s.tap(HABITAT_KEY)
        s.tap(mode)
        s.tap(256)
        s.step(42)
        s.photo(label)
    s.look(180,0)
    s.photo("glass")
    s.tap("X")
    s.step(42)
    s.to(13.62,8.42)
    s.to(13.69,0)
    s.to(17.98,0)
    s.look(-90,-5)
    s.photo("threshold")

def basic(s):
    s.photo("entry")
    s.look(90)
    s.photo("exit")
    s.walk(228)
    s.photo("hall")

def descend(s):
    basic(s)
    s.tap(290)
    s.photo("map")
    s.tap(290)
    s.to(21,0)
    s.look(180)
    s.photo("lift-front")
    s.to(21,5.22)
    s.photo("lift-aboard")
    s.tap("E")
    s.step(155)
    s.photo("transit")
    s.step(184)
    s.look(0)
    s.photo("lift-exit")
    assert abs(s.state()["feet"][1]+16)<.1
    s.to(21,0)
    s.look(-90)
    s.photo("promenade")
    s.to(13.39,0)
    s.photo("arrival")
    s.to(7,0)

def gallery(s):
    descend(s)
    s.tap(291)
    s.look(-90,4)
    s.step(40)
    s.photo("commons-wide")
    s.to(2,0)
    s.look(-90,7)
    s.step(40)
    s.photo("dawn")
    s.to(-2,0)
    s.look(-94,14)
    s.step(40)
    s.photo("limb")
    s.tap("X")
    s.step(39)
    s.look(-90,18)
    s.photo("orbit")
    s.to(7,0)
    s.look(-31,1)
    s.photo("galley")

def tour(s):
    descend(s)
    s.photo("commons")
    s.look(-31)
    s.photo("galley")
    s.look(-145)
    s.photo("lounge")
    s.to(20,0)
    s.to(31.77,0)
    s.photo("quarters-a")
    s.to(24,0)
    s.to(24,-5.19)
    s.look(-43)
    s.photo("quarters-b")
    s.to(24,0)
    s.to(27.62,0)
    s.look(180,-9)
    s.photo("stair-bottom")
    s.to(27.62,4.1)
    s.to(27.62,9.97)
    s.photo("first-rise")
    s.to(25.182,9.97)
    s.to(25.182,4.19)
    s.look(90,-7)
    s.photo("landing")
    s.to(27.62,4.19)
    s.photo("crossed")
    s.to(27.62,9.97)
    s.to(25.182,9.97)
    s.to(25.182,4.12)
    s.photo("stair-top")
    assert abs(s.state()["feet"][1]-4)<.1
    s.to(25.182,0)
    s.to(24,0)
    s.to(24,-5.04)
    s.photo("service")
    s.to(24,-18.43)
    s.photo("workshop")
    s.to(24,0)
    s.to(32.13,0)
    s.photo("engineering")
    s.to(33.71,0)
    s.tap("X")
    s.step(36)
    s.photo("systems")
    s.to(13.754,0)
    s.photo("return")

def panorama(s):
    descend(s)
    s.to(1.196,0)
    s.look(-90,7)
    s.step(40)
    entry=s.photo("lounge")
    s.tap("E")
    assert s.state()["panorama"]["open"]
    s.tap("1")
    s.step(109)
    s.photo("control")
    s.tap(291)
    for place in ["orbit","lake"]:
        if place=="lake":
            s.tap("6")
        for index,name in enumerate(["dawn","day","dusk","night"]):
            s.tap(str(index+1))
            s.step(111)
            snapshot=s.photo(place+"-"+name)
            assert snapshot["panorama"]["hour"]==(index+1)*6%24
            assert snapshot["panorama"]["blend"]==int(place=="lake")
            assert math.dist(snapshot["feet"],entry["feet"])<.001
    s.tap("M")
    still=s.photo("held")
    s.step(116)
    again=s.photo("held-again")
    assert again["panorama"]["motion"]==still["panorama"]["motion"]
    s.tap("M")
    s.tap(262)
    s.step(105)
    assert abs(s.state()["panorama"]["hour"]-.5)<.001
    s.tap(291)
    s.tap("L")
    s.step(50)
    s.photo("separate")
    s.tap("L")
    s.tap(256)
    s.step(27)
    s.tap(291)
    world=s.photo("moonlight")
    assert not world["panorama"]["open"] and not world["graphics"]["menu"]
    assert math.dist(world["feet"],entry["feet"])<.01
    assert abs(world["viewYaw"]-entry["viewYaw"])<.001
    s.tap(HABITAT_KEY)
    assert s.state()["panorama"]["open"]
    s.tap("2")
    s.step(110)
    s.tap("5")
    s.tap(HABITAT_KEY)
    s.step(32)
    day=s.photo("sunlight")
    assert not day["panorama"]["open"] and day["panorama"]["cycle"]
    assert day["panorama"]["hour"]>12

def lounge(s):
    """Walk to the viewing sofa, relax, change the scene and stand without teleporting."""
    s.to(21,0)
    lift_to(s,"1","zero")
    s.to(-1.18,0)
    s.to(-1.18,-4.341)
    s.look(90,-21)
    s.photo("before")
    s.tap("E")
    for i in range(1,13):
        s.step(15)
        state=s.photo(f"seat-{i:02}")
        print("Cushion",state["lounge"],"weight",round(state["seatWeight"],3),"lens",round(state["lensDistance"],3))
    assert state["resting"] and state["lounge"]==4
    assert not state["seated"] and state["terminal"]=="Closed"
    s.tap("X")
    s.step(32)
    s.photo("outlook")
    s.tap(HABITAT_KEY)
    s.tap("2")
    s.tap("6")
    s.step(130)
    s.photo("panel")
    s.tap(256)
    s.step(40)
    assert s.photo("day")["resting"]
    s.look(-90,-46)
    s.photo("knees")
    s.look(-90,0)
    s.tap("X")
    s.step(32)
    for yaw,pitch,tag in [(-89,-8,"behind"),(-22,-19,"side"),(89,-14,"face"),(153,-13,"other"),(-61,16,"screen")]:
        s.look(yaw,pitch)
        assert s.photo(tag)["resting"]
    s.tap("E")
    s.step(40)
    s.photo("rise")
    s.step(68)
    assert s.photo("exit")["lounge"]==-1
    s.to(-1.18,0)
    s.to(6,0)
    s.photo("returned")


def vacate(s):
    """Change cameras during a flood, then return to the same moving player."""
    s.to(21,0)
    lift_to(s,"1","zero")
    s.to(-1.18,0)
    s.to(-1.18,-4.341)
    s.tap("E")
    s.step(169)
    assert s.photo("dry")["resting"]
    s.tap(HABITAT_KEY)
    s.tap(258)
    s.tap("2")
    s.tap("I")
    s.tap("I")
    assert s.state()["habitat"]["inlet"]==0
    s.tap("F")
    s.step(21)
    s.tap("F")
    s.tap(256)
    s.tap(301)
    s.step(240)
    first=s.photo("flight")
    print("Flight",first["habitat"]["depth"],first["lounge"],first["active"])
    assert not first["active"] and first["lounge"]==-1 and first["habitat"]["depth"]>.7
    s.tap(301)
    s.step(61)
    s.photo("standing")
    s.tap("V")
    s.step(636)
    outer=s.photo("space")
    print("Outside",outer["habitat"]["depth"],outer["habitat"]["swim"],outer["lounge"])
    assert outer["lounge"]==-1 and not outer["active"]
    assert outer["habitat"]["swim"]>.93 and outer["feet"][1]>-14.91 and outer["seatWeight"]==0.
    s.tap("V")
    s.step(66)
    wet=s.photo("return")
    assert wet["active"] and wet["lounge"]==-1
    assert wet["habitat"]["swim"]>.9 and math.dist(wet["feet"],outer["feet"])<.16
    s.tap(HABITAT_KEY)
    s.tap(258)
    s.tap("2")
    s.tap("R")
    s.tap(256)
    s.step(900)
    dry=s.photo("recovered")
    assert not dry["habitat"]["drill"]
    s.to(-1.18,-4.341)
    s.tap("E")
    s.step(167)
    assert s.photo("reused")["resting"]


def window(s):
    """Use the commons as a window and verify isolation from the upper deck and local view."""
    s.tap(HABITAT_KEY)
    s.tap(258)
    start=s.photo("access")
    assert start["panorama"]["open"] and start["panorama"]["windowFrames"]==0
    s.tap("6")
    s.step(98)
    base=s.photo("lake")
    s.click(658,482)
    s.step(21)
    fade=s.photo("tuning")
    assert 0<fade["panorama"]["exteriorBlend"]<1
    s.step(48)
    s.photo("window")
    s.tap(291)
    for angle in range(4):
        if angle:
            s.tap("8")
        s.step(36)
        snap=s.photo("pass-"+str(angle))
        assert snap["panorama"]["angle"]==angle and snap["panorama"]["live"]
        assert snap["panorama"]["exteriorBlend"]==1
        assert snap["panorama"]["windowFrames"]>0
        assert math.dist(snap["feet"],base["feet"])<.001
    s.tap(291)
    s.click(842,481)
    assert s.state()["panorama"]["angle"]==0
    s.tap("M")
    held=s.photo("drift-held")["panorama"]
    s.step(150)
    assert s.state()["panorama"]["motion"]==held["motion"]
    s.tap("M")
    s.tap(256)
    s.step(39)
    still=s.photo("back-on-bridge")
    assert not still["panorama"]["open"] and still["panorama"]["live"]
    s.step(116)
    assert s.state()["panorama"]["windowFrames"]==still["panorama"]["windowFrames"]
    s.to(21,0)
    lift_to(s,"1","zero")
    s.to(21,0)
    s.to(7,0)
    s.look(-90,6)
    s.step(60)
    s.tap(291)
    now=s.photo("wall")
    assert now["panorama"]["windowFrames"]>still["panorama"]["windowFrames"]
    s.tap("X")
    s.step(30)
    s.look(-73,5)
    s.photo("wall-angle")
    s.look(90,0)
    s.step(60)
    away=s.photo("turned-away")
    s.step(79)
    assert s.state()["panorama"]["windowFrames"]==away["panorama"]["windowFrames"]
    s.tap(HABITAT_KEY)
    s.tap("7")
    s.step(59)
    final=s.photo("restored")["panorama"]
    assert not final["live"] and final["scene"]=="Alpine lake"
    assert final["exteriorBlend"]==0
    s.tap(256)


def audit(s):
    """One native update per sample around both seams and both rides."""
    samples=[]
    def one(part,n):
        for _ in range(n):
            s.step(1)
            state=s.state()
            samples.append(dict(part=part,**state))
    def board(up):
        s.to(21,0)
        s.to(21,1.95)
        s.step(338)
        s.to(21,5.2)
        s.look(0)
        s.step(24)
        name="ascend" if up else "descend"
        s.tap("E")
        one(name,162)
        s.photo(name+"-middle")
        one(name,155)
        s.step(30)
        s.photo(name+"-exit")
        s.to(21,0)
        assert abs(s.state()["feet"][1]-(4 if up else -16))<.1
    def stairs(up,run,first):
        name=("rise" if up else "fall")+("-run" if run else "-walk")+("-fp" if first else "-tp")
        if bool(s.state()["firstPerson"])!=first:
            s.tap("X")
            s.step(28)
        a,b=(27.64,25.18) if up else (25.18,27.64)
        s.to(a,0)
        s.to(a,4.19)
        s.to(a,9.901)
        s.to(b,9.901)
        s.to(b,4.19)
        s.look(90 if up else -90,-6)
        if run:
            s.key(340,True)
        s.key("W",True)
        n=37 if run else 92
        for i in range(n):
            one(name,1)
            if abs(s.state()["feet"][0]-26.42)<(.125 if run else .046):
                s.photo(f"{name}-{i:02}")
        s.key("W",False)
        if run:
            s.key(340,False)
        s.step(4)
        s.to(a,4.19)
        s.to(a,9.901)
        s.to(b,9.901)
        s.to(b,0)
        assert abs(s.state()["feet"][1]-(4 if up else -16))<.1
    s.to(19.6,0)
    board(False)
    board(True)
    for first in (False,True):
        for run in (False,True):
            stairs(False,run,first)
            stairs(True,run,first)
    s.to(13.77,0)
    s.photo("end")
    (s.output/"samples.jsonl").write_text("".join(json.dumps(a)+"\n" for a in samples),encoding="utf-8")
    report=[]
    for key in dict.fromkeys(v["part"] for v in samples):
        rows=[r for r in samples if r["part"]==key]
        cuts=[]
        for a,b in zip(rows,rows[1:]):
            assert b["tick"]==a["tick"]+1,(key,a["tick"],b["tick"])
            dy=b["feet"][1]-a["feet"][1]
            if abs(dy)>1:
                def relative(r):
                    return [v-f for v,f in zip(r["cameraEye"],r["feet"])]
                cuts.append(dict(tick=b["tick"],delta=dy,vertical=abs(b["cameraEye"][1]-a["cameraEye"][1]-dy),
                                 relativeTravel=math.dist(relative(a),relative(b)),
                                 lensShift=abs(b["lensDistance"]-a["lensDistance"]),
                                 yaw=abs(math.remainder(b["viewYaw"]-a["viewYaw"],math.tau)),
                                 phase=(b["phase"]-a["phase"])%math.tau))
        worst=max(r[side+"SlipMm"] for side in ("left","right") for r in rows)
        margin=min(r[side+"Knee"][1]-r[side+"Foot"][1] for side in ("left","right") for r in rows)
        # A running heel swings up and back. The planted-foot clearance tests
        # ground contact, the all-frame check catches actual leg inversion.
        planted=min(r[side+"Knee"][1]-r[side+"Foot"][1] for side in ("left","right")
                    for r in rows if r[side+"Plant"])
        report.append(dict(segment=key,samples=len(rows),maxSlipMm=worst,kneeClearance=margin,
                           plantedClearance=planted,cuts=cuts))
    print(json.dumps(report),flush=True)
    (s.output/"summary.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
    assert all(r["kneeClearance"]>0 and r["plantedClearance"]>.16 for r in report)
    assert all(r["kneeClearance"]>.35 for r in report[:2])
    assert all(r["maxSlipMm"]<10 for r in report[:2])
    assert all(len(r["cuts"])==1 and r["cuts"][0]["vertical"]<.025 for r in report[2:])
    assert all(c["relativeTravel"]<.12 and c["lensShift"]<.1 and c["yaw"]<.001
               for r in report[2:] for c in r["cuts"])

def at_desk(s):
    s.to(21,0)
    s.to(33.71,0)
    s.look(90,-6)
    s.step(24)
    s.tap("Q")
    assert s.state()["terminal"]=="Desk"


def desk_point(s,index):
    """Project a key in the real station into top-left window coordinates."""
    w,h=s.state()["graphics"]["output"]
    f=.518-(2-index//16)*.232
    dx=35.24-f-32.84
    dy=4+1.078+(.723-f)*.202-6.73
    dz=(index%16-7.5)*.19+(.032 if index%16>7 else -.032)
    tangent=max(.375,.724/(w/h))
    forward=dx*2.235-dy*1.257
    x=w*.5+h*.5*dz*math.hypot(2.235,1.257)/(tangent*forward)
    y=h*.5-h*.5*(dx*1.257+dy*2.235)/(tangent*forward)
    return [round(x),round(y)]


def desk_button(s,index,press=True):
    s.cursor=desk_point(s,index)
    s.call("cursor",x=s.cursor[0],y=s.cursor[1])
    s.step()
    if press:
        s.call("mouse_button",button=0,down=True)
        s.step(2)
        s.call("mouse_button",button=0,down=False)
        s.step()
    return s.state()


def desk(s):
    s.tap("Q")
    assert s.state()["terminal"]=="Closed"
    at_desk(s)
    start=s.photo("physical")
    def hit(i):return desk_button(s,i)
    assert hit(1)["habitat"]["lighting"]==1
    s.step(12)
    s.photo("quiet")
    assert hit(2)["habitat"]["lighting"]==2
    assert hit(0)["habitat"]["lighting"]==0
    assert hit(3)["habitat"]["test"]
    s.photo("test")
    assert not hit(16)["habitat"]["liftOn"]
    assert not hit(18)["habitat"]["unread"]
    assert hit(16)["habitat"]["liftOn"]
    assert hit(17)["habitat"]["full"] and not hit(17)["habitat"]["full"]
    for key in [4,5,6,36,7]:
        assert hit(key)["habitat"]["inlet"]==(key-4 if key!=36 else 4)
    assert hit(20)["habitat"]["ceiling"]
    assert hit(23)["responder"]["state"]=="Ready"
    assert hit(21)["habitat"]["armed"]>0
    assert not hit(21)["habitat"]["filling"]
    s.photo("confirm")
    s.step(20)
    assert hit(21)["habitat"]["filling"]
    s.step(180)
    s.photo("flow")
    assert hit(22)["habitat"]["door"]
    s.step(75)
    s.photo("thaw")
    assert hit(39)["habitat"]["pumping"]
    s.step(215)
    assert s.state()["habitat"]["volume"]<.01
    for i in range(3):
        assert hit(8+i)["plant"]["fan"]==i
        assert hit(24+i)["plant"]["pump"]==[.4,1.,1.5][i]
        assert hit(40+i)["plant"]["lights"]==i
    assert not hit(15)["panorama"]["cycle"]
    assert hit(45)["panorama"]["live"]
    assert hit(46)["panorama"]["angle"]==1
    assert not hit(44)["panorama"]["live"]
    desk_button(s,0,False)
    s.tap(262) # navigate to quiet
    s.tap(257)
    assert s.state()["habitat"]["lighting"]==1
    s.tap(263)
    s.tap(257)
    assert s.state()["habitat"]["lighting"]==0
    s.photo("keyboard")
    assert hit(27)["lens"]==14
    s.step(12)
    s.photo("waterworks")
    s.tap("Q")
    assert hit(35)["terminal"]=="Panorama"
    s.tap("Q")
    assert hit(19)["terminal"]=="Rack"
    s.tap("Q")
    s.tap("Q")
    end=s.photo("back")
    assert end["terminal"]=="Closed" and math.dist(start["feet"],end["feet"])<.004
    print("Physical desk, shared controls, camera and return OK")


def systems(s):
    def check(field,value):
        data=s.state()
        assert data["habitat"][field]==value,(field,value,data["habitat"],data["terminal"])

    s.to(21,0)
    s.to(33.71,0)
    s.look(90,-6)
    start=s.photo("desk")
    s.tap("E")
    assert s.photo("rack")["terminal"]=="Rack"
    for k,light in (("N",1),("U",2),("B",0)):
        s.tap(k)
        check("lighting",light)
        if not light:
            break
        s.tap(256)
        s.step(24)
        assert s.photo("desk-"+k)["terminal"]=="Closed"
        s.tap("E")
    s.tap("T")
    check("test",True)
    s.tap("L")
    check("liftOn",False)
    check("unread",True)
    s.tap("J")
    check("full",True)
    s.photo("check")
    s.tap("A")
    check("unread",False)
    s.tap("J")
    s.tap("L")
    s.step(199)
    check("test",False)
    s.tap("F")
    assert s.state()["habitat"]["armed"]>0
    s.photo("confirm")
    s.tap(256)
    check("armed",0)
    assert not s.state()["graphics"]["menu"]
    s.tap(HABITAT_KEY)
    s.click(550,34)
    assert s.photo("flow")["terminal"]=="Flow"
    s.click(148,254)
    check("inlet",0)
    s.click(705,372)
    check("inlet",3)
    s.tap("F")
    s.tap("F")
    check("drill",False)
    s.step(22)
    s.tap("F")
    check("filling",True)
    s.step(338)
    s.tap("V")
    s.step(106)
    check("linked",True)
    s.photo("flowing")
    s.tap("F")
    check("filling",False)
    s.tap("P")
    check("pumping",True)
    s.step(57)
    s.tap("1")
    s.photo("drain")
    s.tap("R")
    s.step(287)
    check("volume",0)
    s.tap("3")
    assert s.photo("views")["terminal"]=="Views"
    s.tap(291)
    for i in range(18):
        s.step(8)
        index=s.state()["lens"]
        assert index==(4+i)%18
        s.photo(f"view-{index}")
        s.tap(262)
    s.tap(291)
    for index in range(18):
        s.select_lens(index)
    s.click(1104,626)
    assert s.state()["lens"]==0
    s.click(57,627)
    assert s.state()["lens"]==17
    s.select_lens(4)
    s.click(857,31)
    assert s.photo("remote-panorama")["terminal"]=="Panorama"
    s.tap(258)
    assert s.state()["terminal"]=="Views" and s.state()["lens"]==4
    s.click(1072,32)
    s.step(30)
    end=s.photo("resume")
    assert end["terminal"]=="Closed" and not end["graphics"]["menu"]
    assert math.dist(start["feet"],end["feet"])<.005 and abs(start["viewYaw"]-end["viewYaw"])<.001

def wardrobe(s):
    """Change a skinned outfit without changing the player or the selected view."""
    assert s.photo("arrival")["uniform"]
    s.tap(291)
    s.to(21,0)
    s.look(90,-13)
    s.step(75)
    s.photo("duty-back")
    s.key(342,True)
    s.look(-90,-13)
    s.photo("duty-front")
    angle=s.state()["viewYaw"]
    s.tap(295)
    assert not s.photo("blazer-front")["uniform"]
    assert abs(math.remainder(s.state()["viewYaw"]-angle,math.tau))<.002
    s.tap(295)
    assert s.photo("restored")["uniform"]
    s.look(-33,-11)
    s.tap("L")
    s.step(46)
    s.photo("duty-wave")
    s.look(-3,-12)
    s.photo("duty-side")
    s.key(342,False)
    s.step(94)
    s.key(340,True)
    s.key("W",True)
    s.step(34)
    s.photo("duty-run")
    s.key("W",False)
    s.key(340,False)
    s.to(21,0)
    s.to(21,5.12)
    s.tap("E")
    s.step(350)
    s.to(21,0)
    s.to(24,0)
    s.to(24,-6.65)
    s.to(26.04,-6.65)
    s.tap(291)
    assert s.photo("locker-b")["locker"]
    s.tap("E")
    assert not s.photo("locker-blazer")["uniform"]
    s.to(24,-6.65)
    s.to(24,0)
    s.to(33.31,0)
    s.to(33.31,-1.16)
    s.to(35.18,-1.16)
    assert s.photo("locker-a")["locker"]
    s.tap("E")
    assert s.photo("locker-duty")["uniform"]

def fitting(s):
    s.tap(291)
    s.to(13.62,8.42)
    s.to(5.52,8.42)
    s.look(180,-7)
    s.to(5.52,9.46)
    s.step(60)
    s.photo("mirror")
    s.tap("X")
    s.step(48)
    s.look(180,-13)
    s.photo("mirror-first")
    s.tap("L")
    s.step(25)
    s.photo("mirror-wave")
    s.step(131)
    # Shift the shoulder off the centreline and face toward the glass. Watch
    # the reflection through the frame while waving from both sides.
    for side,tag in [(-1,"port"),(1,"starboard")]:
        s.to(5.52+side*.51,9.46,run=False)
        s.look(-169 if side>0 else 169,-10)
        s.tap("L")
        s.step(25)
        s.photo("angled-"+tag)
        s.step(120)
    s.to(5.52,9.46,run=False)
    s.look(180,-77)
    s.photo("first-person")
    s.tap("X")
    s.step(39)
    s.to(5.52,8.42)
    s.to(13.62,8.42)
    s.to(13.6,-8.42)
    s.to(0,-8.42)
    s.to(0,-9.12,run=False)
    s.look(0,-13)
    s.tap("E")
    s.step(105)
    assert s.state()["seated"]
    s.tap(301)
    s.walk(25,key="D")
    s.walk(4,key="S")
    s.call("mouse_button",button=1,down=True)
    s.step(3)
    s.cursor[0]-=math.radians(81.)/.0025
    s.cursor[1]+=math.radians(11.)/.0025
    s.call("cursor",x=s.cursor[0],y=s.cursor[1])
    s.step(10)
    s.call("mouse_button",button=1,down=False)
    s.step(2)
    s.photo("seated")
    s.tap(301)
    s.tap("E")
    s.step(98)
    assert not s.state()["seated"] and s.state()["uniform"]
    s.photo("stood")

def water(s):
    # Start in the double berth with the door clear of its proximity sensor.
    s.to(21,0)
    s.to(21,5.12)
    s.tap("E")
    s.step(350)
    s.to(21,0)
    s.to(24,0)
    s.to(24,-6.63)
    s.look(146,-21)
    s.step(85)
    s.tap(291)
    s.photo("room-dry")
    s.tap(HABITAT_KEY)
    s.tap("F")
    s.step(26)
    s.tap("F")
    s.tap(256)
    for n,name in ((13,"inlet"),(52,"ankles"),(97,"knees"),(88,"wade"),(137,"afloat"),(163,"shoulders"),(245,"high")):
        s.step(n)
        print(name,s.photo(name)["habitat"])
    assert s.state()["habitat"]["swim"]>.93
    s.look(180,-6)
    s.photo("pool")
    s.tap("X")
    s.step(62)
    s.photo("eye")
    s.key(341,True)
    s.step(108)
    assert s.photo("under")["habitat"]["submerged"]
    s.look(125,23)
    s.photo("below")
    s.look(180,0)
    s.tap("X")
    s.step(40)
    s.photo("diver")
    s.key(341,False)
    s.key(32,True)
    s.step(118)
    s.key(32,False)
    s.step(41)
    assert not s.state()["habitat"]["submerged"]
    s.look(180,-12)
    s.key(340,True)
    s.key("W",True)
    s.step(36)
    s.photo("bow")
    s.step(20)
    s.key("W",False)
    s.key(340,False)
    s.step(6)
    s.photo("pour")
    s.tap(HABITAT_KEY)
    s.tap("3")
    s.tap(291)
    for i in range(6):
        s.step(22)
        s.photo(f"flow-{i}")
    for _ in range(3):
        s.tap(262)
    s.photo("hall-water")
    s.tap("2")
    s.photo("measurement")
    s.tap("I")
    assert s.state()["habitat"]["inlet"]==4
    s.tap("F")
    assert not s.state()["habitat"]["filling"] and s.state()["habitat"]["armed"]>0
    s.step(22)
    s.tap("F")
    assert s.state()["habitat"]["filling"]
    s.step(675)
    s.tap("3")
    s.tap(291)
    s.photo("flooded-view")
    for _ in range(2):
        s.tap(263)
    s.photo("flooded-lounge")
    s.tap(263)
    s.photo("flooded-hall")
    s.tap(256)
    s.look(180,-11)
    s.key(341,True)
    s.walk(128,True)
    s.key(341,False)
    s.step(85)
    s.photo("crossed")
    s.tap(HABITAT_KEY)
    s.tap("R")
    s.tap(256)
    s.step(73)
    s.photo("receding")
    s.step(286)
    data=s.photo("safe")
    assert not data["habitat"]["drill"] and data["habitat"]["volume"]==0

def surge(s):
    s.tap(HABITAT_KEY)
    s.tap("2")
    s.tap("H")
    s.tap("K")
    assert s.photo("crew-ready")["responder"]["state"]=="Ready"
    s.tap("F")
    s.step(23)
    s.tap("F")
    s.step(1140)
    pressurized=s.photo("sealed")
    assert pressurized["habitat"]["levels"][3]>3.80 and not pressurized["habitat"]["filling"]
    s.tap("3")
    s.select_lens(8)
    assert s.photo("release-control")["lens"]==8
    s.tap(291)
    s.tap("O")
    peak=0.
    fallen=0.
    drift=0.
    last=0
    for i in (10,25,33,46,55,62,69,76,82,93,105,118,136,165,187,228,303,379):
        s.step(i-last)
        last=i
        frame=s.photo(f"surge-{i:03}")
        r=frame["responder"]
        h=frame["habitat"]
        peak=max(peak,h["q"])
        drift=max(drift,r["drift"])
        fallen=max(fallen,r["lean"])
        print(i,r["state"],round(r["load"],1),round(r["lean"],3),round(r["drift"],2),flush=True)
        assert abs(h["deficit"])<1.e-5
        if i==118:
            s.tap(262)
    assert fallen>.87 and drift>.61 and peak>7.
    s.tap("2")
    s.photo("telemetry")
    s.tap("R")
    s.step(630)
    assert s.photo("restored")["responder"]["state"]=="Ready"
    s.tap("K")
    end=s.photo("off-duty")
    assert not end["habitat"]["drill"] and end["responder"]["state"]=="Off duty"
    s.tap(256)
    assert not s.state()["graphics"]["menu"]

def unattended(s):
    """Exterior and Bridge are just views of the same running exercise."""
    s.tap(HABITAT_KEY)
    s.tap("2")
    s.tap("H")
    s.tap("K")
    s.tap("F")
    s.step(24)
    s.tap("F")
    s.step(1140)
    assert s.state()["habitat"]["head"]>36
    s.tap("O")
    s.tap(256)
    s.tap(299)
    outer=s.photo("outside")
    assert outer["observer"]
    s.step(60)
    a=s.photo("external-surge")
    assert a["habitat"]["doors"][2]>.99
    assert a["responder"]["lean"]>.73 and a["responder"]["drift"]>.5
    s.step(48)
    b=s.photo("external-landing")
    assert b["responder"]["drift"]>a["responder"]["drift"]+.62
    assert abs(b["habitat"]["deficit"])<1.e-6
    s.tap(299)
    s.step(3)
    assert not s.photo("back")["observer"]
    s.tap(HABITAT_KEY)
    s.tap("3")
    s.select_lens(9)
    s.tap(291)
    s.photo("continue")
    s.tap("2")
    s.tap("R")
    s.tap(256)
    s.tap(299)
    s.step(690)
    c=s.photo("outside-recovered")
    assert c["responder"]["state"]=="Ready" and not c["habitat"]["drill"]
    s.tap(299)
    s.tap(HABITAT_KEY)
    s.tap("2")
    s.tap("K")
    assert s.state()["responder"]["state"]=="Off duty"
    print("Exterior maintained surge, door travel, responder and recovery.")

def repeat(s):
    """Change fill targets and reuse the staging point after a real surge."""
    s.tap(HABITAT_KEY)
    s.tap("2")
    s.tap("K")
    home=s.state()["responder"]["center"]
    for round_id in range(2):
        s.tap("H")
        s.tap("F")
        s.step(23)
        s.tap("F")
        s.step(1100)
        assert s.photo(f"sealed-{round_id}")["habitat"]["levels"][3]>3.80
        s.tap("3")
        s.select_lens(8)
        assert s.state()["lens"]==8
        s.click(986,536)
        assert s.photo(f"opened-{round_id}")["habitat"]["door"]
        s.step(65)
        assert s.photo(f"impact-{round_id}")["responder"]["lean"]>.8
        s.tap(262)
        s.tap(291)
        s.step(112)
        result=s.photo(f"landing-{round_id}")
        assert result["responder"]["drift"]>3.2
        s.step(286)
        s.photo(f"swim-{round_id}")
        s.tap("2")
        s.tap("R")
        s.step(663)
        dry=s.photo(f"drained-{round_id}")
        assert not dry["habitat"]["drill"]
        assert dry["responder"]["state"]=="Ready"
        if round_id==0:
            s.tap("K")
            s.tap("K")
            assert math.dist(s.state()["responder"]["center"],home)<.02
    s.tap("K")
    s.tap("I")
    assert s.state()["habitat"]["inlet"]==4
    s.tap("3")
    s.tap("O")
    assert not s.photo("group-door")["habitat"]["door"]
    s.tap("2")
    s.tap("F")
    s.step(25)
    assert s.photo("group-arm")["habitat"]["armed"]>0
    s.tap("F")
    s.step(217)
    s.tap("F")
    s.tap("I")
    assert s.state()["habitat"]["inlet"]==0
    s.tap("F")
    pose=s.photo("new-target")
    assert not pose["habitat"]["filling"] and pose["habitat"]["armed"]>0
    s.tap("R")
    s.step(430)
    assert s.state()["habitat"]["volume"]==0
    print("Two independent surge drills, recall, blocked group door and confirmation passed.")

def lift_to(s,key,name):
    destination={"1":-16,"2":4,"3":20}[key]
    s.to(21,0)
    s.to(21,1.93)
    s.step(488)
    s.to(21,5.12)
    s.look(180,1)
    s.photo(name+"-controls")
    s.tap(key)
    s.step(135)
    s.photo(name+"-ride")
    s.step(369)
    s.look(0,-6)
    s.photo(name+"-exit")
    assert abs(s.state()["feet"][1]-destination)<.1
    s.to(21,0)


def service(s):
    s.to(24,0)
    s.look(0,1)
    s.photo("service-door")
    s.to(24,-5.11)
    s.look(0,-4)
    s.photo("service")
    s.to(24,-9.14)
    s.to(19.47,-9.14)
    s.look(-36,-5)
    s.photo("electrical")
    s.look(-146,-8)
    s.photo("electrical-b")
    s.to(24,-9.14)
    s.to(24,-11.88)
    s.to(29.21,-11.88)
    s.look(87,-3)
    s.photo("mechanical")
    s.to(24,-11.88)
    s.to(24,-18.51)
    s.look(0,-5)
    s.photo("engineers")
    s.to(24,0)


def upper(s):
    s.to(20.91,0)
    s.tap(290)
    for label in ("middle","upper","lower"):
        s.photo("map-"+label)
        s.tap(265)
    s.tap(290)
    lift_to(s,"3","upper")
    s.to(21,0)
    s.look(-90,1)
    s.photo("avenue-aft")
    s.look(90,-3)
    s.photo("avenue-fore")
    s.to(30.06,0)
    s.look(90,1)
    s.photo("water-door")
    s.to(39.89,0)
    s.look(90,8)
    s.photo("waterworks")
    s.tap("X")
    s.step(30)
    s.look(109,12)
    s.photo("waterworks-b")
    s.to(31.3,0)
    for x,z,label in [(31.3,-5.91,"air"),(20.44,-6.21,"infirmary"),(9.18,-6.44,"equipment")]:
        s.to(x,0)
        s.to(x,z)
        s.look(0,7 if label=="air" else -6)
        s.photo(label)
        s.look(36,-8)
        s.photo(label+"-b")
        s.to(x,0)
    s.to(-.41,0)
    s.look(-90,-7)
    s.photo("quarters-c")
    s.look(-137,-8)
    s.photo("quarters-c-b")
    for x,z,label in [(-7.245,-3.88,"one"),(-2.467,-3.88,"north"),
                      (.605,3.88,"three"),(-4.173,3.88,"south")]:
        # Pass the study chair along the end of the rug before entering C1.
        approach=[(-6.04,0),(-6.04,-2.13),(x,-2.13)] if label=="one" else [(x,0)]
        for px,pz in approach:
            s.to(px,pz)
        s.to(x,z)
        s.look(0 if z<0 else 180,-14)
        state=s.photo("locker-c-"+label)
        assert state["locker"]
        s.tap("E")
        assert s.state()["uniform"] != state["uniform"]
        for px,pz in reversed(approach):
            s.to(px,pz)
    assert s.state()["uniform"]
    s.to(10.74,0)
    s.look(180,1)
    s.photo("garden-door")
    s.to(10.74,5.82)
    s.look(180,9)
    s.photo("garden")
    s.look(131,2)
    s.photo("garden-b")
    s.look(-132,3)
    s.photo("garden-c")
    s.to(10.74,0)
    s.tap("X")
    s.step(35)
    s.to(25.18,0)
    s.to(25.18,4.21)
    s.look(180,-12)
    s.photo("stair-nine")
    for i in range(2):
        s.to(25.18,9.91)
        s.to(27.64,9.91)
        s.to(27.64,4.21)
        if not i:
            s.look(-90,-5)
            s.photo("upper-seam-in")
            s.to(25.18,4.21)
            s.photo("upper-seam-out")
    assert abs(s.state()["feet"][1]-4.)<.1
    s.look(165,0)
    s.photo("stair-five")
    s.to(27.64,0)
    s.to(13.75,0)
    s.photo("return")


def plant(s):
    """Visit the physical controls, verify remote cameras, then drain from deck 09."""
    def use(page):
        s.tap("E")
        state=s.state()
        assert state["terminal"]==page,(state["feet"],state["plant"],state["terminal"])
    s.to(21,0)
    lift_to(s,"3","plant")
    s.to(31.3,0)
    s.to(31.3,-9.62)
    s.look(0,12)
    s.photo("fans")
    use("Plant")
    s.photo("plant-menu")
    s.tap("D")
    s.step(198)
    assert abs(s.state()["plant"]["rpm"]-37.)<.2
    s.click(1011,194)
    assert s.photo("air-live")["lens"]==15
    for action in (lambda:s.tap("O"),lambda:s.click(986,536)):
        action()
        assert not s.state()["habitat"]["door"],"A distant camera changed a deck 00 door"
    s.tap(291)
    s.photo("air-live-a")
    s.step(37)
    s.photo("air-live-b")
    s.tap(291)
    s.tap("4")
    s.tap("A")
    s.tap("J")
    s.tap("Z")
    s.step(203)
    current=s.photo("plant-night")
    assert current["plant"]["sun"]<.05 and abs(current["plant"]["rpm"]-5)<.3
    assert current["plant"]["pump"]==.4
    s.click(1038,516)
    assert s.photo("garden-dark")["lens"]==17
    s.tap("4")
    s.click(824,517)
    s.step(120)
    assert s.state()["plant"]["sun"]>.95
    s.click(987,516)
    assert s.photo("garden-bright")["lens"]==17
    s.tap("4")
    s.tap("S")
    s.tap("X")
    s.click(821,356)
    assert s.state()["plant"]["pump"]==1.5 and not s.state()["firstPerson"]
    use("Closed")
    s.to(31.3,0)
    s.to(44.62,0)
    s.look(90,17)
    s.photo("tank-full")
    use("Flow")
    s.click(145,222)
    assert s.state()["habitat"]["inlet"]==0
    s.tap("F")
    s.step(17)
    s.tap("F")
    s.step(350)
    s.tap("F")
    initial=s.state()["habitat"]["volume"]
    assert 500<initial<900,initial
    s.tap("4")
    s.photo("plant-used")
    s.click(1032,345)
    assert s.photo("tank-live")["lens"]==14
    use("Closed")
    s.step(38)
    used=s.photo("tank-half")
    assert abs(used["plant"]["reserve"]+initial-2130.)<.03
    use("Flow")
    s.tap("P")
    s.step(70)
    assert s.photo("returning")["habitat"]["volume"]<initial-125.
    s.tap("R")
    s.step(297)
    assert s.state()["plant"]["reserve"]==2130.
    use("Closed")
    s.to(9.18,0)
    s.to(9.18,-11.21)
    use("Views")
    s.select_lens(16)
    assert s.photo("equipment-live")["lens"]==16
    use("Closed")
    s.to(9.18,0)
    s.to(10.74,0)
    s.to(10.74,4.66)
    s.to(8.31,4.66)
    use("Plant")
    use("Closed")
    s.to(10.74,4.66)
    s.to(10.74,0)
    lift_to(s,"2","bridge")
    s.to(24,0)
    s.to(24,-9.14)
    s.to(18.72,-9.14)
    s.to(18.72,-12.91)
    use("Rack")
    use("Closed")
    s.to(18.72,-9.14)
    s.to(24,-9.14)
    s.to(24,-11.88)
    s.to(37.33,-11.88)
    use("Plant")
    s.tap("K")
    assert s.state()["plant"]["pump"]==1.
    use("Closed")
    s.to(24,-11.88)
    s.to(24,0)
    s.to(13.75,0)
    s.photo("return")


def express(s):
    for key,name in zip("3132",("top","bottom","top-again","middle")):
        lift_to(s,key,name)
    s.to(13.75,0)


def watch(s):
    """Walk the three bays, change one plant setting and read it back on the desk."""
    width,height=s.state()["graphics"]["output"]
    def require(ok,message):
        if not ok:
            s.photo("watch-failure")
            raise RuntimeError(message)
    def terminal(name):
        require(s.state()["terminal"]==name,f"Expected the {name} panel")
    def hit(x,y,*,end=False,button=0):
        # Reference locations measured on the 1280 x 720 player. At a rail
        # stop the desk lens fits the centre and the ends independently.
        span=1.99 if end else 1.79
        fit=lambda aspect:min(1.62,max(1.,span/aspect))
        scale=height/720*fit(1280/720)/fit(width/height)
        s.cursor=[round(width/2+(x-640)*scale),round(height/2+(y-360)*scale)]
        s.call("cursor",x=s.cursor[0],y=s.cursor[1])
        s.step()
        for down in (True,False):
            s.call("mouse_button",button=button,down=down)
            s.step()
    def show(name):
        s.call("cursor",x=width//2,y=5)
        s.step(3)
        return s.photo(name)
    def check_fan(name,setting,target):
        state=show(name)
        plant=state["plant"]
        print(f"{name} fan {plant['rpm']:.2f} rpm (setting {plant['fan']})",flush=True)
        require(plant["fan"]==setting and abs(plant["rpm"]-target)<.5,
                f"Expected the fan to settle near {target} rpm at {name}")
        return state
    def move(key):
        s.tap(key)
        s.step(140)

    s.tap(259)  # Backspace steps through the two rail seats.
    s.tap(259)
    s.step(80)
    require(check_fan("center",1,18)["seated"],"Missing rail seat")
    hit(315,334)
    hit(555,381)
    terminal("Plant")
    show("plant")
    s.tap(256)
    s.tap(256)
    terminal("Closed")
    hit(315,238,button=2)
    terminal("Pages")
    check_fan("pages",1,18)
    s.tap(256)
    terminal("Closed")
    move("D")
    hit(304,477,end=True)
    s.step(205)
    check_fan("high",2,37)
    hit(92,478,end=True)
    s.step(205)
    check_fan("quiet",0,5)
    hit(205,483,end=True)
    move("A")
    hit(315,338)
    check_fan("history",1,18)
    s.tap(256)
    move("A")
    show("distribution")
    move("D")
    s.tap(257)
    terminal("Bridge")
    show("directory")
    s.tap("D")
    terminal("Diagnostics")
    show("events")
    s.tap(256)
    s.tap("E")
    s.step(18)
    require(not show("aisle")["seated"],"Could not leave the desk")


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root",type=Path,default=ROOT)
    parser.add_argument("--player",type=Path,default=ROOT/"bin/Release/Lumen.exe")
    parser.add_argument("--tag",default="tour-"+datetime.now().strftime("%Y%m%d-%H%M%S"))
    parser.add_argument("--size",default="1440x900")
    parser.add_argument("--route",choices=tuple(ROUTES),default="basic")
    parser.add_argument("--borderless",action="store_true",help="Size the hidden client area after startup")
    opts=parser.parse_args()
    s=Session(opts.player,opts.root,QA/opts.tag,"1600x900" if opts.borderless else opts.size,
              launch_fps=15 if opts.route=="watch" else 0)
    try:
        if opts.borderless:
            s.resize(*map(int,opts.size.split("x")))
        ROUTES[opts.route](s)
    finally:
        s.close()

ROUTES={"watch":watch,"desk":desk,"bridge":bridge,"basic":basic,"tour":tour,"audit":audit,"gallery":gallery,"panorama":panorama,"systems":systems,"water":water,
        "surge":surge,"unattended":unattended,"repeat":repeat,"upper":upper,"express":express,"service":service,"plant":plant,
        "wardrobe":wardrobe,"fitting":fitting,"window":window,"lounge":lounge,"vacate":vacate}
if __name__=="__main__":
    main()
