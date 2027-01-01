"""Deck 09. An enclosed orchard under an artificial day, with two growing galleries."""
from math import sin, cos, tau, pi
from random import Random
from geometry import X,Y,Z,add,mul,offset,sub,norm,cross
from architecture import Wall
from furnishing import ring, plants
import celestial


def leaf(g,origin,axis,rise,spread,w,paint,curl=.081):
    # A folded leaf silhouette with a raised midrib. Double-sided in glTF.
    normal=(-axis[2],0,axis[0])
    tip=add(offset(origin,axis,spread,Y,rise),mul(Y,-curl*.64))
    peak=offset(origin,axis,spread*.468,Y,rise*.52+curl)
    for s in (1,-1):
        edge=offset(peak,normal,w*s,Y,-w*.337)
        g.tri(origin,edge,peak,paint)
        g.tri(peak,edge,tip,paint)


def rosette(g,o,seed,radius,bloom):
    rng=Random(seed)
    for j in range(8):
        a=seed+j*2.4
        d=(cos(a),0,sin(a))
        leaf(g,o,d,(.34+j*.073)*radius,(1-j*.061)*radius,.245*radius,
             ("foliage_jade","foliage_moss","foliage_lime")[(seed+j)%3],.256*radius)
    if not bloom:
        return
    c=add(o,(0,1.33*radius,0))
    g.rod(o,c,.012,"foliage_jade",4)
    color=("foliage_gold","foliage_blush","foliage_shell")[seed%3]
    for i in range(6):
        a=tau*i/6
        leaf(g,c,(cos(a),0,sin(a)),.193*radius,.455*radius,.13*radius,color,rng.uniform(.054,.115)*radius)


def orchard(g):
    rng=Random(5007)
    x,z=-2.92,.88
    tree=(x,.723,z)
    g.cyl((x,.248,z),1.751,.469,"walnut",sides=32,solid=True)
    g.cyl((x,.483,z),1.818,.144,"honey",sides=32,solid=True)
    g.cyl((x,.549,z),1.427,.291,"trunk",sides=32)
    g.cyl((x,.674,z),1.314,.086,"forest",sides=32)
    g.block((x,1.968,z),(.863,3.908,.927))
    ring(g,(x,.409,z),1.725,.036,"warm",v=Z,segments=32)
    ring(g,(x,.677,z),1.393,.064,"brass",v=Z,segments=32)
    # Branches share a curved, tapered trunk. Clusters form an irregular crown
    # with open space under it, so the room remains readable from the entrance.
    trunk=[tree,(x+.317,1.43,z-.079),(x+.239,2.333,z+.038),
           (x-.111,3.305,z+.388),(x+.151,4.334,z+.511),(x+.603,5.153,z+.42)]
    for i,(a,b) in enumerate(zip(trunk,trunk[1:])):
        g.rod(a,b,.382-.062*i,"trunk",11,.321-.062*i)
        g.sphere(b,(.324-.06*i,)*3,"trunk",8,5)
    for i in range(12):
        a=tau*i/12
        end=offset(tree,(cos(a),0,sin(a)),1.227,Y,-.06)
        g.rod((x+.102,.987,z),end,.172,"trunk",7,.03)
        for j in range(2):
            start=offset(tree,(cos(a+j*.23),0,sin(a+j*.23)),1.079,Y,.01)
            rosette(g,start,93+i*2+j,.31,j==0)
    buds=[]
    for i in range(15):
        k=1+i%4
        a=.462+i*2.398
        h=3.45+(k-1)*.578+rng.random()*.483
        span=rng.uniform(1.81,2.641)-.155*(k-1)
        def branch(t,angle,height):
            return x+span*t*cos(angle),height,z+span*t*sin(angle)
        elbow=branch(.38,a+.129,trunk[k][1]+.864)
        fork=branch(.706,a-.062,h-.546)
        g.rod(trunk[k],elbow,.138-.013*k,"trunk",8,.103-.011*k)
        g.rod(elbow,fork,.105-.011*k,"bark",7,.064)
        for sign in [-1,1]:
            end=branch(rng.uniform(.886,1.08),a+.205*sign,h+sign*.242)
            g.rod(fork,end,.068,"bark",6,.019)
            buds.append(end)
        buds.append(add(fork,(0,.369,0)))
    for j,b in enumerate(buds):
        # Occlusion in the crown is approximated with colour stratification.
        # Avoid an opaque lump by scattering sprays around each fork.
        for n in range(31):
            a=2.4*n+rng.uniform(-.3,.3)
            r=rng.random()**.5
            h=(1-r)*.361+rng.uniform(-.198,.182)
            p=add(b,(.795*r*cos(a),h,.696*r*sin(a)))
            tone=rng.choice(("foliage_peach","foliage_pink","foliage_blush","foliage_shell") if h>.045
                            else ("foliage_wine","foliage_plum","foliage_pink"))
            if n%9==0:
                tone="foliage_jade"
            length=rng.uniform(.197,.511)
            leaf(g,p,(cos(a),0,sin(a)),rng.uniform(-.107,.234),length,length*.533,tone,.116)
            if n%4==0:
                leaf(g,p,(-sin(a),0,cos(a)),.236,.361,.179,"foliage_blush",.04)
    for i in range(59):
        angle=rng.uniform(0,tau)
        r=rng.uniform(1.791,2.735)
        pos=(x+r*cos(angle),.015,z+r*sin(angle))
        leaf(g,pos,(cos(i),0,sin(i)),.007,.061,.024,"foliage_pink",.003)


def gallery(g,s):
    # Each run is a planted rack, not a sheet of repeating cutouts.
    wall=Wall(g,(s*7.327,0,0),"-x" if s>0 else "+x")
    wall.box(0,3.756,.104,9.727,7.458,.231,"leafwall",True,.095)
    wall.box(0,2.346,.235,8.644,4.424,.129,"forest")
    wall.box(0,.376,.74,8.794,.752,1.521,"walnut",True,.112)
    wall.hit(0,2.394,.832,8.897,4.605,1.587)
    for i in range(4):
        y=.791+i*1.137
        wall.box(0,y,.821,8.933,.174,1.422,"honey",bevel=.076)
        wall.box(0,y+.074,.821,8.746,.142,1.221,"forest")
        wall.box(0,y-.11,1.407,8.758,.048,.181,"warm")
        for j in range(12):
            x=-3.927+.714*j
            wall.box(x,y+.24,.921,.658,.368,.911,"terracotta" if (s+i)%2 else "porcelain",bevel=.078)
            wall.box(x,y+.426,.921,.583,.031,.843,"trunk",bevel=.059)
            seed=478+107*i+j*3+s*73
            rosette(g,wall.at(x,y+.464,.912),seed,.312+.029*(j%3),i==2 or j%4==0)
    for x in (-4.39,-1.429,1.429,4.39):
        wall.box(x,2.997,1.454,.108,5.994,.156,"brass")
        wall.box(x,2.43,1.562,.041,4.536,.037,"ice")
    wall.box(0,5.363,.875,9.097,.447,1.571,"graphite",bevel=.121)
    wall.text("09   /   HERBS" if s>0 else "09   /   NURSERY",0,5.345,1.683,.204,"warm",4.117)
    wall.box(0,5.091,.856,8.843,.131,.813,"warm")
    wall.box(0,6.136,.675,9.339,.563,1.304,"oak",bevel=.083)
    for x in (-3.703,-1.536,.244,2.326,3.511):
        for j in range(2):
            start=wall.at(x+j*.256,6.284,1.246)
            height=8+(j*5+int(abs(x*8)))%12
            for i in range(height):
                a=x+.225*i+j
                p=add(start,(.144*sin(a+j),-.154*i,.249*sin(a+i*.152)))
                if i:
                    g.rod(prev,p,.016,"foliage_jade",4)
                leaf(g,p,(cos(i*3),0,sin(i*3)),-.157,.211,.081,
                     "foliage_moss" if i%2 else "foliage_jade",.044)
                prev=p


def greenhouse(g):
    for name,color in {
        "trunk":"#4c3229","bark":"#784837","honey":"#c69255","terracotta":"#bc6147","leafwall":"#24473e",
        "foliage_jade":"#407348","foliage_moss":"#689755","foliage_lime":"#9bbe51",
        "foliage_pink":"#ee8da6","foliage_shell":"#fff4dc","foliage_blush":"#ffd5cf","foliage_plum":"#ad536e",
        "foliage_peach":"#fdc0ad","foliage_wine":"#963551","foliage_gold":"#ffb844"}.items():
        g.material(name,color)
    # The rear wall is a display. There are no ship windows above the beds.
    w=Wall(g,(0,0,5.263),"-z")
    w.box(0,3.908,.121,13.606,7.369,.274,"forest",True,.113)
    w.box(0,3.994,.316,13.064,5.865,.142,"brass")
    w.box(0,3.994,.406,12.938,5.731,.117,"graphite")
    g.poster(celestial.render("outlook"),"Orchard",w.at(0,3.994,.487),12.738,5.573,"-z")
    for x in (-3.707,0,3.707):
        w.box(x,4.012,.552,.088,5.666,.172,"forest")
        w.box(x,4.012,.641,.015,5.637,.021,"brass")
    w.box(0,.613,.77,11.896,1.171,1.528,"walnut",True,.136)
    w.box(0,1.154,.936,11.993,.136,1.374,"honey",bevel=.09)
    w.box(0,.286,1.545,11.553,.069,.071,"warm")
    for i in range(13):
        rosette(g,w.at((i-6)*.878,1.235,.971),5+i,.398,i%3!=0)
    for side in (-1,1):
        gallery(g,side)
    orchard(g)
    # Free paths around the orchard. A low seat and a growing island sit opposite it.
    g.box((3.463,.38,.46),(2.357,.761,4.258),"forest",solid=True,bevel=.32)
    g.box((3.463,.816,.46),(2.496,.148,4.377),"honey",bevel=.279)
    g.box((3.463,.913,.46),(2.131,.071,3.911),"trunk",bevel=.205)
    g.box((2.208,.402,.46),(.066,.078,3.921),"warm")
    for i in range(3):
        for j in range(6):
            rosette(g,(2.831+i*.618,.953,-1.051+j*.622),906+i*33+j,.362,j%3==0 or i==2)
    g.box((1.94,.217,.194),(.796,.419,2.987),"walnut",True,.167)
    g.box((1.936,.455,.194),(.902,.103,3.151),"honey",bevel=.176)
    for j in (-1,1):
        g.box((1.918,.574,.194+j*.684),(.787,.155,1.258),"sage",bevel=.162)
    for x in (-2.981,3.131):
        for r,y in [(2.173,6.897),(1.794,6.696)]:
            ring(g,(x,y,.48),r,.094,"brass",v=Z,segments=48)
            ring(g,(x,y-.073,.48),r,.051,"warm",v=Z,segments=48)
            for j in range(4):
                a=j*tau/4
                g.cyl((x+r*cos(a),(7.796+y)/2,.48+r*sin(a)),.026,7.796-y,"steel",sides=7)
    for x in (-5.721,-2.988,0,2.988,5.721):
        g.box((x,7.301,0),(.26,.612,10.49),"honey",bevel=.073)
        g.box((x,6.981,0),(.119,.046,9.687),"warm")
    for x in (-1.007,1.012):
        g.box((x,.005,-.766),(.042,.013,8.469),"brass")
    # Accessible from the entry, out of the door's central clear lane.
    p=Wall(g,(-2.386,0,-4.661),"+z")
    p.box(0,.527,0,1.104,1.031,.592,"forest",True,.098)
    p.box(0,1.064,.046,1.316,.119,.813,"brass",True,.056)
    p.box(0,1.429,-.123,1.192,.705,.155,"graphite",True,.055)
    p.box(0,1.428,-.039,1.093,.613,.041,"forest")
    p.text("GROW LIGHTS",0,1.544,.009,.102,"warm",1.017)
    p.text("DAY   /   CYCLE   /   NIGHT",0,1.352,.009,.061,"lamp",1.008)
    for i in (-1,0,1):
        p.box(.34*i,1.147,.257,.231,.061,.121,("warm","green","ice")[i+1],bevel=.015)
    for s in (-1,1):
        plants(g,s*4.973,-3.557,1.198,seed=s+5)
    g.faces["forest"].extend(g.faces.pop("red",[]))
