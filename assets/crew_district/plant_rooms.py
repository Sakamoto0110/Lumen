"""Fixtures for the maintenance street, avionics gallery and life-support plants."""
from math import sin,cos,tau,pi
from geometry import X,Y,Z,add,mul
from architecture import Wall
from furnishing import ring, monitor, chair, mug, locker


def rails(w,x,y,z,width,count=3):
    for i in range(count):
        w.box(x,y+.083*i,z,width,.038,.022,"rubber")
        w.box(x,y+.083*i+.019,z+.019,width,.009,.021,"silver")


def desk(w,x,width,label,tint,depth=1.01):
    w.box(x,.38,.504,width-.23,.76,.85,"graphite",True,.084)
    w.box(x,.725,.472,width-.11,.279,.968,"steel",bevel=.094)
    w.box(x,.884,.541,width,.093,depth,"silver",bevel=.071)
    w.box(x,.940,.692,width*.47,.058,.39,"graphite",bevel=.04)
    for i in range(3):
        w.box(x,.971,.627+i*.084,width*.398,.014,.041,"slate")
    for i in range(6):
        w.box(x+.325*width,.942,.521+i*.068,.177,.023,.039,tint if i==4 else "black")
    monitor(w,x,1.644,min(1.99,width-.34),.995,tint,label,.221)
    for s in (-1,1):
        w.box(x+s*(width*.5-.28),.415,.967,.155,.65,.105,"alloy")
        w.box(x+s*(width*.5-.28),.612,1.023,.108,.047,.026,tint)
    w.hit(x,.545,.613,width,.882,.971)


def lane(g,x,z,span,axis="x",accent="amber"):
    flip=axis=="z"
    for side in (-1,1):
        for offset,thick,mat in [(1.081,.063,accent),(1.196,.017,"mist")]:
            g.box((x+(offset*side if flip else 0),.006,z+(0 if flip else offset*side)),
                  (thick,.014,span) if flip else (span,.014,thick),mat)
        count=max(2,round(span/.56))
        for i in range(count):
            a=span*((i+.5)/count-.5)
            g.box((x+(.961*side if flip else a),.007,z+(a if flip else .961*side)),
                  (.128,.015,.048) if flip else (.048,.015,.128),"mist")


def electrical(g):
    lane(g,0,0,10.68,"z")
    main=Wall(g,(-2.48,0,0),"+x")
    main.box(0,1.51,.223,10.583,2.898,.431,"graphite",True,.067)
    main.box(0,2.917,.591,10.15,.291,.685,"black",bevel=.06)
    main.text("05     /     DISTRIBUTION",0,2.919,.946,.154,"warm",3.94)
    for i in range(7):
        x=(i-3)*1.443
        main.box(x,1.49,.577,1.406,2.703,.385,"mist",bevel=.033)
        main.box(x,.916,.801,1.276,1.357,.071,"steel")
        main.box(x,1.94,.819,1.274,.532,.092,"navy",bevel=.028)
        main.box(x,2.507,.809,1.291,.327,.162,"ivory",bevel=.021)
        main.text(f"BUS    {i+1:02}",x,2.514,.902,.126,"slate")
        main.box(x-.491,2.532,.911,.055,.283,.027,"amber")
        for j in range(7):
            main.box(x-.464+j*.158,1.997,.874,.091,.098,.026,"green" if (i+j)%4 else "warm")
            main.box(x-.464+j*.158,1.864,.882,.052,.129,.086,"silver")
        for j in range(3):
            y=.487+j*.404
            main.box(x,y,.849,1.191,.361,.068,"cloud")
            main.box(x+.412,y,.916,.144,.142,.094,"red" if j==2 else "graphite")
            main.box(x+.412,y,.969,.065,.093,.019,"white")
            rails(main,x-.192,y-.086,.896,.574)
        for j in (-1,1):
            main.box(x+j*.645,1.456,.799,.023,2.518,.184,"silver")
    main.hit(0,1.463,.663,10.53,2.916,.611)
    aft=Wall(g,(2.48,0,0),"-x")
    for s in (-1,1):
        for j in range(3):
            locker(aft,s*(2.2+j*1.023),("N" if s==1 else "S")+str(j+1),"slate",.979,.812)
        for i in range(3):
            g.cyl((s*(1.159+i*.326),3.462,0),.112,11.58,("blue","amber","graphite")[i],"z",9)
        for z in (-4.692,-2.484,.0,2.484,4.692):
            g.box((s*1.468,3.351,z),(1.241,.099,.172),"alloy")
            g.box((s*1.468,3.289,z),(.898,.041,.11),"lamp")
    desk(Wall(g,(0,0,-5.85),"+z"),0,3.164,"POWER  /  02","signal")
    side=Wall(g,(0,0,5.833),"-z")
    side.box(0,1.718,.123,3.471,2.877,.261,"steel",True,.111)
    side.box(0,1.716,.263,3.319,2.647,.03,"glass")
    for k in range(4):
        x=(k-1.5)*.677
        side.box(x,1.64,.295,.559,1.52,.039,"navy")
        for j in range(7):
            side.box(x,.998+.214*j,.333,.471,.159,.038,"warm" if j+k<8 else "slate")
    side.text("AUXILIARY    /    CHARGE",0,2.788,.312,.144,"lamp")
    g.faces["amber"].extend(g.faces.pop("red",[]))


def mechanical(g):
    lane(g,0,0,11.47)
    side=Wall(g,(0,0,-3.465),"+z")
    side.box(0,2.947,.319,11.37,.614,.569,"graphite",bevel=.083)
    side.text("05   /   MECHANICAL      •      BENCH   2",0,2.969,.621,.225,"lamp")
    for i in (-1,1):
        x=i*2.787
        side.box(x,1.81,.216,5.328,1.745,.387,"steel",bevel=.082)
        side.box(x,.478,.658,5.211,.896,1.294,"graphite",True,.092)
        side.box(x,.947,.721,5.368,.108,1.401,"silver",bevel=.076)
        side.box(x,2.643,.491,5.251,.078,.824,"amber")
        side.box(x,2.592,.767,4.931,.04,.173,"lamp")
        for j in range(4):
            pos=x+j*1.235-1.848
            side.box(pos,.502,1.318,1.191,.738,.125,"alloy",bevel=.03)
            for k in range(3):
                side.box(pos,.29+k*.214,1.394,1.133,.194,.042,"steel")
                side.box(pos,.33+k*.214,1.425,.504,.031,.039,"mist")
            for k in range(4):
                side.box(pos,1.28+k*.318,.416,1.171,.024,.021,"slate")
        monitor(side,x-i*1.318,1.949,1.796,.945,"signal",f"BENCH  /  {2+i:02}",.497)
        for n in range(3):
            cx=x+i*(.273+n*.791)
            r=(.239,.289,.186)[n]
            g.cyl(side.at(cx,1.062,.965),r+.049,.153,"graphite",sides=14)
            g.cyl(side.at(cx,1.256,.965),r,.237,"alloy",sides=14)
            g.cyl(side.at(cx,1.381,.965),r*.599,.064,"brass",sides=14)
            g.cyl(side.at(cx,1.424,.965),r*.309,.027,"rubber",sides=14)
        for n in range(5):
            at=x+i*(.169+n*.568)
            ring(g,side.at(at,2.122,.472),.121+.05*(n%2),.03,"silver",segments=13)
            side.box(at,1.898,.497,.078,.243,.064,"amber")
    rack=Wall(g,(0,0,3.465),"-z")
    rack.box(0,1.42,.355,10.912,2.771,.656,"graphite",True,.108)
    for s in (-1,1):
        rack.box(s*3.711,1.511,.861,2.847,2.278,.487,"slate",bevel=.098)
        for j in range(3):
            y=.766+j*.746
            rack.box(s*3.711,y-.261,1.137,2.893,.15,.914,"silver")
            for i in range(3):
                x=s*(2.871+i*.861)
                rack.box(x,y,1.189,.761,.46,.762,["navy","steel","ochre"][(i+j)%3],bevel=.044)
                rack.box(x,y+.121,1.59,.324,.071,.041,"rubber")
                rack.text(f"{'A' if s<0 else 'B'}{j*3+i+1}",x,y-.064,1.583,.092,"white")
        rack.hit(s*3.711,1.413,.974,2.925,2.818,1.238)
        g.box((s*3.672,3.122,0),(.172,.337,6.85),"amber")
        g.box((s*3.672,2.955,0),(.14,.046,5.801),"steel")
    rack.text("FABRICATION",0,2.584,.704,.186,"warm")
    rack.box(0,.45,.971,3.927,.9,2.174,"slate",True,.139)
    for s in (-1,1):
        rack.box(s*1.701,1.447,1.434,.193,1.664,1.142,"alloy")
        rack.box(s*1.701,1.482,2.006,.121,1.541,.077,"amber")
    rack.box(0,2.216,1.432,3.661,.134,1.099,"steel")
    rack.box(0,2.131,1.988,3.319,.058,.044,"ice")
    rack.box(.36,1.965,1.534,.833,.36,.68,"amber")
    rack.box(.36,1.708,1.53,.227,.177,.224,"silver")
    for i in range(5):
        g.cyl(rack.at(.36,.963+.101*i,1.54),.561-i*.041,.101,"brass" if i%2 else "steel",sides=14)
    desk(Wall(g,(6.232,0,0),"-x"),0,3.727,"FABRICATION  /  02","cyan")
    g.faces["amber"].extend(g.faces.pop("red",[]))

def equipment(g):
    """The room directly over CDC houses recording, playback and shipboard data. Leave a clear centre run."""
    g.material("indicator","#89adff",.81)
    g.material("patch","#485777")
    g.material("shell","#202a43")
    lane(g,0,0,9.18,"z","blue")
    desk(Wall(g,(0,0,-5.112),"+z"),0,4.382,"ARCHIVE  /  03","ice")
    for side in (-1,1):
        rack=Wall(g,(4.854*side,0,0),"-x" if side>0 else "+x")
        for idx in range(3):
            z=(idx-1)*3.074
            rack.box(z,1.634,.11,2.988,3.213,.38,"graphite",True,.07)
            rack.box(z,1.647,.298,2.853,3.024,.084,"shell",bevel=.033)
            for n in range(10):
                y=.441+n*.249
                rack.box(z,y,.362,2.74,.211,.06,"slate")
                for segment in range(3):
                    at=z+(segment-1)*.89
                    rack.box(at,y,.401,.842,.178,.034,"navy")
                    rack.box(at-.225,y,.423,.301,.059,.021,"cyan" if (n+segment+idx)%7==1 else "steel")
                    rack.box(at+.24,y,.424,.23,.019,.012,"black")
                    rack.box(at+.264,y+.051,.424,.105,.015,.023,"green")
            rack.box(z,2.948,.362,2.788,.22,.042,"patch")
            rack.text(f"BANK    {idx+(4 if side>0 else 1):02}",z,2.948,.394,.137,"lamp")
        for j in range(4):
            x=2.46*side
            z=(j-1.5)*1.57
            case=Wall(g,(x,0,z),"-x" if side>0 else "+x")
            case.box(0,1.296,0,1.436,2.592,1.014,"steel",True,.092)
            case.box(0,1.359,.514,1.329,2.363,.046,"shell",bevel=.027)
            case.box(0,2.394,.565,1.21,.171,.105,"graphite")
            case.text(f"REC    /    {j+(5 if side>0 else 1):02}",0,2.399,.625,.1,"ice")
            case.box(0,.226,.54,1.188,.089,.034,"indicator")
            for i in range(8):
                y=.469+i*.242
                case.box(0,y,.558,1.176,.208,.092,"patch" if not i%4 else "graphite",bevel=.016)
                case.box(-.149,y,.606,.581,.11,.023,"rubber")
                for n in range(5):
                    case.box(.255+n*.052,y,.619,.027,.029,.015,
                             ["alloy","green","indicator","alloy","cyan"][(n+i+2*j)%5])
            for k in (-1,1):
                case.box(.618*k,1.344,.575,.034,2.163,.044,"silver")
                case.box(.612*k,1.947,.609,.031,.523,.036,"indicator")
            g.box((x,2.691,z),(1.155,.217,1.501),"graphite",bevel=.137)
            for i in range(2):
                x0=x+(i-.5)*.465
                g.cyl((x0,3.213,z),.128,.961,"alloy" if i else "blue",sides=8)
                g.cyl((x0,2.857,z),.172,.125,"silver",sides=10)
        g.box((side*2.461,3.414,0),(1.158,.274,9.83),"shell")
        g.box((side*1.862,3.377,0),(.049,.128,9.32),"indicator")
        g.box((side*1.533,3.29,0),(.081,.178,9.19),"steel")
        g.box((side*1.533,3.21,0),(.064,.044,9.13),"lamp")
    g.faces["blue"].extend(g.faces.pop("red",[]))


def rotor(g):
    """A single instanced slow fan. Pivot is local Z. Housing and ribs live in the fixed room."""
    for j in range(9):
        phase=tau*j/9
        def a(r,t,z):
            return r*cos(phase+t),r*sin(phase+t),z
        for band in range(5):
            r=.245+band*.187
            sweep=(r-.24)*.343
            u=band*.002
            for front,sgn in ((.018,1),(-.018,-1)):
                pts=[a(r,sweep,front+.06-u),a(r+.187,sweep+.064,front+.058-u),
                     a(r+.187,sweep+.362,front-.069+u),a(r,sweep+.298,front-.071+u)]
                g._face(pts if sgn==1 else pts[::-1],"amber" if band==4 else "alloy" if j%3 else "silver")
            g.quad(a(r,sweep,.078-u),a(r,sweep,.042-u),
                   a(r+.187,sweep+.064,.04-u),a(r+.187,sweep+.064,.076-u),"steel")
    g.cyl((0,0,0),.336,.257,"graphite","z",24)
    g.cyl((0,0,.153),.249,.109,"mist","z",24)
    g.cyl((0,0,.216),.149,.045,"steel","z",15)
    g.box((.096,0,.244),(.152,.055,.032),"lamp")


def atmosphere(g):
    g.material("supply","#377594")
    back=Wall(g,(0,0,-4.98),"+z")
    back.box(0,3.698,.21,9.36,7.322,.39,"slate",True,.115)
    # Two recessed fan faces sit behind fixed, distinct cages.
    for side in (-1,1):
        x=side*2.106
        for y,radius,depth,mat in [(4.633,1.88,.405,"graphite"),(4.633,1.716,.522,"alloy"),
                                   (4.633,1.453,.629,"steel"),(4.633,1.286,.673,"black")]:
            g.cyl(back.at(x,y,depth),radius,.11,mat,"z",32)
        for r,t,m in [(1.607,.052,"ice"),(1.324,.076,"silver"),(.526,.021,"steel"),(.993,.026,"steel")]:
            ring(g,back.at(x,4.633,1.214),r,t,m,segments=36)
        for j in range(10):
            a=tau*j/10
            g.rod(back.at(x+.383*cos(a),4.633+.383*sin(a),1.211),
                  back.at(x+1.311*cos(a),4.633+1.311*sin(a),1.211),.022,"steel",6)
        back.box(x,1.399,.566,3.81,2.393,.873,"graphite",True,.116)
        back.box(x,1.384,1.015,3.56,2.156,.049,"supply")
        for j in range(10):
            back.box(x,.696+.156*j,1.12,3.28,.088,.18,"slate")
            back.box(x,.729+.156*j,1.213,3.28,.025,.022,"mist")
        back.text("RETURN" if side==1 else "SUPPLY",x,.453,1.071,.152,"lamp")
        back.box(x,2.546,.893,3.668,.037,.289,"cyan")
        plant=Wall(g,(4.976*side,0,0),"-x" if side>0 else "+x")
        for i in range(4):
            z=-2.931+2.071*i
            u=side*z
            g.cyl(plant.at(u,3.161,.879),.619,6.232,"silver",sides=16)
            g.cyl(plant.at(u,6.837,.879),.461,1.804,"steel",sides=15)
            for y,d,rad,m in [(.233,.461,.803,"slate"),(.578,.214,.737,"supply"),(2.34,.164,.71,"steel"),
                              (2.513,.072,.726,"ice"),(4.729,.192,.697,"slate"),(6.202,.249,.758,"supply")]:
                g.cyl(plant.at(u,y,.879),rad,d,m,sides=16)
            plant.box(u,1.471,1.486,.681,1.25,.153,"graphite",bevel=.051)
            plant.text(f"F   /   {i+1:02}",u,1.873,1.576,.095,"white")
            rails(plant,u,1.123,1.568,.516,7)
            plant.box(u,1.003,1.592,.505,.047,.038,"green")
        plant.hit(0,3.21,.801,8.667,6.412,1.72)
        for n in range(4):
            x=1.986*side+n*.454*side
            g.cyl((x,7.103,0),.182,9.711,"silver" if n else "supply","z",12)
        g.box((side*2.8,6.844,.823),(2.842,.341,7.96),"graphite")
        g.box((side*1.42,6.793,.823),(.189,.227,7.91),"lamp")
    deck=Wall(g,(0,0,-3.69),"+z")
    deck.box(0,.511,.761,4.707,.987,1.158,"graphite",True,.099)
    deck.box(0,.976,.805,4.889,.143,1.267,"silver",bevel=.149)
    for side in (-1,1):
        monitor(deck,side*1.193,1.605,2.09,.974,"green" if side<0 else "cyan",
                "AIR    /    RETURN" if side>0 else "AIR    /    SUPPLY",.642)
        for j in range(7):
            deck.box(side*1.196+(j-3)*.235,1.073,1.219,.187,.068,.126,
                     "green" if j==3 else "amber" if not j else "steel",bevel=.028)
    deck.hit(0,1.586,.551,4.552,1.095,.352)
    back.text("AIR   CYCLE",0,6.578,.458,.221,"lamp",1.931)
    lane(g,0,1.17,6.578,"z","teal")
    g.faces["supply"].extend(g.faces.pop("red",[]))


def level_indicator(g, source):
    """An indicator scales about its base. Its transform comes from the water ledger."""
    g.material("source","#50ecf1" if source else "#b4eec6",.613)
    g.material("edge","#39a1cc" if source else "#3cbd97",.291)
    g.box((0,.5,0),(.122,1.,1.007),"edge",bevel=.042)
    for s in (1,-1):
        g.box((-.067,.5,s*.392),(.014,1.,.082),"source")
    g.box((0,.9965,0),(.136,.007,1.032),"lamp")


def waterworks(g):
    g.material("ocean","#166e8f")
    g.material("vessel","#235b74",.06,.42,.21)
    g.material("chrome","#a8c4ce",0,.62,.23)
    g.material("mistlight","#54dff5",.48)
    lane(g,-.975,0,9.42,"x","ocean")
    back=Wall(g,(5.993,0,0),"-x")
    back.box(0,3.489,.212,4.937,6.933,.441,"graphite",True,.16)
    back.box(0,3.573,.471,4.653,6.454,.114,"navy",bevel=.103)
    back.text("WATER   /   2130 m³",0,6.332,.542,.184,"ice",2.003)
    for s in (-1,1):
        x=1.139*s
        back.box(x,3.579,.571,1.237,4.36,.128,"black")
        back.box(x,3.566,.637,.023,4.204,.062,"alloy")
        back.text("RESERVE" if s<0 else "IN USE",x,5.977,.582,.178,"lamp",1.55)
        for i in range(21):
            y=1.473+i*.21
            back.box(x+s*.734,y,.596,.194 if not i%5 else .337,.019,.076,"ice" if not i%5 else "silver")
            if not i%5:
                back.text(str(i*5),x-s*.829,y,.682,.082,"mist")
        for j in range(2):
            cx=(-2.211,2.174)[j]
            z=s*4.202
            # Compression collars, light wells and return tubes.
            g.block((cx,3.591,z),(2.974,7.088,2.974))
            g.cyl((cx,3.654,z),1.538,6.074,"vessel",sides=32)
            for y,r,h,m in [(.271,1.729,.531,"graphite"),(.612,1.661,.201,"chrome"),
                            (.777,1.603,.089,"mistlight"),(.945,1.63,.133,"ocean"),
                            (3.579,1.64,.196,"chrome"),(5.916,1.621,.184,"ocean"),
                            (6.102,1.596,.141,"mistlight"),(6.454,1.69,.559,"alloy"),
                            (6.893,1.761,.423,"steel"),(7.419,1.182,.94,"ocean")]:
                g.cyl((cx,y,z),r,h,m,sides=30)
            for i in range(10):
                a=i*tau/10
                d=(cos(a),0,sin(a))
                g.cyl(add((cx,3.678,z),mul(d,1.551)),.07,5.866,"silver",sides=7)
                g.cyl(add((cx,4.757,z),mul(d,1.608)),.024,2.003,"mistlight",sides=5)
                g.cyl(add((cx,2.283,z),mul(d,1.568)),.035,2.211,"ocean",sides=5)
            track=Wall(g,(cx,0,z),"-z" if s==1 else "+z")
            track.box(0,2.276,1.612,1.076,1.984,.179,"graphite",bevel=.073)
            track.box(0,2.289,1.717,.919,1.807,.059,"ocean")
            track.text(f"{'A' if s<0 else 'B'}{j+1}",0,2.747,1.765,.371,"lamp")
            track.text("FILTER",0,2.341,1.765,.131,"ice")
            rails(track,0,1.612,1.764,.676,6)
            g.block((cx,.56,z),(2.948,1.121,3.232))
        for i in range(3):
            z=s*(1.408+.296*i)
            g.cyl((0,6.471,z),.121,11.811,"alloy" if i!=1 else "ocean","x",12)
        g.box((-.652,6.041,s*2.081),(9.604,.703,.637),"graphite",bevel=.123)
        g.box((-.652,5.679,s*2.081),(9.527,.094,.262),"lamp")
        for j in range(4):
            g.box((j*2.469-3.703,6.757,0),(.253,.209,4.731),"chrome")
            g.box((j*2.469-3.703,7.253,0),(.153,1.014,.255),"steel")
        g.cyl((0,3.78,s*6.173),.336,10.853,"steel","x",12)
    lectern=Wall(g,(3.477,0,0),"-x")
    lectern.box(0,.419,.178,2.996,.838,1.152,"slate",True,.113)
    lectern.box(0,.895,.209,3.183,.184,1.26,"silver",bevel=.136)
    for i in (-1,1):
        monitor(lectern,i*.755,1.432,1.333,.722,"cyan" if i==-1 else "green",
                "RESERVE  02" if i==-1 else "RETURN  03",.155)
        lectern.box(i*.755,1.014,.629,1.229,.064,.336,"steel",bevel=.042)
        for j in range(5):
            lectern.box(i*.755+(j-2)*.207,1.066,.652,.146,.054,.134,
                        "green" if not j else "ice" if j==4 else "alloy",bevel=.019)
    lectern.hit(0,1.284,.115,2.989,.838,.326)
    lectern.text("L3    /    RESERVE",0,.567,.762,.126,"cyan")
    g.faces["ocean"].extend(g.faces.pop("red",[]))
