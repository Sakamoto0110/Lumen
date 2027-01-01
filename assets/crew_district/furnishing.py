"""Hand-placed furnishings for the crew slice. Every position is room-local."""
from math import sin,cos,pi,tau
from random import Random
import celestial
from screens import panel
from geometry import FACING, X,Y,Z, add, sub, mul, norm, cross, offset
from architecture import Wall

def ring(g, center, radius, tube, mat, u=X, v=Y, segments=40, arc=1., phase=0.):
    """Continuous swept tube, also used for handrails and partial rings."""
    n=norm(cross(u,v))
    rings=[]
    for i in range(segments+1):
        a=tau*(phase+arc*i/segments)
        radial=add(mul(u,cos(a)),mul(v,sin(a)))
        at=add(center,mul(radial,radius))
        normals=[add(mul(radial,cos(tau*j/6)),mul(n,sin(tau*j/6))) for j in range(6)]
        rings.append([(add(at,mul(d,tube)),d) for d in normals])
    for a,b in zip(rings,rings[1:]):
        for j in range(6):
            corners=[a[j-1],b[j-1],b[j],a[j]]
            g._face([p for p,nv in corners],mat,normal=tuple(nv for p,nv in corners))

def monitor(w,x,y,width,height,theme="cyan",label="L3  /  STATUS",depth=.1):
    w.box(x,y,depth,width+.104,height+.106,.101,"graphite",bevel=.034)
    w.box(x,y,depth+.056,width,height,.024,"glass")
    key="display_"+theme+"_"+"_".join(label.split())
    w.g.poster(panel(label,theme),key,w.at(x,y,depth+.073),width*.984,height*.98,w.facing)
    for i in range(3):
        w.box(x+width*.302+i*.049,y-height*.5-.026,depth+.057,.031,.012,.01,"green" if not i else "alloy")

def locker(w,x,number,mat="white",width=.777,depth=.624):
    w.box(x,1.188,depth*.5,width,2.376,depth,"graphite",True,.053)
    for y,h in [(1.381,1.832),(.273,.327)]:
        w.box(x,y,depth+.025,width-.052,h,.077,mat,bevel=.024)
    w.box(x,2.077,depth+.074,width-.065,.081,.024,"red")
    for j in range(4):
        w.box(x,.686+j*.058,depth+.07,width*.56,.028,.02,"steel")
    w.box(x+width*.297,1.32,depth+.082,.082,.39,.064,"slate",bevel=.021)
    w.box(x+width*.297,1.324,depth+.119,.041,.26,.021,"graphite")
    # Keep the number inside the first-person view at the use point.
    ink="lamp" if mat in ("steel","slate") else "slate"
    w.text(number,x,1.647,depth+.073,.136,ink,width*.74)
    w.box(x-width*.35,1.322,depth+.081,.049,.056,.026,"green")

def chair(g,x,z,yaw=0,mat="blue"):
    theta=yaw*pi/180
    def p(dx,y,dz):
        return (x+dx*cos(theta)+dz*sin(theta),y,z+dz*cos(theta)-dx*sin(theta))
    g.block(p(0,.433,.033),(.677,.866,.689),yaw)
    g.cyl((x,.055,z),.32,.074,"graphite",sides=12)
    g.cyl((x,.261,z),.076,.394,"silver",sides=10)
    g.box(p(0,.446,0),(.647,.121,.59),"slate",yaw,.109)
    g.box(p(0,.525,0),(.588,.099,.553),mat,yaw,.112)
    g.box(p(0,.81,.28),(.606,.631,.131),"slate",yaw,.06)
    g.box(p(0,.83,.208),(.561,.476,.071),mat,yaw,.048)
    g.box(p(0,.929,.351),(.452,.039,.03),"silver",yaw)
    for s in [-1,1]:
        g.rod(p(.307*s,.51,.101),p(.307*s,.741,.101),.026,"alloy")
        g.box(p(.307*s,.747,.012),(.077,.065,.369),"rubber",yaw,.032)

def mug(g,x,y,z,mat="ivory"):
    g.cyl((x,y+.076,z),.064,.152,mat,sides=14)
    g.cyl((x,y+.155,z),.055,.008,"walnut",sides=14)
    g.cyl((x,y+.042,z),.065,.016,"brass",sides=14)
    ring(g,(x+.061,y+.084,z),.042,.012,mat,segments=9,arc=.54,phase=-.27)

def plants(g,x,z,scale=1,base=0,seed=0):
    rng=Random(seed)
    g.rod((x,base,z),(x,base+scale*.49,z),scale*.214,"porcelain",14,scale*.306)
    g.cyl((x,base+scale*.488,z),scale*.324,scale*.074,"brass",sides=14)
    g.cyl((x,base+scale*.527,z),scale*.301,scale*.013,"walnut",sides=14)
    if base==0:
        g.block((x,base+.31*scale,z),(.572*scale,.62*scale,.572*scale))
    g.material("foliage","#418267")
    g.material("foliage_sage","#91ba80")
    g.material("foliage_mint","#69ae95")
    g.material("foliage_dark","#326457")
    leaf=("foliage_mint","foliage_sage","foliage")[seed%3]
    for j in range(13):
        phase=j*tau*.382+rng.uniform(-.14,.14)
        u,v=(cos(phase),0,-sin(phase)),(sin(phase),0,cos(phase))
        spread=rng.uniform(.21,.546)*scale
        top=base+scale*rng.uniform(1.,1.64)-spread*.41
        tip=rng.uniform(1.65,2.44)
        width=rng.uniform(.054,.121)
        def p(k,side=0):
            return offset((x,base+.526*scale+(top-base-.526*scale)*sin(k*tip)-abs(side)*.021*scale,z),
                           u,spread*(.08+.967*k*k),v,side*width*scale*sin(pi*k))
        for a,b in [(0,.34),(.34,.67),(.67,1.)]:
            for side in (-1,1):
                vs=[p(a),p(a,side),p(b,side),p(b)]
                if a==0:
                    vs.pop(0)
                elif b==1:
                    vs.pop()
                shade=leaf if side>0 else ("foliage_dark" if j%4==0 else "foliage")
                g._face(vs if side>0 else vs[::-1],shade)
    if seed%3==0:
        for i in range(3):
            phase=rng.random()*tau
            tip=add((x,base,z),mul((.181*cos(phase),1.55-i*.146,.18*sin(phase)),scale))
            g.rod((x,base+.53*scale,z),tip,.008*scale,"foliage",5)
            g.sphere(tip,mul((.051,.082,.056),scale),"ivory" if i else "ochre",7,4)

def bridge_galleries(g):
    """Fit the two balcony edges without spanning the glass approach or a landing."""
    def fascia(w,first,last,level):
        mid=(first+last)/2
        span=last-first
        w.box(mid,-.135,.037,span,.47,.145,"graphite")
        w.box(mid,-.061,.119,span,.224,.036,"mist")
        w.box(mid,-.199,.121,span,.045,.037,"red")
        w.box(mid,-.287,.114,span-.09,.054,.036,"ice")
        w.box(mid,1.087,0,span,.078,.09,"graphite")
        w.box(mid,1.128,0,span,.021,.071,"silver")
        w.box(mid,.106,-.045,span-.07,.044,.026,"ice")
        if span>3.4:
            for sign in (-1,1):
                x=mid+sign*(span/2-.205)
                w.box(x,-.131,.143,.257,.447,.053,"slate")
                w.box(x,-.077,.174,.185,.135,.023,"red")
            if span>4.7:
                w.box(mid,-.066,.144,2.068,.284,.061,"graphite")
                w.text("DECK  /  "+level,mid,-.066,.178,.141,"lamp",1.73)

    for s in [-1,1]:
        for y,code in [(4,"05"),(8,"06")]:
            # The opposing edges are related by a 180-degree ship rotation.
            w=Wall(g,(0,y,s*8),"-z" if s>0 else "+z")
            gap=.62 if y==4 else 2.83
            for a,b in [(-11.97,-6.163),(-4.79,-gap),(gap,11.97)]:
                fascia(w,a,b,code)
            if y==8:
                fascia(Wall(g,(0,8,s*6.5),w.facing),-2.754,2.754,code)
            end=Wall(g,(12*s,y,0),"-x" if s>0 else "+x")
            spans=[(-7.96,7.96)] if y==8 else ([(-7.96,6.64)] if s>0 else
                    [(-7.96,-2.58),(-1.453,-1.04),(1.04,6.64)])
            for a,b in spans:
                fascia(end,a,b,code)

        # Only sleeve existing posts. Corner braces fold into the slab above.
        for x in (-12,-8,-3.2,3.2,8,12):
            w=Wall(g,(x,0,8*s),"-z" if s>0 else "+z")
            for y in (0,4):
                w.box(0,y+1.82,.011,.148,3.616,.145,"silver",bevel=.019)
                w.box(0,y+1.804,.086,.089,3.42,.014,"graphite")
                w.box(0,y+2.265,.096,.04,1.69,.019,"ice")
                w.box(0,y+.333,.016,.193,.485,.172,"slate",bevel=.033)
                w.box(0,y+.621,.013,.174,.093,.16,"red")
                if x*s<4 or abs(x)>10:
                    w.strip(0,.197,[(y+3.092,.073),(y+3.25,.073),
                                     (y+3.62,.461),(y+3.62,.617)],"silver")

        for y in [0,4]:
            for i in range(21):
                x=s*(11.8-.27*i)
                h=y+4*(i+1)/22
                g.box((x-s*.025,h-.014,7.30*s),(.057,.036,1.086),"silver")
                g.box((x+s*.006,h-.015,7.30*s),(.011,.025,.723),"ice")
                for t in [-1,1]:
                    g.box((x-s*.025,h+.007,s*7.3+t*.446),(.055,.012,.118),
                          "signal" if i in (0,20) else "ice")
            for z in [6.712,7.856]:
                def band(offset,depth,width,mat):
                    g.extrude([(s*x,y+h+delta,s*(z-.022)) for x,h,delta in
                               ((11.80,0,offset),(6.13,4,offset),(6.13,4,offset-depth),
                                (11.80,0,offset-depth))],(0,0,s*width),mat)
                band(.049,.382,.071,"cloud")
                band(-.071,.135,.082,"slate")
                band(-.096,.044,.093,"ice")

        if s==1:
            for i in range(19):
                x=-7.23-i*.25
                h=.2*(i+1)
                g.box((x-.021,h-.011,0),(.053,.034,1.754),"silver")
                for sign in (-1,1):
                    g.box((x+.013,h-.01,sign*.606),(.019,.031,.424),"ice")
        # Keep the floor markings behind the original rail edge.
        for i in range(4):
            z=s*(1.744+i*1.753)
            g.box((12.284,4.004,z),(.217,.008,1.709),"graphite")
            g.box((12.281,4.011,z),(.073,.007,1.498),"ice")
            g.box((12.491,4.004,z),(.063,.008,1.714),"red")
        for i in range(3):
            x=13.26+i*.349
            g.box((x,4.007,s*1.03),(.216,.014,.138),"red")
            g.box((x,4.01,s*1.19),(.216,.011,.034),"silver")

        top=Wall(g,(15.963*s,8,0),"-x" if s>0 else "+x")
        top.box(0,2.05,.033,22.9,1.534,.075,"slate")
        top.box(0,2.05,.076,22.86,1.408,.064,"cloud")
        top.box(0,2.057,.121,7.1,1.402,.064,"graphite")
        top.box(-2.622,2.057,.164,1.802,1.402,.031,"red")
        top.text("L3",-2.622,2.057,.184,.718,"lamp")
        top.text("BRIDGE",.895,2.057,.159,.602,"lamp")
        for t in (-1,1):
            top.box(7.48*t,2.059,.128,7.804,.216,.057,"red")
            top.box(7.48*t,2.217,.134,7.804,.047,.057,"scarlet")
            top.box(7.48*t,1.429,.122,7.798,.076,.055,"ice")


def bridge_trim(g):
    bridge_galleries(g)
    # The existing bridge, its walkable ring and the map retain their authored positions.
    for s in (-1,1):
        side=Wall(g,(0,0,11.95*s),"-z" if s==1 else "+z")
        for floor in (0,4,8):
            side.box(0,floor+3.18,.088,31.91,.192,.139,"red")
            side.box(0,floor+3.31,.104,31.90,.044,.139,"scarlet")
            for j in range(8):
                x=-14+j*4
                side.box(x,floor+3.55,.101,3.71,.31,.195,"graphite")
                side.box(x,floor+3.55,.216,3.42,.13,.062,"lamp")
                if s==1 and floor==4 and x==-6:
                    # The mirror is a runtime reflection plane at (5.50,5.18,11.91).
                    # Terminate the wall runner outside its frame. Keep the glass clear.
                    side.box(-7.19,4.32,.057,1.37,.048,.089,"ice")
                    side.box(-4.295,4.32,.057,.34,.048,.089,"ice")
                    for jamb in (-6.452,-4.548):
                        side.box(jamb,5.18,.073,.125,2.366,.079,"silver")
                        side.box(jamb,5.179,.116,.043,2.143,.018,"ice")
                    side.box(-5.5,6.4,.071,2.02,.114,.085,"silver")
                    side.box(-5.5,6.405,.119,1.578,.043,.018,"lamp")
                    continue
                side.box(x,floor+.32,.057,3.75,.048,.089,"ice")
                if abs(x)>3 and j not in (0,7):
                    side.box(x,floor+2.16,.057,.174,1.712,.106,"steel")
                    side.box(x,floor+2.16,.119,.071,1.476,.051,"ice")
            if floor==4:
                for x in (-8,8):
                    side.sign(x,2.86+floor,.137,3.31,"CREW DECK","05","red","left" if s>0 else "right")
        for j in range(6):
            x=-12.47+j*5
            g.box((x,11.81,s*6.68),(4.76,.23,.646),"graphite",bevel=.136)
            g.box((x,11.672,s*6.68),(4.49,.059,.41),"lamp",bevel=.127)
            g.box((x,7.78,s*8.092),(4.71,.162,.136),"steel",bevel=.049)
            g.box((x,7.674,s*8.092),(4.64,.057,.104),"lamp")
    w=Wall(g,(15.94,4,0),"-x")
    w.sign(0,2.81,.15,3.59,"CONCOURSE","05","red","up")
    for s in [-1,1]:
        w.box(s*6.697,3.176,.085,10.54,.19,.137,"red")
        w.box(s*6.697,3.323,.083,10.54,.046,.139,"scarlet")
        w.box(s*6.697,3.529,.117,10.45,.127,.162,"lamp")
        for j in range(3):
            x=s*(2.06+j*3.37)
            w.box(x,1.66,.067,.197,2.781,.16,"steel")
            w.box(x,1.66,.167,.093,2.384,.082,"ice")
        g.box((14.951,4.009,s*1.035),(1.74,.016,.141),"red")
    w.text("L3",3.451,1.821,.068,.731,"red")
    w.text("FEDERATION",3.451,1.153,.068,.133,"slate")
    w.sign(-3.61,1.77,.109,2.95,"COMMONS","00","teal","down")
    w.sign(-3.61,2.37,.109,2.95,"CONTROL","05","red","up")
    # Inset rings flanking the old stack, clear of the rail carriage and walkway.
    for y,mat,r in ((11.546,"slate",5.72),(11.395,"ice",5.72),(11.32,"red",5.393)):
        ring(g,(0,y,0),r,.102 if mat=="slate" else .066,mat,X,Z,60)
    for s in [-1,1]:
        g.box((-15.86,8.143,s*6),(.14,.163,11.78),"red")
        g.box((-15.858,8.367,s*6),(.164,.055,11.78),"lamp")

def station(g,x,z,kind="surround",base=0):
    """Forward-facing systems station. Controls and screens share one mechanical plane."""
    w=Wall(g,(x,base,z),"-x")
    w.hit(0,.744,.09,3.46,1.488,1.105)
    w.box(0,.083,0,3.517,.166,1.167,"graphite",bevel=.164)
    w.box(0,.184,0,3.459,.063,1.079,"ice",bevel=.122)
    for s in [-1,1]:
        w.box(s*1.314,.571,0,.63,.789,.931,"silver",bevel=.148)
        w.box(s*1.314,.593,.474,.543,.584,.038,"slate",bevel=.015)
        for j in range(6):
            w.box(s*1.314,.431+j*.059,.502,.415,.021,.031,"black")
        w.box(s*1.314,.75,.504,.434,.047,.028,"red")
        w.box(s*1.617,1.198,-.231,.142,1.367,.423,"porcelain",bevel=.057)
        w.box(s*1.617,1.47,.002,.092,.701,.08,"amber")
    w.strip(0,3.537,[(.828,-.503),(.942,.723),(1.031,.723),(1.28,-.503)],"graphite")
    w.box(0,.955,.72,3.524,.134,.102,"silver",bevel=.029)
    w.box(0,.959,.778,3.33,.038,.028,"ice")
    w.box(0,1.62,-.403,3.361,.971,.19,"graphite",bevel=.094)
    w.box(0,2.111,-.368,3.437,.093,.241,"ivory",bevel=.047)
    monitor(w,0,1.66,1.475,.695,"ice","L3   /   HABITAT" if kind=="surround" else "AIR   /   RECOVERY",-.289)
    for s in [-1,1]:
        monitor(w,s*1.206,1.663,.681,.694,"green" if s>0 else "signal","POWER" if s>0 else "FLOW",-.289)
        for i in range(7):
            w.box(s*(.923+.092*i),2.043,-.245,.064,.035,.045,"black")
    for j in range(3):
        for i in range(16):
            dx=(i-7.5)*.19+(.032 if i>7 else -.032)
            f=.518-j*.232
            y=1.037+(.723-f)*.202
            # Recesses remain in the model. The runtime draws the faces, legends
            # and key travel, all from the same projection as the click test.
            w.box(dx,y-.011,f,.174,.049,.158,"black",bevel=.013)
    w.text("A   /   SYSTEMS",0,.703,.16,.082,"ice")
    w.box(0,.638,.069,1.771,.537,.136,"slate",bevel=.041)

def engineering(g):
    station(g,-3.28,0)
    # Control room instrument: a suspended model of a closed thermal loop.
    cx=2.061
    for y,r,h,mat in [(.162,2.89,.324,"graphite"),(.342,2.73,.063,"ice"),(.466,2.693,.193,"alloy"),
                       (.595,2.513,.13,"slate"),(.704,1.912,.131,"teal"),(.796,1.769,.083,"cyan"),
                       (.883,1.656,.121,"graphite"),(7.11,2.621,.27,"slate"),(7.303,2.779,.11,"ice"),
                       (7.514,2.912,.306,"graphite")]:
        g.cyl((cx,y,0),r,h,mat,sides=48)
    g.collision.cyl(add(g.origin,(cx,1.56,0)),2.867,3.122,"slate",sides=20)
    for i in range(12):
        a=i*tau/12
        x,z=cx+cos(a)*2.271,sin(a)*2.271
        g.box((x,.73,z),(.611,.219,.485),"silver",-i*30,.042)
        g.box((x,.852,z),(.357,.053,.167),"cyan",-i*30,.026)
        g.rod((x,7.45,z),(x,7.756,z),.154,"alloy",10)
    for y in [1.003,1.164,6.767,6.924]:
        ring(g,(cx,y,0),1.354,.038,"cyan",X,Z)
    g.cyl((cx,3.935,0),.477,5.87,"ice",sides=22)
    for i in range(6):
        a=i*pi/3
        x,z=cx+.638*cos(a),.638*sin(a)
        g.cyl((x,3.936,z),.098,5.956,"slate",sides=10)
        g.cyl((x,3.936,z),.129,4.707,"teal",sides=10)
    for i in range(10):
        d=abs(i-4.5)
        ring(g,(cx,1.681+i*.498,0),1.817-d*d*.043,.054,"cyan" if i%3 else "ice",X,Z,32,.88,.21*i)
    for i in range(3):
        a=i*pi/3
        ring(g,(cx,3.95,0),2.626,.093,"brass" if i==1 else "steel",(cos(a),0,sin(a)),Y,52)
    for sign in [-1,1]:
        w=Wall(g,(0,0,7.941*sign),"-z" if sign==1 else "+z")
        w.box(0,3.73,.159,14.864,1.224,.29,"slate")
        w.text("THERMAL  CONTROL" if sign>0 else "POWER  /  FLOW",0,3.769,.323,.506,"ice",10.88)
        w.box(0,3.211,.326,14.531,.068,.055,"red")
        for j,x in enumerate([-6.03,-3.621,-1.212,1.2,3.623,6.084]):
            w.box(x,1.433,.332,2.211,2.774,.674,"graphite",True,.091)
            monitor(w,x,1.95,1.89,1.01,["cyan","green","warm"][j%3],f"A{j+1}   /   CONTROL",.698)
            for k in range(7):
                w.box(x,.383+.108*k,.695,1.911,.069,.079,"steel")
                w.box(x-.788,.384+.108*k,.747,.093,.032,.026,"green" if (k+j)%5 else "signal")
            w.box(x,5.662,.308,.829,2.623,.617,"alloy",bevel=.087)
            w.box(x,5.667,.634,.691,2.466,.063,"mist")
            w.box(x,5.657,.676,.201,2.322,.051,"ice")
        for k in range(3):
            g.rod((-7.91,6.56+k*.373,sign*6.372),(7.91,6.56+k*.373,sign*6.372),.142,
                  ["red","alloy","brass"][k],12)
        for i in [-1,1]:
            g.box((i*5.862,3.819,sign*5.839),(.668,7.64,.647),"slate",bevel=.133,solid=True)
            g.box((i*5.862,3.82,sign*5.481),(.534,7.117,.092),"silver")
            g.box((i*5.862,3.82,sign*5.419),(.141,6.91,.037),"lamp")
            g.box((i*5.863,2.938,sign*5.839),(.733,.383,.718),"red",bevel=.131)
        for i in range(6):
            g.box((-6.63+i*2.367,.009,sign*3.953),(1.978,.014,.12),"amber")
            g.box((-6.63+i*2.367,.009,sign*4.067),(2.248,.014,.03),"mist")
        g.text("ENGINEERING",(-6.56,.018,sign*3.221),.181,"white","+y",max_width=2.428)
    rear=Wall(g,(7.942,0,0),"-x")
    rear.box(0,4.143,.107,13.871,4.71,.234,"graphite")
    for i in range(7):
        rear.box((i-3)*1.931,4.079,.266,1.701,4.26,.231,"steel")
        rear.box((i-3)*1.931,4.072,.416,.291,3.971,.093,"cyan")
    for s in [-1,1]:
        locker(rear,s*5.921,"A-4","cloud",.94,.814)
        locker(rear,s*4.863,"A-5","cloud",.94,.814)


def workshop(g):
    # Shared workbench for printed parts, jigs and small inspection drones.
    g.box((0,.191,-.41),(4.76,.38,2.76),"graphite",bevel=.23)
    g.box((0,.527,-.41),(4.476,.593,2.501),"silver",bevel=.29)
    g.box((0,.892,-.41),(5.121,.176,3.026),"slate",bevel=.251)
    g.box((0,.987,-.41),(4.943,.046,2.877),"alloy",bevel=.151)
    g.block((0,.577,-.41),(5.12,1.154,3.029))
    for s in [-1,1]:
        g.box((s*2.11,1.012,-.41),(.531,.021,2.222),"rubber",bevel=.092)
        g.box((s*1.843,1.025,-.41),(.051,.022,2.117),"amber")
        for j in range(7):
            g.cyl((s*2.11,1.051,-1.22+j*.274),.079,.055,"amber" if j<3 else "alloy",sides=8)
        for k in range(3):
            g.box((s*(.4+.54*k),1.024,.683),(.393,.033,.302),"ivory",yaw=7*s)
            g.box((s*(.4+.54*k),1.048,.718),(.221,.016,.064),"teal",yaw=7*s)
        g.box((s*2.52,2.979,-.41),(.212,.372,2.236),"slate")
        g.box((s*2.52,2.777,-.41),(.114,.047,2.167),"lamp")
        for z in (-1.181,.44):
            g.cyl((s*2.52,3.476,z),.036,.653,"graphite")
    g.box((0,1.035,-.514),(3.354,.029,1.872),"glass",bevel=.073)
    for i in range(10):
        g.box((-1.503+i*.334,1.053,-.514),(.009,.008,1.793),"teal")
    for i in range(6):
        g.box((0,1.054,-1.304+i*.315),(3.11,.008,.011),"teal")
    g.box((0,1.369,-.531),(.869,.457,.546),"ivory",bevel=.184)
    g.box((0,1.365,-.237),(.465,.233,.094),"graphite",bevel=.039)
    g.cyl((0,1.357,-.16),.081,.079,"cyan","z",16)
    for sx in (-1,1):
        for sz in (-1,1):
            x,z=1.051*sx,-.537+.454*sz
            g.rod((sx*.337,1.253,-.53),(x,1.339,z),.082,"alloy")
            ring(g,(x,1.344,z),.351,.072,"steel",X,Z,18)
            ring(g,(x,1.351,z),.312,.039,"warm",X,Z,18)
            g.cyl((x,1.336,z),.081,.165,"black",sides=8)
            g.box((x,1.408,z),(.494,.043,.082),"red",yaw=30*sx*sz)
            g.box((x,1.155,z),(.193,.263,.154),"slate")
    w=Wall(g,(0,0,-5.447),"+z")
    w.box(0,1.774,.171,6.776,2.774,.363,"graphite",True,.124)
    monitor(w,0,1.754,6.351,2.486,"cyan","ENGINEERS    /    BAY   05",.388)
    for i in range(5):
        g.box((0,3.519,-4+i*2),(.462,.252,1.775),"red",bevel=.102)
        g.box((0,3.379,-4+i*2),(.252,.056,1.474),"lamp")
    for s in [-1,1]:
        locker(w,s*3.973,"A09" if s<0 else "A11","ivory",.964)
        locker(w,s*4.989,"A10" if s<0 else "A12","silver",.964)
        w2=Wall(g,(s*5.783,0,0),"-x" if s>0 else "+x")
        w2.box(0,.473,.421,6.121,.946,.844,"slate",True,.127)
        w2.box(0,.97,.442,6.234,.079,.967,"silver",bevel=.043)
        for i in (-2,0,2):
            monitor(w2,i,1.627,1.586,.893,"ice" if i else "warm","DESK  0"+str(3+i),.221)
            w2.box(i,1.033,.622,.851,.065,.284,"black",bevel=.023)
            chair(g,s*4.127,s*i,-s*90,"teal")
        plants(g,s*4.712,4.412,1.283,seed=17+s)
    for i in range(2):
        mug(g,-1.862-i*.233,1.032,.795,"teal" if i else "red")

# The game uses the same origins, yaw and cushion pitch to approach each place.
COMMONS_ORIGIN=(2.88,-16,0)
CUSHION_PITCH=.931

def lounge():
    for side in (-1,1):
        for end in (-1,1):
            if side<0:
                # The galley pair faces across the table toward the picture.
                yield -5.251+end*2.103,-4.341,90*end,"teal" if end>0 else "terracotta"
            else:
                yield -5.251,4.341+end*2.103,0 if end>0 else 180,"terracotta" if end>0 else "teal"

def couch(g,x,z,yaw=0,mat="teal",low=False):
    theta=yaw*pi/180
    def p(dx,y,dz):
        return (x+dx*cos(theta)+dz*sin(theta),y,z+dz*cos(theta)-dx*sin(theta))
    # Leave room at the back of a seated rig and keep the camera sweep above the backrest.
    lift=-.092 if low else 0.
    back_height=.64 if low else .807
    setback=.044 if low else 0.
    g.block(p(0,.487+lift/2,.063),(3.217,.976+lift,1.086),yaw)
    g.box(p(0,.137+lift/2,0),(2.99,.283+lift,.887),"walnut",yaw,.142)
    g.box(p(0,.308+lift,0),(3.24,.201,1.11),"slate",yaw,.148)
    for i in range(-1,2):
        g.box(p(i*CUSHION_PITCH,.484+lift,-.094),(.913,.227,.827),mat,yaw,.127)
        g.box(p(i*CUSHION_PITCH,.4325+back_height/2+lift,.341+setback),(.929,back_height,.302),mat,yaw,.122)
        g.box(p(i*CUSHION_PITCH,.862+lift-setback,.183+setback),(.786,.056,.035),"sage" if mat=="teal" else "ochre",yaw,.015)
    for s in [-1,1]:
        g.box(p(s*1.511,.628+lift,0),(.252,.636,1.063),mat,yaw,.073)
        g.box(p(s*1.511,.964+lift,-.025),(.246,.051,.986),"oak",yaw,.053)

def food(g,x,y,z,hue,reverse=False):
    g.cyl((x,y+.025,z),.213,.04,"ivory",sides=20)
    g.cyl((x,y+.053,z),.172,.022,"porcelain",sides=20)
    for s in [-1,0,1]:
        g.sphere((x+s*.091,y+.082,z+.035*sin(s)),(.059,.054,.079),
                 ("sage" if s<0 else "red" if s==0 else "amber"),8,4)
    mug(g,x+.326*(1 if not reverse else -1),y,z-.111,hue)

def commons(g):
    g.material("ochre","#e7a262")
    g.material("brick","#a54e42")
    g.material("terracotta","#be6955")
    g.material("rug","#324e56")
    g.material("ink","#223545")
    w=Wall(g,(-11.863,0,0),"+x")
    w.box(0,5.713,.137,18.462,8.491,.321,"ink",True,.09)
    w.box(0,5.713,.316,18.166,8.181,.149,"brass")
    w.box(0,5.713,.414,18.04,8.065,.19,"graphite")
    g.poster(celestial.render("outlook"),"Outlook",w.at(0,5.713,.52),17.821,7.784,"+x")
    for i in (-1,1):
        w.box(i*2.827,5.733,.571,.069,7.871,.112,"ink")
        w.box(i*2.827,5.733,.633,.009,7.808,.013,"brass")
    w.box(0,1.471,.467,18.237,.146,.514,"warm",bevel=.05)
    w.box(0,1.202,.436,18.313,.341,.664,"walnut",bevel=.059)
    w.text("L3   /   PANORAMA",0,1.203,.781,.147,"warm")
    # The stand faces the entrance, at the right of the central walking lane.
    terminal=Wall(g,(-2.169,0,1.62),"+x")
    terminal.box(0,.053,0,.832,.106,.624,"walnut",True,.094)
    terminal.box(0,.532,0,.272,.916,.184,"brass",True,.061)
    terminal.box(0,.594,.093,.048,.661,.021,"warm")
    terminal.box(0,1.11,0,.941,.516,.139,"ink",True,.048)
    terminal.box(0,1.11,.075,.857,.462,.019,"teal")
    terminal.text("PANORAMA",0,1.192,.093,.108,"lamp",.748)
    terminal.text("TIME     /     VIEW",0,1.049,.093,.053,"warm",.61)
    for i in range(4):
        terminal.box(-.255+.17*i,.952,.1,.123,.044,.033,("warm","ice","signal","blue")[i])
    for sign in [-1,1]:
        g.box((-10.659,.483,sign*4.634),(1.231,.966,8.749),"slate",solid=True,bevel=.151)
        g.box((-10.656,.997,sign*4.634),(1.23,.092,8.746),"sage",bevel=.145)
        for j,(u,s) in enumerate(((3.23,.714),(4.182,.972),(6.307,1.315),(7.672,.839))):
            plants(g,-10.622,sign*u,s+.046*sign,1.053,seed=59+j*sign)
        g.box((-10.652,.507,sign*4.622),(.96,.055,8.369),"warm",bevel=.037)
    for sx,sz,yaw,fabric in lounge():
        couch(g,sx,sz,yaw,fabric,low=True)
    for side in [-1,1]:
        x=-5.251
        z=side*4.341
        g.box((x,.011,z),(6.665,.022,5.855),"brass",bevel=.512)
        g.box((x,.024,z),(6.457,.017,5.674),"rug",bevel=.444)
        for end in [-1,1]:
            plants(g,x+end*2.916,z+side*.833,.723,seed=8+side+end)
        yaw=90 if side<0 else 0
        g.box((x,.297,z),(1.741,.578,.892),"graphite",yaw,bevel=.228)
        g.box((x,.608,z),(2.378,.115,1.241),"oak",yaw,bevel=.302)
        g.box((x,.671,z),(2.219,.026,1.109),"porcelain",yaw,bevel=.26)
        g.block((x,.347,z),(2.325,.694,1.211),yaw)
        mug(g,x+.349,.688,z+.753 if yaw else z+.253,"teal")
        mug(g,x-.193 if yaw else x-.723,.688,z-.629 if yaw else z-.219,"brick")
        for i in range(3):
            g.box((x-.211,.711+i*.048,z),(.493,.047,.379),["silver","ivory","teal"][i],i*8,.039)
    # Turned timber tables and pendant lamps above actual dining groups.
    for sign in [-1,1]:
        for index,x in enumerate((1.028+sign*.395,7.581-sign*.274)):
            z=sign*(3.86+index*.249+.205*sign)
            g.cyl((x,.131,z),.571,.241,"slate")
            g.cyl((x,.527,z),.268,.747,"brass")
            g.cyl((x,.881,z),1.286,.157,"walnut",sides=32)
            g.cyl((x,.963,z),1.249,.057,"oak",sides=32)
            g.collision.cyl(add(g.origin,(x,.489,z)),1.275,.978,"slate",sides=18)
            for j in range(4):
                if sign==-1 and index==1 and j==1:
                    continue
                a=j*pi/2+pi*.25+.097*sign+.049*index
                radius=1.674+.114*sin(j*13+index*2+sign)
                chair(g,x+sin(a)*radius,z+cos(a)*radius,180*a/pi+sin(j*69)*11,"brick" if j%2 else "teal")
            for s in [-1,1]:
                food(g,x+.542*s,.996,z+.609*s,"teal" if s<0 else "red",s==1)
            plants(g,x,z,.464,.994,seed=index)
            for radius,mat,y in [(1.37,"alloy",3.38),(1.342,"warm",3.301),(.867,"brass",3.744),(.844,"warm",3.684)]:
                ring(g,(x,y,z),radius,.073,mat,X,Z,26)
            for end in [-1,1]:
                g.cyl((x+end*1.322,7.432,z),.029,8.131,"graphite",sides=7)
    # Forward cafe and quiet library, visually distinct from the operations deck.
    cafe=Wall(g,(0,0,-10.432),"+z")
    cafe.box(3.816,2.245,.13,13.984,4.43,.364,"graphite",True,.116)
    cafe.box(3.816,3.627,.338,13.72,1.294,.128,"teal")
    cafe.text("ORBIT     /     GALLEY",3.816,3.657,.413,.571,"lamp",10.213)
    cafe.box(3.816,2.921,.531,13.97,.163,.847,"brass")
    cafe.box(3.816,2.829,.66,13.726,.041,.459,"warm")
    for i in range(6):
        cafe.box(-1.857+2.249*i,1.646,.424,2.132,2.11,.725,"silver",bevel=.085)
        monitor(cafe,-1.857+2.249*i,1.866,1.776,1.17,"warm" if i%2 else "cyan",
                ["TEA","BAKERY","SALADS","SOUP","FRUIT","COFFEE"][i],.844)
    cafe.box(3.812,.556,1.958,12.331,1.112,1.086,"walnut",True,.223)
    cafe.box(3.812,1.123,1.958,12.572,.138,1.332,"porcelain",bevel=.235)
    cafe.box(3.812,.908,2.514,11.976,.076,.064,"warm")
    for i in range(6):
        food(g,-1.639+2.157*i,1.202,-8.414,"teal")
    library=Wall(g,(0,0,10.431),"-z")
    library.box(-3.112,1.781,.18,14.717,3.517,.537,"walnut",True,.118)
    library.box(-3.112,3.185,.467,14.43,.619,.116,"graphite")
    library.text("BOOKS    /    EXCHANGE",-3.112,3.191,.531,.324,"warm",10.876)
    rng=Random(42)
    for j in range(4):
        y=.375+j*.597
        library.box(-3.112,y,.526,14.331,.101,.677,"oak")
        for k in range(20):
            p=-9.784+k*.683
            height=rng.uniform(.278,.463)
            library.box(p,y+.053+height/2,.586,.573,height,.326,
                        rng.choice(["terracotta","ivory","teal","brick","blue","slate","brass"]))
            for h in range(3):
                library.box(p-.261+.188*h,y+.053+height/2,.756,.026,height,.023,"walnut")
    for s in [-1,1]:
        w=Wall(g,(0,0,10.413*s),"-z" if s>0 else "+z")
        w.box(0,5.77,.743,23.068,.48,1.48,"graphite",bevel=.19)
        w.box(0,5.575,1.503,22.844,.073,.111,"warm")
        for j in range(8):
            x=-9.714+j*2.771
            w.box(x,7.791,.393,2.583,3.103,.72,"slate",bevel=.121)
            w.box(x,7.817,.774,2.424,2.76,.136,"ink")
            for sub_ in (0,1,2):
                w.box(x-.781+sub_*.781,7.817,.871,.1,2.224,.118,"warm" if j%2 else "ice")
        plants(g,10.63,s*2.854,1.556,seed=211+s)
    for x in [-8,-3,2,7]:
        g.box((x,9.891,0),(.364,.906,20.122),"walnut",bevel=.144)
        g.box((x,9.412,0),(.119,.107,19.081),"warm")
    for i in range(17):
        g.box((-8.569+i*1.103,.018,0),(.731,.031,.056),"brass")
    g.text("C R E W    C O M M O N S",(9.631,.024,0),.334,"ivory",((0,0,-1),(-1,0,0)),max_width=4.371)


def cabin(g,b):
    g.material("linen","#eee7dd")
    g.material("duvet","#ba6047" if b else "#48767c")
    g.material("moss","#7d9468")
    g.material("rug","#806250" if b else "#405768")
    wall=Wall(g,(-3.925,0,0) if b else (3.925,0,0),"+x" if b else "-x")
    wall.box(0,1.63,.133,7.34,3.231,.247,"walnut",True,.093)
    wall.box(0,1.684,.248,7.173,2.93,.175,"oak",bevel=.084)
    wall.box(0,3.129,.35,7.124,.051,.089,"warm")
    beds=[-1.991,1.991] if b else [1.608]
    for i,x in enumerate(beds):
        for z,y,depth,h,m,width in [(1.584,.266,2.678,.479,"slate",1.937),
                                    (1.613,.487,2.713,.122,"oak",2.006),
                                    (1.643,.61,2.641,.244,"linen",1.941),
                                    (2.088,.761,1.796,.14,"duvet",1.969),
                                    (2.719,.831,.429,.085,"ivory",1.98)]:
            wall.box(x,y,z,width,h,depth,m,bevel=.122)
        wall.hit(x,.421,1.599,1.989,.842,2.764)
        wall.box(x,1.078,.419,2.15,1.608,.399,"slate",bevel=.106)
        wall.box(x,1.204,.617,1.963,.987,.11,"duvet")
        for s in [-1,1]:
            g.sphere(wall.at(x+s*.443,.804,.953),(.289,.143,.436),"linen",12,6)
            wall.box(x+s*.804,1.981,.652,.363,.213,.536,"brass",bevel=.069)
            wall.box(x+s*.804,1.852,.677,.294,.052,.447,"warm")
        wall.text(f"0{i+1}   /   "+("B" if b else "A"),x,2.573,.344,.261,"ivory")
        for j in range(5):
            wall.box(x-.741+j*.371,.879,2.713,.223,.017,.324,"duvet",bevel=.053)
    wall.box(0,.416,.91,1.377,.832,1.063,"walnut",True,.142)
    wall.box(0,.862,.914,1.426,.073,1.14,"porcelain",bevel=.119)
    plants(g,wall.at(0,0,.934)[0],wall.at(0,0,.934)[2],.83,.902,seed=3)
    if not b:
        for j in range(3):
            locker(wall,-1.348-.863*j,f"A{j+1}","mist",.821,.86)
    office=Wall(g,(0,0,-3.904),"+z")
    office.box(0,.491,.441,4.664,.953,.906,"walnut",True,.123)
    office.box(0,.976,.566,4.738,.117,1.172,"oak",bevel=.126)
    office.box(0,1.978,.139,4.694,1.636,.252,"porcelain",bevel=.093)
    monitor(office,0,1.873,2.031,1.047,"warm" if b else "ice","PERSONAL   /   JOURNAL",.313)
    office.box(0,1.063,.833,.961,.061,.422,"slate",bevel=.024)
    office.box(0,2.87,.429,4.865,.161,.913,"walnut",bevel=.075)
    office.box(0,2.782,.425,4.696,.081,.109,"warm")
    for s in (-1,1):
        office.box(s*1.656,1.941,.286,.834,1.166,.118,"walnut")
        office.box(s*1.656,1.945,.352,.704,1.012,.018,"blue" if s<0 else "teal")
        office.g.cyl(office.at(s*1.693,2.133,.372),.21,.028,"warm","z",23)
        for j in range(5):
            office.box(s*1.658,1.596+.071*j,.39,.606-.044*j,.043,.038,
                       "silver" if s>0 else "mist")
    chair(g,0,-2.021,0,"duvet")
    mug(g,1.128,1.045,-3.212,"duvet")
    for j in range(4):
        g.box((-1.591,1.067+j*.082,-3.169),(.616,.082,.55),["navy","red","ivory","blue"][j],yaw=j*9)
    g.box((0,.016,.304),(3.372,.034,3.382),"brass",bevel=.347)
    g.box((0,.031,.304),(3.217,.019,3.221),"rug",bevel=.322)
    if b:
        wall2=Wall(g,(3.917,0,0),"-x")
        for i in range(5):
            locker(wall2,-1.934+.918*i,"B"+str(i+1),"ivory",.868,.796)
        plants(g,3.241,3.131,1.24,seed=47)
    else:
        couch(g,-1.123,2.877,0,"duvet")
        plants(g,-3.277,2.883,1.194,seed=27)
        plants(g,3.067,-3.041,1.166,seed=32)
    # Recess the reading lights over the furniture. Keep the central aisle
    # clear for the shoulder camera even during a ceiling-height fill.
    for side in (-1,1):
        x=side*2.371
        g.box((x,3.744,0),(1.268,.108,2.113),"walnut",bevel=.134)
        g.box((x,3.687,0),(1.107,.026,1.924),"slate",bevel=.097)
        for k in (-1,1):
            g.cyl((x,3.655,k*.471),.38,.062,"brass",sides=24)
            g.cyl((x,3.623,k*.471),.34,.021,"warm",sides=24)
            g.cyl((x,3.609,k*.471),.246,.017,"porcelain",sides=24)
        for k in (-1,1):
            g.box((x+k*.516,3.659,0),(.027,.021,1.694),"warm")
