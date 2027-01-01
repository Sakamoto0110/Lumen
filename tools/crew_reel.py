"""Record native player footage via the development channel, with bounded disk usage.

All frames are captured by Pixie after exactly two 60 Hz simulation steps. No
frame interpolation, desktop recorder, image compositing or OS input is used.
"""
from pathlib import Path
from datetime import datetime
import argparse
import math
import subprocess

from crew_tour import HABITAT_KEY, Session, ROOT, QA, descend, lift_to, desk_point

class Recorder:
    def __init__(self,session,encoder,name,samples=()):
        self.s=session
        self.samples=frozenset(samples)
        self.frame=0
        self.encoder=None
        if not encoder:
            return
        self.target=self.s.output/(name+".mp4")
        self.encoder=subprocess.Popen([str(encoder),"-loglevel","error","-nostdin","-n",
            "-f","image2pipe","-framerate","30","-vcodec","png","-i","pipe:0",
            "-an","-vf","scale=out_color_matrix=bt709","-colorspace","bt709",
            "-color_primaries","bt709","-color_trc","bt709","-c:v","libx264",
            "-threads","5","-preset","fast","-crf","16","-pix_fmt","yuv420p",
            "-movflags","+faststart",str(self.target)],
            stdin=subprocess.PIPE,creationflags=subprocess.CREATE_NO_WINDOW)
    def record(self,frames,move=None,per_tick=None):
        if not self.encoder and not move and not per_tick:
            stop=self.frame+frames
            for f in sorted(i for i in self.samples if self.frame<=i<stop):
                self.s.step((f+1-self.frame)*2)
                self.s.photo(f"sample-{f:05}")
                self.frame=f+1
            self.s.step((stop-self.frame)*2)
            self.frame=stop
            return
        for i in range(frames):
            if move:
                move((i+1)/frames)
            if per_tick:
                for _ in range(2):
                    per_tick()
                    self.s.call("step",count=1)
            else:
                self.s.call("step",count=2)
            if not self.encoder:
                if self.frame in self.samples:
                    self.s.photo(f"sample-{self.frame:05}")
                self.frame+=1
                continue
            name=f"film-{self.frame:05}"
            self.s.call("capture",name=name)
            path=self.s.captures/(name+".png")
            data=path.read_bytes()
            self.encoder.stdin.write(data)
            if self.frame%150:
                path.unlink()
            else:
                print("Frame",self.frame,flush=True)
            self.frame+=1
    def press(self,key,frames):
        self.s.key(key,True)
        try:
            self.record(1)
        finally:
            self.s.key(key,False)
        self.record(frames-1)
    def hold(self,keys,frames):
        for key in keys:
            self.s.key(key,True)
        try:
            self.record(frames)
        finally:
            for key in keys:
                self.s.key(key,False)
    def aim(self,yaw,pitch,frames):
        state=self.s.state()
        start=list(self.s.cursor)
        dx=math.remainder(math.radians(yaw)-state["viewYaw"],math.tau)/.0025
        dy=-(math.radians(pitch)-state["viewPitch"])/.0025
        def rotate(t):
            u=t*t*(3.-2.*t)
            self.s.cursor=[start[0]+dx*u,start[1]+dy*u]
            self.s.call("cursor",x=self.s.cursor[0],y=self.s.cursor[1])
        self.record(frames,rotate)
    def travel(self,x,z,pitch=-7,turn=30,run=False):
        """Turn into one clear straight, then walk it continuously at the native gait."""
        feet=self.s.state()["feet"]
        dx,dz=x-feet[0],z-feet[2]
        if turn:
            self.aim(math.degrees(math.atan2(dx,-dz)),pitch,turn)
        distance=math.hypot(dx,dz)
        if run and distance>.7:
            # Give the planted character a step to turn before accelerating.
            self.s.key("W",True)
            try:
                self.record(5)
                feet=self.s.state()["feet"]
                distance=math.hypot(x-feet[0],z-feet[2])
                self.hold([340],round(distance*30/4))
            finally:
                self.s.key("W",False)
        else:
            self.hold(["W"],round(distance*30/1.6))
        self.record(4)
        after=self.s.state()["feet"]
        if math.hypot(x-after[0],z-after[2])>.16:
            self.s.photo("travel-stop")
            raise ValueError(f"Missed waypoint {x}, {z} at {after}")
        print("Mark",self.frame,*[round(v,3) for v in after],flush=True)

    def close(self):
        if not self.encoder:
            print("Rehearsed",self.frame,"frames",flush=True)
            return
        try:
            self.encoder.stdin.close()
        finally:
            result=self.encoder.wait(timeout=60)
        if result:
            raise RuntimeError(f"Encoder stopped with status {result}")
        print(self.target,self.frame,"frames",flush=True)

def panorama(s,take):
    descend(s)
    s.to(1.196,0)
    s.look(-90,7)
    s.step(37)
    s.tap(291)
    take.record(63)
    take.press("E",74)
    take.press("1",62)
    take.press(291,33)
    take.press("2",74)
    take.press("3",73)
    take.press("4",92)
    take.press(291,22)
    take.press("6",47)
    take.press(291,77)
    take.press("1",70)
    take.press("2",69)
    take.press("3",78)
    take.press("4",88)
    take.press(256,88)

def surge(s,take):
    s.tap(HABITAT_KEY)
    s.tap("2")
    s.tap("H")
    s.tap("K")
    s.tap("F")
    s.step(23)
    s.tap("F")
    s.step(1150)
    assert s.state()["habitat"]["head"]>36
    take.record(65)
    s.tap("3")
    s.select_lens(8)
    assert s.state()["lens"]==8
    take.record(37)
    take.press(291,54)
    take.press("O",55)
    r=s.state()["responder"]
    assert r["lean"]>.9 and r["drift"]>2.
    take.press(262,152)
    assert s.state()["responder"]["drift"]>4.
    take.press("2",59)
    take.press("R",25)
    take.press("3",6)
    if s.state()["lens"]!=9:
        s.select_lens(9)
    take.press(291,174)
    assert s.state()["responder"]["state"]=="Ready"
    assert not s.state()["habitat"]["drill"]

def immersion(s,take):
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
    s.tap(HABITAT_KEY)
    s.tap("F")
    s.step(26)
    s.tap("F")
    s.tap(256)
    take.record(198)
    take.aim(180,-8,86)
    take.record(96)
    assert s.state()["habitat"]["swim"]>.93
    take.press("X",49)
    take.hold([341],76)
    assert s.state()["habitat"]["submerged"]
    s.key(341,True)
    take.aim(133,21,41)
    take.aim(180,-4,43)
    take.press("X",18)
    s.key(341,False)
    take.hold([32],66)
    take.record(21)
    take.hold([340,"W"],80)
    take.record(49)
    s.tap(HABITAT_KEY)
    s.tap("R")
    s.tap(256)
    take.record(160)
    assert s.state()["habitat"]["volume"]<.05

def tanks(s,take):
    """Reproduce the tank corner sweep with both input sampling frequencies."""
    lift_to(s,"3","nine")
    s.to(44.62,0)
    # Repeat the observed bounce with the camera just past the narrow
    # divider. Keep the body facing the same way throughout the sweep.
    s.look(-4.83,0)
    s.step(90)
    start=s.state()["feet"]
    take.record(15)
    for rate,seconds in [(-240,1.5),(120,3),(-240,1.5),(240,1.5)]:
        def turn(tick=1):
            s.cursor[0]+=math.radians(rate)*tick/(60*.0025)
            s.call("cursor",x=s.cursor[0],y=s.cursor[1])
        s.key(342,True)
        try:
            if take.frame<155:
                take.record(round(30*seconds),per_tick=turn)
            else:
                take.record(round(30*seconds),lambda _:turn(2))
        finally:
            s.key(342,False)
        take.record(30)
        assert math.dist(start,s.state()["feet"])<.015
    take.record(10)


def desk(s,take):
    """The physical switches control a live flood exercise."""
    s.to(21,0)
    s.to(33.71,0)
    s.look(90,-6)
    s.step(42)
    take.record(31)
    take.press("Q",43)
    assert s.state()["terminal"]=="Desk"
    s.cursor=desk_point(s,0)
    def press(index,hold):
        start=list(s.cursor)
        target=desk_point(s,index)
        def move(f):
            u=f*f*(3.-2.*f)
            s.cursor=[start[i]+(target[i]-start[i])*u for i in range(2)]
            s.call("cursor",x=s.cursor[0],y=s.cursor[1])
        take.record(11,move)
        take.record(8)
        s.call("mouse_button",button=0,down=True)
        take.record(3)
        s.call("mouse_button",button=0,down=False)
        take.record(hold)
    press(3,28)
    press(7,17)
    press(20,24)
    press(23,24)
    press(21,29)
    press(21,65)
    assert s.state()["habitat"]["filling"]
    press(10,27)
    press(26,35)
    press(15,37)
    press(22,87)
    press(32,31)
    s.select_lens(8)
    take.press(291,80)
    take.press("Q",36)
    assert s.state()["terminal"]=="Desk"
    press(39,85)
    take.press("Q",39)
    assert s.state()["terminal"]=="Closed" and s.state()["habitat"]["volume"]<.05


def stairs(s,take):
    """Walk from deck 09 to 05 including a moving free-look pan through the cut."""
    lift_to(s,"3","upper")
    s.to(25.18,0)
    s.look(180,-9)
    s.step(35)
    take.record(24)
    take.travel(25.18,4.21,turn=0)
    take.aim(180,-17,17)
    take.travel(25.18,9.91,turn=0)
    take.travel(27.64,9.91,-12,32)
    take.travel(27.64,4.21,-18,32)
    take.aim(-90,-10,36)
    s.photo("start-pan")
    s.key("W",True)
    try:
        take.record(5)
        s.key(342,True)
        take.aim(45,-6,39)
        end=s.photo("finish-pan")
        assert 39<math.degrees(end["viewYaw"])<50
        assert abs(end["feet"][1]-8.)<.1 and abs(end["feet"][2]-4.21)<.18
        take.record(2)
    finally:
        s.key("W",False)
        s.key(342,False)
    take.record(31)
    take.travel(25.18,9.91,-17,35)
    take.travel(27.64,9.91,-10,33)
    take.travel(27.64,4.21,-16,34)
    take.travel(27.64,0,-5,20)
    take.aim(-90,-5,40)
    take.record(33)
    assert abs(s.state()["feet"][1]-4.)<.09

def relax(s,take):
    """Watch the mountain, night sky and a live view of Titan from a real seat."""
    lift_to(s,"1","lower")
    s.to(5.84,0)
    s.look(-90,5)
    s.tap(291)
    take.record(24)
    take.travel(-1.18,0,turn=0)
    take.travel(-1.18,-4.341,-13,45)
    take.aim(85,-15,36)
    take.press("E",123)
    assert s.state()["resting"]
    take.press(HABITAT_KEY,43)
    take.press("6",46)
    take.press("2",68)
    take.press(256,72)
    take.press("X",57)
    take.press(HABITAT_KEY,19)
    take.press(291,13)
    take.press("3",63)
    take.press("4",78)
    take.press("7",106)
    take.press("8",65)
    take.press("8",64)
    take.press("8",67)
    take.press(256,51)
    assert s.state()["resting"] and s.state()["panorama"]["live"]

def transit(s,take):
    """A continuous walk through the bridge portal to the upper level."""
    s.look(-90,-7)
    s.step(52)
    take.record(23)
    take.press("L",55)
    take.aim(88,-6,64)
    take.travel(21,0,-6,15)
    take.aim(179.8,-2,38)
    take.travel(21,5.12,-1,9)
    take.record(16)
    take.press("3",52)
    take.aim(226,0,42)
    take.aim(357,-6,61)
    take.record(31)
    assert abs(s.state()["feet"][1]-20)<.04
    take.travel(21,0,-6,12)
    take.aim(-90,-6,43)
    take.travel(10.74,0,-5,12,run=True)
    take.travel(10.74,5.76,4,39)
    take.press("X",38)
    take.aim(148,13,49)
    take.aim(208,4,89)
    take.record(16)

ROUTES={"desk":desk,"tanks":tanks,"panorama":panorama,"surge":surge,"immersion":immersion,"stairs":stairs,
        "relax":relax,"transit":transit}

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--ffmpeg",default="ffmpeg")
    p.add_argument("--rehearse",action="store_true",help="Check navigation without saving video")
    p.add_argument("--samples",nargs=3,type=int,metavar=("START","STOP","STRIDE"),
                   help="Keep rehearsal PNGs in this zero-based, half-open frame range")
    p.add_argument("--tag",default="reel-"+datetime.now().strftime("%Y%m%d-%H%M%S"))
    p.add_argument("--scene",choices=tuple(ROUTES),default="panorama")
    p.add_argument("--root",type=Path,default=ROOT)
    p.add_argument("--player",type=Path,default=ROOT/"bin/Release/Lumen.exe")
    p.add_argument("--size",default="1600x900")
    p.add_argument("--borderless",action="store_true")
    args=p.parse_args()
    if args.samples and (not args.rehearse or args.samples[0]<0 or
                         not args.samples[0]<args.samples[1]<=12000 or args.samples[2]<=0):
        p.error("Use --rehearse with 0 <= start < stop <= 12000 and a positive stride")
    game=Session(args.player,args.root,QA/args.tag,"1600x900" if args.borderless else args.size)
    try:
        if args.borderless:
            game.resize(*map(int,args.size.split("x")))
        reel=Recorder(game,None if args.rehearse else args.ffmpeg,args.scene,range(*args.samples) if args.samples else ())
        try:
            ROUTES[args.scene](game,reel)
        finally:
            reel.close()
    finally:
        game.close()
