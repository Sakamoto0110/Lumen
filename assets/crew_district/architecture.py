"""Federation panel kit, demountable partitions and circulation core."""
from math import ceil, sin, cos, pi
from geometry import add, sub, mul, offset, facing_normal, FACING, Y, Geometry, ROOT

# X grows towards the bow, Z towards starboard. Every side points into the room.
class Wall:
    def __init__(self, g, base, facing):
        self.g, self.base, self.facing = g, base, facing
        self.u = FACING[facing][0]
        self.n = facing_normal(facing)
        self.flip = abs(self.n[0]) == 1

    def at(self, x,y,z):
        return offset(add(self.base,(0,y,0)),self.u,x,self.n,z)

    def box(self,x,y,z,w,h,d,mat,solid=False,bevel=0):
        self.g.box(self.at(x,y,z), (d,h,w) if self.flip else (w,h,d),mat,solid=solid,bevel=bevel)

    def hit(self,x,y,z,w,h,d):
        self.g.block(self.at(x,y,z),(d,h,w) if self.flip else (w,h,d))

    def text(self,label,x,y,z,h,mat="lamp",limit=None):
        self.g.text(label,self.at(x,y,z),h,mat,self.facing,max_width=limit)

    def strip(self,x,width,profile,mat):
        self.g.extrude([self.at(x-width/2,y,z) for y,z in profile],mul(self.u,width),mat)

    def route(self,x,y,z,direction,mat,scale=1):
        # A vector chevron rather than a font-dependent symbol.
        u,v={"left":(-1,0),"right":(1,0),"up":(0,1),"down":(0,-1)}[direction]
        def point(a,b):
            return self.at(x+scale*(u*a-v*b),y+scale*(v*a+u*b),z)
        for sign in (1,-1):
            coords=[(-.134,.165*sign),(-.015,.165*sign),(.15,0),(.03,0)]
            if sign>0:
                coords.reverse()
            self.g._face([point(*p) for p in coords],mat)

    def sign(self, x, y, z, width, label, code, color, arrow=None):
        self.box(x,y,z, width,.56,.068,"graphite",bevel=.035)
        self.box(x,y,z+.037,width-.06,.49,.012,"black")
        self.box(x-width/2+.34,y,z+.048,.56,.48,.011,color)
        self.text(code,x-width/2+.34,y,z+.057,.2,"lamp",.46)
        self.text(label,x+(.09 if arrow else .3),y,z+.052,.195,"lamp",width-(1.28 if arrow else .86))
        if arrow:
            self.route(x+width/2-.25,y,z+.056,arrow,"lamp",.83)

    def panel(self, start, end, height, style="standard", solid=True, base=0):
        span = end-start
        if span<=.005:
            return
        mid = (start+end)/2
        warm = style=="living"
        corridor = style=="spine"
        service = style=="service"
        skin = "porcelain" if warm else "cloud" if service else "mist"
        accent = "oak" if warm else "red"
        self.box(mid,base+height*.5,-.077,span,height,.146,"graphite")
        if solid:
            self.hit(mid,base+height*.5,-.02,span,height,.14)
        nx = max(1,round(span/(1.85 if corridor else 2.3)))
        ny = max(1,round(height/3.94))
        pw,ph = span/nx,height/ny
        for j in range(ny):
            floor=base+j*ph
            for i in range(nx):
                at=start+(i+.5)*pw
                self.box(at,floor+.5*ph,.011,pw-.016,ph-.028,.035,skin)
                if ph<2.6 or pw<.32:
                    continue
                self.box(at,floor+.54,.042,pw-.021,.77,.048,"alloy" if service else "silver" if not warm else "walnut")
                self.box(at,floor+.54,.069,pw-.048,.67,.01,"steel" if service else "cloud" if not warm else "oak")
                self.box(at,floor+1.87,.034,pw-.07,1.59,.018,"ivory" if not service else "mist")
                if pw>1.1:
                    for sign in (-1,1):
                        self.box(at+sign*(pw/2-.16),floor+.75,.079,.12,.023,.014,"graphite")
                        self.box(at+sign*(pw/2-.16),floor+2.54,.047,.088,.018,.015,"alloy")
            if ph<2.6:
                continue
            for y,h,d,mat in ((.095,.19,.132,"graphite"),(.205,.027,.137,"warm" if warm else "ice"),
                              (.979,.068,.097,accent),(1.023,.017,.088,accent),
                              (ph-.53,.145,.121,"graphite"),(ph-.6,.03,.136,accent)):
                self.box(mid,floor+y,d*.5,span,h,d,mat)
            if corridor:
                self.strip(mid,span,[(floor,.02),(floor,.34),(floor+.32,.04),(floor+.32,.02)],"steel")
                self.strip(mid,span,[(floor+ph-.66,.02),(floor+ph,.685),(floor+ph,.02)],"silver")
                self.box(mid,floor+ph-.21,.48,span,.075,.062,"lamp")
                if solid:
                    self.hit(mid,floor+.14,.11,span,.28,.26)

    def jamb(self, center, width, height, label=None, code="05", color="red", small=False):
        for s in (-1,1):
            x=center+s*(width/2+.11)
            self.box(x,height/2,.057,.22,height+.036,.194,"graphite",bevel=.023)
            self.box(x+s*.015,height/2,.161,.154,height-.07,.03,"silver")
            self.box(x+s*.015,.31,.182,.16,.56,.04,"steel")
            self.box(x-s*.041,1.48,.187,.034,1.32,.024,"ice")
            self.box(x+s*.025,height-.18,.186,.14,.26,.024,color)
        self.box(center,height+.112,.068,width+.44,.226,.24,"graphite",bevel=.035)
        self.box(center,height+.059,.193,width-.32,.045,.026,"lamp")
        self.box(center+width/2+.40,1.25,.145,.23,.44,.112,"graphite",bevel=.031)
        self.box(center+width/2+.40,1.30,.205,.18,.24,.016,"glass")
        self.box(center+width/2+.40,1.11,.206,.135,.022,.018,"green")
        self.text(code,center+width/2+.4,1.3,.217,.074,"ice",.155)
        if label:
            self.sign(center,height+.49 if not small else height+.35,.165,width+.88,label,code,color)

def wall(g,base,facing,span,height,style="standard",openings=(),solid=True):
    w = Wall(g,base,facing)
    cursor=-span/2
    for at,width,h in sorted(openings):
        if at-width*.5 < cursor-1e-5 or h>height or at+width*.5>span/2+.001:
            raise ValueError((base,span,at,width,h,cursor))
        w.panel(cursor,at-width/2,height,style,solid)
        w.panel(at-width/2,at+width/2,height-h,style,solid,h)
        cursor=at+width/2
    w.panel(cursor,span/2,height,style,solid)
    return w

def floor_grid(g,x1,x2,z1,z2,h,style="standard",roof=True):
    w,d=x2-x1,z2-z1
    cx,cz=(x1+x2)/2,(z1+z2)/2
    warm = style=="living"
    nx,nz=max(1,round(w/2)),max(1,round(d/2))
    a,b=w/nx,d/nz
    g.box((cx,-.090,cz),(w,.15,d),"graphite")
    g.block((cx,-.077,cz),(w,.154,d))
    if roof:
        g.box((cx,h+.051,cz),(w,.14,d),"graphite")
        g.block((cx,h+.04,cz),(w,.14,d))
    for i in range(nx):
        for j in range(nz):
            x=x1+(i+.5)*a
            z=z1+(j+.5)*b
            mat = "alloy" if style=="spine" else "slate" if style=="service" else "steel"
            if warm:
                mat="oak" if (i+j)%3==0 else "walnut"
            g.box((x,-.014,z),(a-.016,.028,b-.016),mat,bevel=.036)
            if roof:
                g.box((x,h-.025,z),(a-.026,.048,b-.026),"ivory" if warm else "cloud",bevel=.044)
            if not warm and min(a,b)>1.25:
                for s in [-1,1]:
                    g.box((x+s*(a/2-.1),.001,z+b*.5-.136),(.031,.004,.154),"graphite")

def room(g,w,d,h,exits,style="standard",height=2.48,opening=2.4):
    floor_grid(g,-w/2,w/2,-d/2,d/2,h,style)
    layout = {"+x":((-w/2,0,0),d), "-x":((w/2,0,0),d),
              "+z":((0,0,-d/2),w), "-z":((0,0,d/2),w)}
    for face,(pos,length) in layout.items():
        gate = face in exits
        side = wall(g,pos,face,length,h,style,[(0,opening,height)] if gate else [])
        if gate:
            code,label=exits[face]
            side.jamb(0,opening,height,label,code,"teal" if style=="living" else "red")
        for sign in (-1,1):
            side.box(sign*(length/2-.31),h*.5,.17,.46,h,.36,"graphite",bevel=.125)
            side.box(sign*(length/2-.31),h*.5,.35,.14,h-.52,.022,"brass" if style=="living" else "silver")
            side.box(sign*(length/2-.31),2.16,.37,.119,1.6,.028,"warm" if style=="living" else "ice")
        side.box(0,h-.23,.175,length,.35,.281,"steel")
        side.box(0,h-.355,.317,length-.66,.053,.056,"warm" if style=="living" else "lamp")
    for sx in (-1,1):
        for sz in (-1,1):
            g.block((sx*(w/2-.28),h/2,sz*(d/2-.28)),(.56,h,.56))
    for i in range(max(2,round(d/4))):
        z=(i+.5)*d/max(2,round(d/4))-d/2
        g.box((0,h-.133,z),(w-1,.18,.43),"steel",bevel=.09)
        g.box((0,h-.23,z),(w-1.42,.035,.23),"warm" if style=="living" else "lamp",bevel=.079)
        for s in (-1,1):
            g.box((s*(w/2-.69),h-.16,z),(.46,.29,.53),"graphite",bevel=.065)

def threshold(g,base,face,width,height,depth=.32):
    w=Wall(g,base,face)
    w.box(0,-.056,0,width,.112,depth+.05,"graphite")
    w.hit(0,-.077,0,width,.154,depth+.01)
    w.box(0,height+.045,0,width,.09,depth+.015,"slate")
    w.hit(0,height+.048,0,width,.096,depth+.02)
    for s in [-1,1]:
        w.box(s*(width*.5+.056),height*.5,0,.112,height,depth+.023,"rubber")
        w.hit(s*(width*.5+.05),height*.5,0,.1,height,depth+.043)
        w.box(0,.002,s*(depth/2-.03),width,.006,.022,"brass")

def door_leaf(g,hand):
    """Local 1 x 1 m leaf. Scale the X and Y axes to the opening in main.scene."""
    g.box((0,0,0),(.999,1,.089),"graphite",bevel=.016)
    for s,side in [(1,"+z"),(-1,"-z")]:
        w=Wall(g,(0,0,0),side)
        w.box(0,0,.047,.973,.985,.022,"mist")
        w.box(.11*hand*s,.141,.061,.647,.581,.011,"ivory")
        w.box(.11*hand*s,-.282,.061,.647,.20,.011,"silver")
        w.box(-.303*hand*s,0,.061,.071,.967,.015,"red")
        w.box(-.409*hand*s,.084,.063,.055,.352,.021,"rubber")
        w.box(-.409*hand*s,.084,.075,.021,.305,.01,"cyan")
        w.box(.1*hand*s,-.424,.065,.717,.064,.024,"steel")
        for i in range(3):
            w.box((.26+i*.052)*hand*s,.39,.071,.026,.021,.011,"alloy")
        # Horizontal chevrons pulled back toward the door pockets.
        for k in range(2):
            for sign in (1,-1):
                pts=[(-.08,.042*sign),(.01,.042*sign),(.115,0),(.025,0)]
                if sign*s*hand>0:
                    pts.reverse()
                g._face([w.at((a+.021+k*.163)*s*hand,.087+b,.072) for a,b in pts],"red")

def corridor(g,lower):
    # Both decks use the same circulation landmarks. No prop narrows a doorway.
    x1,x2=(15.2,29.0) if lower else (16.20,30.20)
    mid=(x1+x2)*.5
    deck="00" if lower else "05"
    floor_grid(g,x1,x2,-2.7,2.7,3.81,"spine")
    left=wall(g,(mid,0,-2.7),"+z",x2-x1,3.81,"spine",[(24-mid,2.4,2.48)])
    left.jamb(24-mid,2.4,2.48,"CABIN B" if lower else "SERVICE",deck,"teal" if lower else "red")
    # -Z faces reverse the local horizontal axis.
    right=wall(g,(mid,0,2.7),"-z",x2-x1,3.81,"spine",[(mid-21,2.4,2.48),(mid-26.42,4.36,2.91)])
    right.jamb(mid-21,2.4,2.48,"LIFT   A",deck,"blue")
    right.sign(mid-26.42,3.18,.125,3.52,"STAIRS" if lower else "00  STAIRS  09",deck,"teal","up" if lower else None)
    for s in (-1,1):
        right.box(mid-26.42+s*2.24,1.42,.092,.10,2.84,.15,"teal")
        right.box(mid-26.42+s*2.24,1.7,.177,.045,1.91,.034,"green")
    left_gate=wall(g,(x1,0,0),"+x",5.4,3.81,"spine",[(0,2.4,2.48)] if lower else [(0,2,2.2)])
    left_gate.jamb(0,2.4 if lower else 2,2.48 if lower else 2.2,"COMMONS" if lower else "BRIDGE",deck,"teal" if lower else "red")
    fore_gate=wall(g,(x2,0,0),"-x",5.4,3.81,"spine",[(0,2.4,2.48)])
    fore_gate.jamb(0,2.4,2.48,"CABIN A" if lower else "ENGINEERING",deck,"teal" if lower else "red")
    if lower:
        threshold(g,(x1-.16,0,0),"+x",2.4,2.48)
    else:
        # The legacy CDC shell already provides the structural sill.
        left_gate.box(0,-.048,-.067,2,.096,.182,"graphite")
        left_gate.hit(0,-.048,-.067,2,.096,.18)
    threshold(g,(x2+.16,0,0),"+x",2.4,2.48)
    threshold(g,(24,0,-2.86),"+z",2.4,2.48)
    threshold(g,(21,0,2.86),"-z",2.4,2.48)
    threshold(g,(26.42,0,2.86),"-z",4.36,2.91)
    # Load-bearing ribs continue the bevel of the cove. The two walkable
    # lanes and the full clear widths of the doors remain unobstructed.
    accent="teal" if lower else "red"
    lamp="warm" if lower else "ice"
    for side,xs in [(left,[x1+.37,21.26,26.27,x2-.41]),(right,[x1+.37,18.95,23.31])]:
        for x in xs:
            u=(x-mid)*side.u[0]
            side.box(u,1.62,.134,.251,2.961,.226,"slate",True,.031)
            side.box(u,1.68,.251,.176,2.355,.072,"ivory" if lower else "alloy")
            side.box(u,2.117,.292,.046,1.09,.026,lamp)
            side.box(u,.982,.294,.194,.157,.026,accent)
            side.strip(u,.298,[(0,.087),(0,.54),(.61,.273),(.61,.087)],"graphite")
            side.strip(u,.252,[(.082,.493),(.11,.493),(.244,.434),(.22,.419)],lamp)
            side.strip(u,.299,[(2.747,.019),(2.747,.263),(3.676,1.194),(3.785,.961)],"graphite")
            side.strip(u,.175,[(2.814,.311),(2.814,.345),(3.526,1.057),(3.526,1.023)],lamp)
            side.hit(u,.226,.274,.296,.452,.39)
    # Overhead centreline and vent slots in the shadow of each brace.
    for i in range(5):
        x=mid+(i-2)*2.56
        g.box((x,3.736,0),(2.43,.066,.895),"steel",bevel=.13)
        g.box((x,3.699,0),(2.15,.024,.741),"cloud" if not lower else "oak",bevel=.126)
        for j in range(6):
            g.box((x-.344+j*.137,3.682,0),(.048,.016,.578),"graphite")
        for sign in (-1,1):
            g.box((x+sign*.877,3.682,0),(.067,.021,.61),lamp)
    # Cove lighting and paired transverse floor rails, interrupted at the lift.
    for s in [-1,1]:
        g.box((mid,.004,s*1.855),(x2-x1-.6,.012,.128),"teal" if lower else "red")
        g.box((mid,.006,s*1.996),(x2-x1-.62,.014,.029),"ice")
        g.box((mid,3.68,s*1.67),(x2-x1-.18,.186,.32),"graphite")
        g.box((mid,3.585,s*1.67),(x2-x1-.43,.022,.191),"warm" if lower else "lamp")
    for x in (x1+.79,19.12,22.96,26.09,x2-.73):
        g.box((x,3.68,0),(.155,.202,4.89),"steel")
        g.box((x,3.57,0),(.106,.046,2.47),"ivory")
    for x in (19.1,22.96):
        g.box((x,3.34,0),(.16,.63,3.77),"graphite")
        for sign,face in ((1,"+x"),(-1,"-x")):
            w=Wall(g,(x,0,0),face)
            if lower:
                title="CABINS" if sign<0 else "COMMONS"
            else:
                title="ENGINEERING" if sign<0 else "BRIDGE"
            w.sign(0,3.35,.069,3.79,title,deck,"teal" if lower else "red","up")
    for i in range(6):
        for s in [-1,1]:
            g.box((x1+1.16+i*2.16,.007,s*1.51),(.312,.015,.051),"ivory")
    # Wayfinding for a player leaving the bridge or the commons.
    w=Wall(g,(x1+2.57,0,-2.69),"+z")
    w.sign(0,1.94,.128,3.65,"LIFT  +  STAIRS",deck,"blue","right")
    w.sign(0,1.35,.128,3.65,"CABINS" if lower else "SERVICE",deck,"teal" if lower else "red","right")
    for x,label in [(21,"LIFT  A"),(26.42,"STAIRS")]:
        g.text(label,(x,.022,1.147),.229,"ivory",(( -1,0,0),(0,0,1)),max_width=2.14)
    g.text("L3   /   "+deck,(mid,.018,-1.37),.251,"white","+y",max_width=2.7)
    if lower:
        g.material("residential","#226465")
        for name in ("red","mist","alloy"):
            target={"red":"residential","mist":"porcelain","alloy":"steel"}[name]
            g.faces[target].extend(g.faces.pop(name,[]))


def emergency_stairs(g):
    """Nine storeys, eighteen independent flights. Y values in this function are world heights."""
    center=26.42
    xmin,xmax=center-2.45,center+2.45
    near,far=5.46,8.76
    back=11.23
    g.box((center,23.805,(3.02+back)/2),(4.9,.13,back-3.02),"cloud",solid=True)
    for s in (-1,1):
        w=Wall(g,(center+s*2.45,0,0),"-x" if s==1 else "+x")
        w.box(s*7.125,3.85,-.076,8.21,40.04,.15,"silver",solid=True)
        for k in range(10):
            y=20-k*4
            for j in range(4):
                w.box(s*(4.05+j*2.05),y+1.91,.011,2.022,3.771,.027,"mist")
            w.box(s*7.125,y+.48,.047,8.19,.14,.06,"teal")
            w.box(s*7.125,y+.61,.048,8.19,.049,.06,"graphite")
            w.box(s*4.16,y+1.7,.051,1.61,2.35,.072,"graphite")
            w.text(f"0{9-k}" if k in (0,4,9) else "A",s*4.16,y+1.89,.094,.804,"lamp",1.38)
            w.text("DECK" if k in (0,4,9) else "STAIR",s*4.16,y+1.16,.094,.194,"green",1.26)
            w.box(s*6.75,y+1.86,.055,.192,2.99,.116,"graphite")
            w.box(s*6.75,y+1.86,.12,.11,2.76,.028,"ice")
    g.box((center,3.75,back+.077),(4.9,40.14,.15),"steel",solid=True)
    for k in range(10):
        y=20-4*k
        w=Wall(g,(center,y,3.02),"+z")
        if k in (0,4,9):
            # The stair side of an open, permanently accessible portal.
            w.box(0,3.39,-.071,4.9,.96,.138,"slate",solid=True)
            for s in [-1,1]:
                w.box(s*2.315,1.455,-.071,.27,2.91,.138,"teal",solid=True)
                w.box(s*2.31,1.5,.034,.083,2.84,.071,"green")
            target={0:("GREENHOUSE","WATER","teal"),4:("BRIDGE","CONTROL","red"),9:("COMMONS","CABINS","teal")}[k]
            w.sign(-1.145,3.19,.012,2.244,target[0],f"0{9-k}",target[2],"left")
            w.sign(1.145,3.19,.012,2.244,target[1],f"0{9-k}","blue","right")
            if k==4:
                for x,code,caption,c in [(1.23,"00","DOWN","blue"),(-1.23,"09","UP","teal")]:
                    tag=Wall(g,(center,y,5.31),"-z")
                    tag.sign(x,3.08,.029,2.012,caption,code,c,"down" if x>0 else "up")
                    g.text(caption+"  "+code,(center-x,y+.015,4.68),.19,"lamp",((-1,0,0),(0,0,1)))
        else:
            w.box(0,1.87,-.069,4.9,4.18,.144,"alloy",solid=True)
            w.box(0,1.81,.029,4.63,3.42,.055,"cloud")
            w.sign(-1.12,1.91,.093,2.15,"UP","09" if k<4 else "05","teal","right")
            w.sign(1.12,1.91,.093,2.15,"DOWN","05" if k<4 else "00","blue","left")
            w.text("L3    /    SERVICE",0,2.64,.083,.179,"slate")
        g.box((center,y-.091,(3.02+near)/2),(4.9,.182,near-3.02),"steel",solid=True)
        for sx in [-1,1]:
            g.box((center+1.20*sx,y+.003,4.27),(2.32,.01,2.27),"alloy",bevel=.091)
        g.box((center,y+3.63,4.14),(3.95,.137,.39),"graphite",bevel=.06)
        g.box((center,y+3.55,4.14),(3.58,.036,.214),"lamp",bevel=.04)
        if k==9:
            break
        yy=y-2
        g.box((center,yy-.091,(far+back)/2),(4.9,.182,back-far),"steel",solid=True)
        g.box((center,yy+3.76,10.63),(3.42,.075,.214),"warm",bevel=.037)
        panel=Wall(g,(center,yy,back),"-z")
        panel.box(0,1.81,.08,4.56,3.38,.113,"mist")
        panel.box(0,1.917,.152,4.47,.867,.051,"graphite")
        panel.route(-.39,1.917,.19,"right","green",1.36)
        panel.route(.39,1.917,.19,"left","ice",1.36)
        panel.text("UP   09" if k<4 else "UP   05",-1.376,1.917,.19,.235,"lamp",1.317)
        panel.text("DOWN   05" if k<4 else "DOWN   00",1.376,1.917,.19,.211,"lamp",1.36)
        for side in (-1,1):
            panel.text("STAIR   A",1.23*side,2.68,.17,.148,"slate",1.533)
            for j in range(3):
                u=center+side*(1.37-j*.239)
                for sign in (1,-1):
                    g.rod((u,yy+.015,9.87+sign*.182),(u-side*.162,yy+.015,9.87),.023,
                          "green" if side==1 else "ice",6)
        # Tall web between the two lanes. It also prevents camera/feet cutting through the stairs.
        g.box((center,y-1.99,(near+far)/2),(.16,4.01,far-near),"graphite",solid=True)
        for lane in (0,1):
            side=lane*2-1
            cx=center+side*1.245
            start,finish=(near,far) if not lane else (far,near)
            high=y-2*lane
            def p(t):
                return (high-t*2,start+(finish-start)*t)
            for step in range(11):
                alt,z=p((step+.5)/11)
                g.box((cx,alt-.102,z),(2.32,.204,.301),"slate" if step%2 else "steel")
                g.box((cx,alt+.006,z-side*.115),(2.27,.015,.049),"amber" if step in (0,10) else "mist")
                g.box((cx+side*1.034,alt+.009,z),(.109,.02,.065),"lamp")
            # Continuous collision follows the mean shoe height, avoiding a pogo effect.
            if g.collision is not None:
                foot=[(cx-1.179,high,start),(cx-1.179,high-2,finish),
                      (cx-1.179,high-2.166,finish),(cx-1.179,high-.166,start)]
                g.collision.extrude(foot,(2.358,0,0),"slate")
            for edge in (-1,1):
                x=cx+edge*1.036
                for j in (0,3,6,9,11):
                    alt,z=p(j/11)
                    g.cyl((x,alt+.452,z),.032,.939,"graphite",sides=7)
                g.rod((x,high+.945,start),(x,high-1.055,finish),.046,"teal",8)
                g.rod((x,high+.88,start),(x,high-1.12,finish),.021,"green",6)
    # Finish the web at both ends. Close dead lanes beyond the first and last landings.
    for x,y in [(center+1.237,20),(center-1.237,-16)]:
        g.box((x,y+.61,near+.029),(2.367,1.237,.101),"slate",solid=True)
        g.box((x,y+1.231,near+.029),(2.376,.061,.13),"amber")
        w=Wall(g,(x,y,near),"-z")
        w.text("STAIR   A",0,.687,.048,.172,"lamp")
    g.box((center,-17.24,8.433),(4.9,.19,5.98),"graphite",solid=True)

def lift_shaft(g):
    for x in [18.8,23.2]:
        g.box((x,3.75,5.133),(.19,41.37,4.27),"graphite",solid=True)
    g.box((21,3.75,7.39),(4.55,41.37,.189),"graphite",solid=True)
    g.box((21,-16.56,5.147),(4.43,.172,4.27),"graphite",solid=True)
    g.box((21,24.03,5.147),(4.43,.172,4.27),"graphite",solid=True)
    for sill, lintel in [(4.,-16.+2.48),(20.,4.+2.48)]:
        g.box((21,(sill+lintel)/2,3.091),(4.48,sill-lintel,.142),"graphite",solid=True)
    for y in [20,4,-16]:
        for x in (19.326,22.674):
            g.box((x,y+1.25,3.08),(.94,2.52,.12),"slate",solid=True)
        g.box((21,y+3.179,3.08),(4.411,1.391,.12),"graphite",solid=True)
    for y,code,a,b in [(20,"09","GREENHOUSE","WATER"),(4,"05","BRIDGE","CONTROL"),(-16,"00","COMMONS","CABINS")]:
        side=Wall(g,(21,y,3.15),"+z")
        for s,title,direction in [(-1,a,"left"),(1,b,"right")]:
            side.box(1.503*s,1.633,.045,.564,1.183,.063,"glass")
            side.route(1.503*s,1.871,.087,direction,"green",1.023)
            side.text(title,1.503*s,1.463,.089,.111,"lamp",.489)
            side.text(code,1.503*s,1.247,.089,.141,"ice")
    # Trim at either side of the permanently open stair entrance.
    for x in [23.586,29.167]:
        g.box((x,3.75,3.07),(.646,40.26,.13),"steel",solid=True)

def lift_cabin(g):
    """Cabin including its ceiling and side returns. It moves in Y as one instance."""
    g.box((0,-.079,0),(4.14,.158,4.14),"graphite")
    g.box((0,-.023,0),(3.917,.052,3.94),"alloy",bevel=.19)
    g.box((0,-.018,0),(3.643,.052,3.656),"steel",bevel=.193)
    g.box((0,3.03,0),(4.14,.193,4.14),"graphite")
    g.box((0,2.949,0),(3.79,.076,3.82),"cloud",bevel=.254)
    for s in [-1,1]:
        g.box((s*1.236,2.89,0),(.246,.067,3.471),"lamp",bevel=.06)
        g.box((s*2.001,1.487,0),(.132,3.02,4.14),"slate")
        g.box((s*1.913,1.49,0),(.062,2.66,3.99),"ivory")
        g.box((s*1.86,1.39,0),(.064,.326,3.97),"blue")
        g.rod((s*1.779,.923,-1.84),(s*1.779,.923,1.84),.051,"alloy",10)
        g.box((s*1.6,1.5,-1.985),(.8,3,.122),"silver")
        g.box((s*1.302,1.232,-1.916),(.128,2.31,.016),"ice")
    g.box((0,1.493,2.013),(4.01,3.01,.114),"steel")
    wall_=Wall(g,(0,0,1.96),"-z")
    wall_.box(0,1.49,.055,3.72,2.69,.108,"graphite")
    wall_.box(0,1.608,.118,3.507,2.237,.061,"glass")
    wall_.text("LIFT   A",.293,2.554,.164,.172,"lamp")
    wall_.text("L3",-1.413,2.554,.164,.138,"ice")
    wall_.box(1.581,1.486,.16,.039,1.593,.013,"alloy")
    for i in range(10):
        wall_.box(1.48,.817+i*.149,.165,.061,.012,.016,"silver")
    # Put essential labels beside the silhouette of the passenger. The
    # illuminated slider on the right tracks the car's physical elevation.
    stops=[("00","COMMONS","teal"),("05","BRIDGE","red"),("09","LIFE SUPPORT","blue")]
    for i,(code,title,mat) in enumerate(stops):
        y=(.817,1.562,2.158)[i]
        wall_.box(-.102,y,.159,3.012,.517,.016,"navy")
        wall_.box(-1.361,y,.174,.453,.517,.028,mat,bevel=.046)
        wall_.text(code,-1.361,y,.197,.221,"lamp")
        wall_.box(-.209,y,.17,1.756,.012,.008,mat)
        wall_.box(.316,y,.184,1.35,.332,.046,"navy")
        wall_.text(title,.316,y,.214,.142,"lamp",1.222)
        wall_.box(1.183,y,.181,.32,.355,.057,"alloy",bevel=.051)
        wall_.box(1.183,y,.218,.292,.316,.029,mat,bevel=.048)
        wall_.text(str(i+1),1.183,y,.237,.187,"lamp")
        wall_.box(1.583,y,.184,.102,.048,.026,"steel")
        for sign in (-1,1):
            side=Wall(g,(sign*1.848,0,0),"-x" if sign==1 else "+x")
            side.sign(0,1.272+i*.61,.067,2.867,title,code,mat)
            side.text(str(i+1),1.283,1.272+i*.61,.13,.136,"ice")
    wall_.box(0,.29,.13,3.53,.053,.084,"ice")
    g.box((0,2.725,-1.984),(2.478,.56,.13),"graphite")
    g.text("EXIT",(0,2.721,-1.91),.192,"lamp","+z")
    g.text("A",(0,.015,0),.622,"white","+y")
