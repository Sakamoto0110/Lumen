"""Furniture refit for the straight three-bay station on the bridge.

The immutable V2 artist export supplies the rig, moving parts, sockets and glass.
This pass builds only the cabinet, upholstery and paint. All coordinates are
local metres, Y up. Rebuild from source every time, never from a finished GLB.
"""
from __future__ import annotations
import argparse
from hashlib import sha256
from math import cos, sin, tau
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

from geometry import ROOT, FONT, Geometry, GLB, Face, Finish, X, Y, Z, norm, add, sub, mul, cross, rgb, publish, read_glb

SOURCE = ROOT / "assets/cdc_console_v2"
STEM = "cdc-console-v2"
SPARE = "-chair"
MATERIALS = {
    "graphite": Finish("#242b32", 0, .25, .56),
    "recess": Finish("#0b1117", 0, .04, .76),
    "lacquer": Finish("#37434c", 0, .28, .43),
    "aluminium": Finish("#899498", 0, .59, .38),
    "ceramic": Finish("#bbc1bb", 0, .16, .48),
    "oxide": Finish("#933332", 0, .22, .47),
    "rubber": Finish("#161b21", 0, .01, .82),
    "brass": Finish("#c0965a", 0, .53, .46),
    "task": Finish("#ffe2b6", .81, .03, .45),
    "ice": Finish("#a3d8de", .56, .02, .45),
}

# A lighter satin coating on the stationary console picks up the indirect
# light under the gallery. Keep the original rail chair's upholstery intact.
CASE = dict(MATERIALS, **{
    "graphite": Finish("#39454e", 0, .22, .51),
    "lacquer": Finish("#50616a", 0, .21, .44),
    "aluminium": Finish("#a6b2b1", 0, .46, .34),
    "ceramic": Finish("#d2d4c9", 0, .08, .46),
    "rubber": Finish("#232c36", 0, .07, .85),
    "oxide": Finish("#b5483f", 0, .18, .47),
    "brass": Finish("#dca870", 0, .44, .40),
})
# Table grain, type, fastening and slotted grille detail are drawn just once
# into an atlas. No translucent planes are needed to carry the ink.
class Transfers:
    def __init__(self):
        self.picture = Image.new("RGB", (2048, 1024), (27, 33, 39))
        self.draw = ImageDraw.Draw(self.picture)
        self.areas = {}
        self.px = self.py = 8
        self.line = 0

    def sheet(self, key, w, h, color):
        if self.px + w + 8 > 2048:
            self.px, self.py, self.line = 8, self.py + self.line + 10, 0
        x, y = self.px, self.py
        if y + h + 4 > 1024 or key in self.areas:
            raise ValueError(key)
        self.line = max(h, self.line)
        self.px += w + 10
        self.draw.rectangle((x-4, y-4, x+w+3, y+h+3), fill=color)
        self.areas[key] = (x / 2048, y / 1024, (x+w)/2048, (y+h)/1024)
        return x, y

    def text(self, xy, label, size, tint, anchor="lm"):
        font = ImageFont.truetype(str(FONT), size)
        self.draw.text(xy, label, font=font, fill=tint, stroke_width=int(size >= 34), anchor=anchor)

    def prepare(self):
        d = self.draw
        chalk, quiet, ember, graphite = "#dee1d8", "#97a8ae", "#e09a53", "#232c33"
        for index in range(3):
            x, y = self.sheet("bay"+str(index), 590, 102, graphite)
            d.rectangle((x, y, x+94, y+101), fill="#953b35")
            self.text((x+47, y+48), "0"+str(index+1), 51, chalk, "mm")
            self.text((x+121,y+33), "L U M E N", 34, chalk)
            self.text((x+123,y+78), "B R I D G E     /     0 5", 21, quiet)
            for j in range(4):
                offset = x+470+j*24
                d.polygon([(offset,y+69),(offset+17,y+69),(offset+30,y+32),(offset+13,y+32)],
                          fill=chalk if j > 1 else "#687880")
        x, y = self.sheet("print", 658, 266, "#273038")
        for j in range(2):
            d.line((x+26,y+23+j*220,x+631,y+23+j*220),fill="#5c6b73",width=3)
        self.text((x+29,y+71),"BRIDGE    /    L3",42,chalk)
        self.text((x+30,y+130),"F E D E R A T I O N    •    0 5",24,quiet)
        self.text((x+31,y+203),"TITAN     08    —    42",26,chalk)
        for i in range(34):
            a = x+385+i*7
            d.line((a,y+166,a,y+223),fill=quiet,width=2+(i*i)%5)
        for i in range(3):
            a = x+481+i*42
            d.polygon([(a,y+122),(a+29,y+122),(a+58,y+46),(a+29,y+46)],fill=ember)
        x,y = self.sheet("mesh",550,266,"#1c262e")
        for j in range(20):
            for i in range(39):
                a, b = x+6+14*i+j%2*7, y+7+j*13
                d.ellipse((a-4,b-3,a+4,b+6),fill="#43515b")
                d.ellipse((a-4,b-4,a+4,b+4),fill="#090f13")
        x,y = self.sheet("scale",650,90,"#10191f")
        for j in range(61):
            a = x+25+10*j
            d.line((a,y+66,a,y+(26 if j%10==0 else 41 if j%5==0 else 52)),fill=quiet,width=3)
        d.line((x+24,y+12,x+626,y+12),fill="#5b717e",width=3)
        x,y = self.sheet("seat",724,135,"#212931")
        self.text((x+362,y+47),"L U M E N",55,chalk,"mm")
        self.text((x+362,y+108),"D E C K    0 5     /     S E R I E S    0 2",22,quiet,"mm")
        x, y = self.sheet("slot",580,90,"#2e3942")
        for j in range(22):
            a = x+25+j*25
            d.rounded_rectangle((a,y+16,a+10,y+76),5,fill="#5f6c72")
            d.rounded_rectangle((a,y+13,a+10,y+73),5,fill="#10161d")
        x, y = self.sheet("weave",512,232,"#252c31")
        for k in range(-60, 515, 4):
            a, b = max(0,k), min(511, k+58)
            d.line((x+a,y+4*(a-k),x+b,y+4*(b-k)),fill="#30363b",width=2)
        x, y = self.sheet("bolt",110,110,"#313b43")
        for r, ink in [(54,"#141c22"),(46,"#889399"),(40,"#505b60"),(28,"#14191c")]:
            d.regular_polygon((x+55,y+55,r),6,rotation=30,fill=ink)
        return self

class Plane:
    def __init__(self, mesh, origin, u, v):
        self.mesh, self.origin = mesh, origin
        self.u, self.v, self.n = norm(u), norm(v), norm(cross(u, v))

    def p(self, x, y, out):
        return add(add(self.origin, mul(self.u, x)), add(mul(self.v, y), mul(self.n, out)))

    def ring(self, x, y, w, h, r, out):
        a,b = w/2,h/2
        r = max(.00001,min(r, a*.96, b*.96))
        return [self.p(x+i,y+j,out) for i,j in
                ((-a+r,-b),(a-r,-b),(a,-b+r),(a,b-r),(a-r,b),(-a+r,b),(-a,b-r),(-a,-b+r))]

    def join(self, outer, inner, mat):
        for i in range(len(inner)):
            self.mesh.quad(outer[i-1],outer[i],inner[i],inner[i-1],mat)

    def plate(self, x,y,w,h,out,mat,r=.012,bevel=.003,depth=None,edge=None):
        b = min(bevel, min(w,h)*.32)
        if depth is None:
            depth = max(.001, out+.001)
        lip = self.ring(x,y,w,h,r,out-b)
        if depth > b:
            self.join(self.ring(x,y,w,h,r,out-depth),lip,mat)
        if b > 0:
            inner = self.ring(x,y,w-b*2,h-b*2,max(.0001,r-b*.48),out)
            self.join(lip,inner,edge or mat)
            lip=inner
        self.mesh._face(lip,mat,normal=self.n)

    def surround(self,x,y,w,h,rim=.018,depth=.022):
        # An actual opening. No panel or decal crosses the existing glass.
        hx,hy=w+.016,h+.016
        outer=self.ring(x,y,hx+2*rim,hy+2*rim,.013,depth-.005)
        self.join(self.ring(x,y,hx+2*rim,hy+2*rim,.013,.001),outer,"graphite")
        lip=self.ring(x,y,hx+2*rim-.010,hy+2*rim-.010,.010,depth)
        self.join(outer,lip,"lacquer")
        inner=self.ring(x,y,hx+.009,hy+.009,.007,depth)
        self.join(lip,inner,"rubber")
        roll=self.ring(x,y,hx,hy,.004,depth-.004)
        self.join(inner,roll,"recess")
        self.join(roll,self.ring(x,y,hx,hy,.004,.001),"recess")

    def stripe(self, x,y,w,h,out,mat):
        self.mesh._face([self.p(x+i*w/2,y+j*h/2,out) for i,j in
                         ((-1,-1),(1,-1),(1,1),(-1,1))],mat,normal=self.n)

    def decal(self, x,y,w,h,out,name):
        u,v,a,b=self.mesh.transfers.areas[name]
        self.mesh._face([self.p(x+i*w/2,y+j*h/2,out) for i,j in
                         ((-1,-1),(1,-1),(1,1),(-1,1))],"print",((u,b),(a,b),(a,v),(u,v)),self.n)

    def screws(self, x,y,w,h,out,size=.016):
        for s in (-1,1):
            for t in (-1,1):
                self.decal(x+s*w/2,y+t*h/2,size,size,out,"bolt")


def cabinet(g):
    """Three serviceable cabinets sharing one continuous rail and sill."""
    wall = Plane(g,(0,1.040,-.42),X,(0,.740,-.160))
    incline = Plane(g,(0,.8,-.22),X,(0,.24,-.20))
    table = Plane(g,(0,.745,.22),X,(0,.055,-.44))
    base = Plane(g,(0,0,-.40),X,Y)
    front = Plane(g,(0,0,.20),X,Y)
    nose = Plane(g,(0,0,.216),X,Y)

    for i,x in enumerate((-2.8,0.,2.8)):
        # Stepped valance. Keep the centres of the seven existing panes clear.
        wall.plate(x,.741,2.79,.033,.047,"graphite",.012,.006)
        wall.plate(x,.747,2.75,.017,.048,"aluminium",.004,.002,depth=.005)
        wall.stripe(x,.743,2.71,.006,.049,"ceramic")
        wall.plate(x,.017,2.777,.028,.019,"recess",.006,.003)
        wall.stripe(x,.016,2.565,.005,.020,"aluminium")

        if i != 1:
            wall.plate(x,.637,.925,.143,.013,"graphite",.027,.006)
            wall.decal(x,.638,.606,.104,.014,"bay"+str(i))
            wall.screws(x,.637,.857,.081,.014)
            # The opening remains larger than the inset glass and bezel.
            for side in (-1,1):
                wall.plate(x+side*.439,.301,.024,.505,.017,"recess",.01,.004)
                wall.plate(x+side*.448,.301,.007,.435,.019,"aluminium",.002,.001)
            for y in (.046,.556):
                wall.plate(x,y,.873,.013,.015,"graphite",.004,.002)
        # A padded front lip, under-desk wash and recessed footwell.
        nose.plate(x,.700,2.776,.084,.005,"rubber",.023,.009,depth=.041)
        nose.plate(x,.687,2.612,.027,.008,"lacquer",.007,.003,depth=.012)
        nose.stripe(x,.691,2.579,.005,.009,"aluminium")
        nose.stripe(x,.662,2.448,.004,.008,"recess")
        nose.stripe(x,.669,.317,.006,.009,"brass")
        base.plate(x,.327,2.573,.565,.009,"graphite",.045,.01)
        base.plate(x,.322,2.422,.448,.021,"recess",.043,.009)
        for k in range(3):
            base.plate(x+(k-1)*.797,.318,.786,.424,.036,"lacquer",.034,.008,depth=.017)
            base.decal(x+(k-1)*.797,.383,.621,.094,.037,"slot")
            base.stripe(x+(k-1)*.797,.246,.68,.008,.037,"graphite")
            base.screws(x+(k-1)*.797,.318,.715,.342,.037)
        base.plate(x,.607,2.401,.043,.041,"graphite",.013,.004)
        base.plate(x,.605,2.252,.016,.043,"task",.004,.002,depth=.006)
        base.plate(x,.077,2.582,.088,.083,"rubber",.016,.009)
        base.plate(x,.091,2.486,.026,.086,"aluminium",.009,.004,depth=.007)
        # Small area for resting hands. No change to the picking plane.
        for side in (-1,1):
            a=x+side*1.012
            table.plate(a,.125,.600,.189,.009,"rubber",.031,.006)
            table.decal(a,.125,.542,.148,.0098,"weave")

    for sign in (-1,1):
        # Each outer wing has an armoured endcap and a darker return.
        a=sign*3.694
        wall.plate(a,.373,.875,.679,.017,"recess",.050,.006)
        wall.plate(a,.376,.855,.653,.032,"ceramic",.048,.010,depth=.018)
        wall.plate(a,.427,.668,.413,.040,"lacquer",.026,.005,depth=.012)
        wall.plate(a,.435,.602,.310,.043,"recess",.016,.004,depth=.007)
        wall.decal(a,.435,.570,.283,.044,"mesh")
        wall.screws(a,.376,.776,.578,.033,.021)
        wall.plate(a,.135,.555,.089,.035,"graphite",.012,.003,depth=.006)
        wall.decal(a,.135,.510,.066,.036,"scale")
        wall.stripe(a+sign*.371,.412,.014,.407,.033,"oxide")
        for j in range(5):
            wall.plate(a,.32+j*.057,.598,.019,.056,"graphite",.008,.003,depth=.014)
        b=sign*1.889
        wall.plate(b,.373,.871,.674,.017,"recess",.046,.006)
        wall.plate(b,.370,.842,.644,.025,"lacquer",.035,.009,depth=.013)
        wall.plate(b,.620,.730,.068,.038,"graphite",.014,.006,depth=.016)
        wall.stripe(b,.619,.608,.011,.039,"task")
        wall.plate(b,.398,.708,.301,.029,"recess",.018,.004,depth=.012)
        wall.stripe(b,.398,.665,.270,.030,"rubber")
        wall.decal(b,.151,.675,.098,.026,"slot")
        wall.screws(b,.372,.774,.568,.026)
        wall.stripe(b,.074,.581,.006,.026,"aluminium")

        for spine in (1.4,4.158):
            c=sign*spine
            wall.plate(c,.378,.078,.746,.051,"graphite",.016,.006)
            wall.plate(c,.381,.043,.727,.061,"aluminium",.014,.005,depth=.016)
            wall.plate(c,.435,.031,.511,.065,"oxide",.010,.002,depth=.007)
            incline.plate(c,.151,.078,.317,.035,"graphite",.010,.006)
            incline.plate(c,.157,.040,.268,.041,"aluminium",.008,.003,depth=.011)
            table.plate(c,.219,.077,.434,.022,"graphite",.016,.007)
            table.plate(c,.227,.044,.370,.026,"aluminium",.010,.004,depth=.010)
            u=sign*(1.4 if spine==1.4 else 4.114)
            front.plate(u,.351,.152,.670,.011,"graphite",.024,.007)
            front.plate(u,.363,.114,.586,.017,"ceramic",.019,.005,depth=.010)
            front.plate(u,.393,.076,.346,.023,"lacquer",.014,.003,depth=.007)
            front.stripe(u,.388,.026,.272,.024,"recess")
            front.plate(u,.127,.10,.032,.023,"oxide",.006,.003,depth=.008)
            front.plate(u,.047,.158,.086,.019,"rubber",.013,.005)
            for y in (.190,.605):
                front.decal(u,y,.022,.022,.018,"bolt")
    # Four open collars around the existing central glass. A narrow joint
    # separates the two main panes without adding a new interactive area.
    wall.surround(-.470,.300,.880,.495)
    wall.surround(.400,.300,.500,.500)
    wall.surround(0,.660,1.600,.070,.014)
    incline.surround(0,.155,.520,.260,.012,.024)
    wall.plate(.060,.300,.103,.547,.016,"graphite",.012,.005)
    wall.plate(.060,.302,.041,.460,.019,"rubber",.009,.004,depth=.006)
    wall.stripe(.060,.309,.007,.407,.020,"aluminium")
    for y in (.054,.545):
        wall.decal(.060,y,.024,.024,.017,"bolt")
    for x,w in ((-.470,.773),(.4,.394)):
        wall.stripe(x,.571,w,.003,.023,"aluminium")
    # Shallow instrument brow below the continuous sill.
    wall.plate(0,.715,1.693,.019,.061,"graphite",.008,.004)
    wall.stripe(0,.717,1.620,.004,.062,"aluminium")
    # Asymmetric centre wings follow the two different-sized glass panes.
    for x,w in ((-1.151,.373),(1.019,.633)):
        wall.plate(x,.316,w,.558,.014,"recess",.024,.006)
        wall.plate(x,.313,w-.024,.534,.023,"lacquer",.021,.005,depth=.012)
        wall.screws(x,.313,w-.077,.483,.024)
        glass=.266 if x<0 else .528
        wall.plate(x,.359,glass+.028,.381,.034,"recess",.017,.006,depth=.014)
        wall.stripe(x,.359,glass,.352,.035,"rubber")
        wall.stripe(x,.103,w-.146,.010,.024,"oxide")
    wall.decal(1.019,.144,.394,.061,.025,"bay1")
    wall.decal(-1.151,.146,.229,.033,.025,"scale")
    for x,w in ((-1.118,.442),(1.118,.442)):
        wall.plate(x,.665,w,.091,.017,"graphite",.013,.004)
        wall.plate(x,.665,.416,.072,.020,"recess",.007,.002,depth=.005)
        wall.stripe(x,.665,.407,.064,.021,"rubber")
    # Instrument surrounds and the hand rests stay outside the glass.
    for a,w in ((-3.683,.824),(-2.850,.797),(-1.917,.819),(-.912,.828),
                (.912,.828),(1.917,.819),(2.610,.448),(3.911,.370)):
        incline.plate(a,.154,w,.264,.010,"recess",.019,.004)
        incline.plate(a,.154,w-.016,.241,.017,"lacquer",.015,.004,depth=.010)
        incline.screws(a,.154,w-.074,.187,.018,.014)
        if abs(a)<1:
            # Pull the lower panels inboard to keep the bottom corners in
            # the seated 60-degree, 16:9 frustum, including their margins.
            hand=-1 if a<0 else 1
            incline.plate(hand*.826,.155,.594,.175,.022,"recess",.013,.003,depth=.008)
            incline.stripe(hand*.826,.155,.571,.154,.023,"rubber")
            incline.plate(hand*1.216,.155,.137,.171,.022,"graphite",.012,.004,depth=.008)
            incline.decal(hand*1.216,.155,.111,.143,.023,"mesh")
            for j in (-1,0,1):
                incline.stripe(hand*1.216,.155+j*.042,.112,.008,.024,"lacquer")
        elif abs(a)>3:
            incline.decal(a,.154,w-.132,.152,.018,"mesh")
            for k in range(3):
                incline.plate(a,.103+k*.054,w-.102,.014,.026,"graphite",.004,.002,depth=.010)
        elif abs(a)>2.80:
            incline.decal(a,.154,.388,.158,.018,"print")
        else:
            incline.decal(a,.155,w-.141,.117,.018,"slot")
            incline.stripe(a,.065,w-.187,.006,.018,"aluminium")

    # Recessed end panels and task lighting. The display surfaces sit 59 mm
    # off the wall. The existing louvres remain visible in the classic layout.
    for side in (-1,1):
        x=3.694*side
        wall.surround(x,.433,.652,.382,.018,.056)
        wall.stripe(x,.672,.568,.007,.035,"brass")
        wall.stripe(x,.078,.582,.008,.036,"graphite")
        wall.stripe(x,.078,.487,.004,.037,"ice")
        wall.stripe(1.118*side,.716,.391,.004,.026,"aluminium")
        wall.stripe(1.118*side,.605,.391,.006,.026,"brass")
        wall.stripe(1.422*side,.431,.004,.418,.063,"ice")
        # Two spring-loaded banks beside the touch panel. Key travel and
        # key legends are drawn at runtime together with the live glass.
        x=side*.368
        incline.plate(x,.211,.168,.196,.025,"graphite",.011,.002,depth=.014)
        incline.plate(x,.211,.157,.183,.028,"rubber",.010,.003,depth=.005)
        incline.stripe(x,.093,.132,.004,.019,"aluminium")
        for i in range(3):
            incline.stripe(x+(i-1)*.033,.068,.024,.006,.020,"brass" if i==1 else "graphite")
        wall.plate(side*.858,.659,.036,.084,.020,"lacquer",.008,.003)
        wall.decal(side*.858,.658,.022,.022,.021,"bolt")
        # Warm light on the writing surface, cool edge at the sill.
        table.stripe(side*1.012,.232,.491,.007,.012,"task")
        table.stripe(side*1.012,.245,.507,.005,.012,"brass")
        for i in range(4):
            table.stripe(side*(.875+i*.092),.037,.061,.004,.010,"aluminium")
    for x in (-3.683,-2.850,-1.917,1.917,2.610,3.911):
        w=.288 if x>3 else .421 if x>2 else .780
        incline.plate(x,.154,w,.203,.025,"graphite",.012,.003,depth=.010)
        incline.plate(x,.154,w-.022,.159,.029,"rubber",.010,.004,depth=.007)
        incline.stripe(x,.245,w-.066,.006,.026,"aluminium")
        incline.stripe(x,.061,w-.066,.007,.026,"brass")
        for s in (-1,1):
            incline.decal(x+s*(w/2-.013),.245,.014,.014,.027,"bolt")
    for x in (-3.935,-3.683,-3.431,-3.147,-2.957,-2.743,-2.553,-2.169,-1.917,-1.665,
              1.665,1.917,2.169,2.495,2.725,3.911):
        width=.179 if -3.2<x<-2.5 else .219
        incline.plate(x,.154,width,.135,.036,"lacquer",.011,.003,depth=.010)
        incline.stripe(x,.154,width-.010,.124,.037,"recess")
    # A two-tone brow casts a narrow line of warm light on the main glass.
    wall.stripe(0,.706,1.462,.004,.062,"task")
    for s in (-1,1):
        wall.stripe(s*.788,.706,.051,.004,.062,"brass")
        for center,w in ((.826,.562),(1.889,.566)):
            wall.stripe(s*center,.029,w,.005,.020,"aluminium")

    # Exposed sides, in cabinet coordinates. Keep all side details inside
    # the 8.4 m span by using the existing end planes as datum.
    for s in (-1,1):
        side=Plane(g,(s*4.2,0,-.206),mul(Z,-s),Y)
        side.stripe(0,.316,.682,.474,.0004,"graphite")
        side.decal(0,.318,.524,.217,.001,"mesh")
        side.stripe(0,.625,.711,.016,.001,"oxide")
        side.screws(0,.314,.630,.407,.001)


def chair(g):
    """Back shell and cushion seams follow the existing moving carriage."""
    back=Plane(g,(0,0,.32),X,Y)
    back.plate(0,.792,.550,.611,.018,"rubber",.058,.014)
    back.plate(0,.804,.491,.568,.030,"ceramic",.055,.009,depth=.017)
    back.plate(0,.800,.399,.480,.044,"graphite",.039,.009,depth=.021)
    back.decal(0,.970,.329,.061,.045,"seat")
    back.decal(0,.843,.326,.134,.045,"mesh")
    back.screws(0,.801,.340,.422,.045)
    for k in range(3):
        back.plate(0,.791+k*.043,.351,.014,.054,"lacquer",.005,.002,depth=.012)
    back.plate(0,.678,.267,.087,.061,"lacquer",.026,.006,depth=.020)
    back.stripe(0,.678,.214,.021,.062,"oxide")
    back.plate(0,1.092,.448,.056,.018,"rubber",.020,.008,depth=.074)
    for s in (-1,1):
        side=Plane(g,(s*.28,0,.007),mul(Z,-s),Y)
        side.plate(0,.443,.50,.079,.012,"graphite",.02,.007)
        side.stripe(0,.442,.43,.010,.013,"aluminium")
        side.plate(-.281*s,.792,.098,.607,.010,"rubber",.034,.007)
        side.stripe(-.281*s,.823,.012,.424,.011,"oxide")
        g.rod((.272*s,.486,.259),(.301*s,.486,.259),.053,"aluminium",sides=12)
        g.rod((.301*s,.486,.259),(.308*s,.486,.259),.038,"graphite",sides=12)
        g.rod((.308*s,.486,.259),(.309*s,.486,.259),.012,"brass",sides=8)
        g.box((.189*s,.068,0),(.039,.09,.381),"rubber",bevel=.01)
    inward=Plane(g,(0,0,.26),mul(X,-1),Y)
    for k in range(5):
        inward.plate(0,.552+k*.118,.543,.113,.032,"rubber",.026,.014)
    for y,r,h,mat in ((.110,.109,.076,"graphite"),(.189,.081,.134,"lacquer"),
                     (.271,.066,.117,"aluminium"),(.357,.107,.068,"graphite"),(.388,.141,.025,"rubber")):
        g.cyl((0,y,0),r,h,mat,sides=16)
    g.box((0,.393,0),(.529,.021,.491),"graphite",bevel=.052)


def construct(suffix="", source=SOURCE):
    path=source / (STEM+suffix+".glb")
    doc,data=read_glb(path)
    if len(doc["scenes"][0]["nodes"])!=1 or doc.get("textures"):
        raise ValueError("Unexpected source edition")
    mesh=Geometry("Bridge case")
    mesh.transfers=Transfers().prepare()
    (chair if suffix else cabinet)(mesh)
    finishes_by_name=MATERIALS if suffix else CASE
    finishes={"Console_Bench":"graphite","Console_Module":"lacquer","Console_Panel":"rubber",
              "Screen_Bezel":"graphite","Rail":"aluminium","Chair":"rubber"}
    for mat in doc["materials"]:
        paint=finishes.get(mat["name"])
        if paint:
            finish=finishes_by_name[paint]
            mat["pbrMetallicRoughness"].update(baseColorFactor=[*rgb(finish.tint),1.],
                metallicFactor=finish.metal,roughnessFactor=finish.rough)
    # Preserve every original buffer byte, frame, node index, and extras entry.
    # A single untagged child contains all non-interactive primitives.
    result=GLB(mesh.name)
    result.doc=doc
    result.bin=bytearray(data)
    root=doc["scenes"][0]["nodes"][0]
    doc["nodes"][root]["children"].append(len(doc["nodes"]))
    doc["nodes"].append(dict(name="Trim_Carriage" if suffix else "Trim_Frame",mesh=len(doc["meshes"])))
    doc["meshes"].append(dict(primitives=[]))
    atlas=result.image(mesh.transfers.picture)
    for key, faces in sorted(mesh.faces.items()):
        if key=="print":
            result.add("Cabinet stamps",faces,Finish("#ffffff",0,.07,.63),atlas)
        else:
            result.add("Cabinet "+key,faces,finishes_by_name[key])
        # GLB.add normally exports one mesh per file. Transfer this material
        # batch to the new child, leaving the source primitives untouched.
        doc["meshes"][-1]["primitives"].append(doc["meshes"][0]["primitives"].pop())
    doc["asset"]["generator"]="Lumen / straight bridge furniture / "+("1" if suffix else "2")
    tris=sum(len(face.vertices)-2 for faces in mesh.faces.values() for face in faces)
    if tris>15000 or len(mesh.faces)>12:
        raise RuntimeError((tris,len(mesh.faces)))
    return result.bytes(), tris, len(mesh.faces)


def rebuild(output=ROOT/"models", source=SOURCE, check=False):
    staged=[]
    for suffix in ("", SPARE):
        path=output/(STEM+suffix+".glb")
        if path.resolve().parent in (SOURCE.resolve(),source.resolve()):
            raise ValueError("Do not overwrite a source edition")
        blob,tris,batches=construct(suffix,source)
        if check:
            if path.read_bytes()!=blob:
                raise RuntimeError("Runtime furniture is stale: "+str(path))
        else:
            if path.exists() and path.read_bytes() not in (blob,(source/path.name).read_bytes()):
                old,_=read_glb(path)
                if not old["asset"].get("generator","").startswith("Lumen / straight bridge furniture /"):
                    raise RuntimeError("Refusing to overwrite an unknown edition: "+str(path))
        staged.append((path,blob,tris,batches))
    if sum(entry[2] for entry in staged)>15000:
        raise RuntimeError("Combined furniture triangle budget exceeded")
    for path,blob,tris,batches in staged:
        if not check:
            publish(path,blob)
        print(f"{path.name}  +{tris} triangles  {batches} batches  {len(blob):,} bytes  {sha256(blob).hexdigest()[:12]}")


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output",type=Path,default=ROOT/"models")
    parser.add_argument("--source",type=Path,default=SOURCE,help="Raw V2 assembly and carriage")
    parser.add_argument("--check",action="store_true")
    args=parser.parse_args()
    rebuild(args.output,args.source,args.check)
