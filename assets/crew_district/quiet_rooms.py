"""Individual sleeping bays, a watch lounge and the four-bed infirmary."""
from math import sin, tau
from geometry import Z
from architecture import Wall
from furnishing import ring,monitor,plants,locker,chair,mug
from plant_rooms import rails, lane


def bed(w,x,index,warm):
    cloth=("plum","sage","marine","ember")[index] if warm else "linen"
    frame="walnut" if warm else "steel"
    light="warm" if warm else "ice"
    w.box(x,.373,1.608,1.254,.536,2.523,frame,bevel=.112)
    w.box(x,.612,1.612,1.638,.141,2.796,"oak" if warm else "silver",bevel=.144)
    w.box(x,.781,1.61,1.491,.216,2.686,"porcelain" if warm else "cloud",bevel=.141)
    w.box(x,.899,2.023,1.496,.153,1.954,cloth,bevel=.153)
    w.box(x,.984,1.234,1.424,.057,.257,"ivory",bevel=.064)
    w.box(x,1.181,.341,1.728,1.382,.319,frame,bevel=.091)
    w.box(x,1.441,.495,1.637,.607,.103,"taupe" if warm else "aqua",bevel=.026)
    w.box(x,.344,2.877,1.193,.377,.077,cloth)
    w.hit(x,.52,1.587,1.617,1.04,2.905)
    w.g.sphere(w.at(x,.983,.842),(.301,.148,.566) if w.flip else (.566,.148,.301),"linen",16,7)
    # Soft panel in the headboard, a fold in the duvet and a personal reading lamp.
    w.box(x,.984,2.691,1.439,.037,.363,"taupe" if warm else "aqua",bevel=.064)
    for i in range(4):
        w.box(x-.509+.34*i,1.004,2.682,.238,.027,.238,cloth,bevel=.032)
    for s in (-1,1):
        w.box(x+s*.679,1.995,.547,.267,.153,.671,frame,bevel=.063)
        w.box(x+s*.679,1.898,.638,.228,.044,.432,light,bevel=.042)
        if warm:
            w.box(x+s*.817,.448,1.73,.059,.042,2.402,"warm")
        else:
            for v in (.983,2.504):
                w.g.cyl(w.at(x+s*.731,.17,v),.141,.097,"rubber",axis=w.facing[1],sides=9)
                w.box(x+s*.739,.429,v,.084,.516,.139,"silver")
                w.box(x+s*.728,.888,v,.052,.487,.069,"silver")
            w.box(x+s*.729,1.15,1.754,.071,.058,1.607,"porcelain",bevel=.031)
            w.box(x+s*.729,1.014,1.871,.061,.17,1.002,"aqua",bevel=.025)


def privacy(w,x,start,end,mat):
    w.g.rod(w.at(x,3.145,.41),w.at(x,3.145,3.577),.031,"silver",9)
    n=24
    for j in range(n):
        z=start+(end-start)*(j+.5)/n
        xx=x+.078*sin(tau*j/4)
        w.box(xx,1.784,z,.083,2.433,(end-start)/n+.042,mat)
        w.box(xx,2.828,z,.086,.069,(end-start)/n+.047,"ivory")
        if not j%2:
            w.box(xx,3.069,z,.019,.141,.056,"silver")
    w.hit(x,1.679,(end+start)/2,.168,2.7,end-start)


def infirmary(g):
    g.material("marine","#146f84")
    g.material("aqua","#55b4b7")
    g.material("linen","#dfeef3")
    g.material("pale","#9acfd4")
    g.material("sea","#357b81")
    g.faces["aqua"].extend(g.faces.pop("red",[]))
    g.faces["pale"].extend(g.faces.pop("cloud",[]))
    g.faces["mist"].extend(g.faces.pop("alloy",[]))
    lane(g,0,1.07,9.35,"z","marine")
    for s in (-1,1):
        w=Wall(g,(s*5.346,0,0),"-x" if s>0 else "+x")
        w.box(0,1.623,.123,10.783,3.222,.214,"linen",True,.069)
        w.box(0,2.856,.289,10.794,.312,.193,"marine")
        w.box(0,3.139,.258,10.775,.091,.18,"lamp")
        w.box(0,.273,.253,10.761,.348,.146,"steel")
        for j in range(2):
            x=-2.667+j*5.2
            index=j+(0 if s<0 else 2)
            bed(w,x,index,False)
            w.text(f"BAY    {index+1:02}",x,2.858,.404,.184,"lamp")
            monitor(w,x+1.621,1.671,1.19,.614,"green",f"BAY    {index+1:02}  /  02",.383)
            w.box(x+1.606,.539,.641,1.191,1.078,.896,"silver",True,.094)
            for k in range(3):
                w.box(x+1.606,.259+.299*k,1.115,1.049,.251,.068,"white")
                w.box(x+1.606,.347+.299*k,1.156,.483,.039,.041,"marine")
            for n in range(3):
                w.g.cyl(w.at(x+1.325+.19*n,1.191,.788),.071,.226,"white",sides=9)
                w.g.cyl(w.at(x+1.325+.19*n,1.317,.788),.072,.046,"aqua",sides=9)
            privacy(w,x-1.234,.491,2.59 if (index==0 or index==3) else 1.584,"pale")
            w.box(x,3.277,1.855,1.689,.214,2.633,"white",bevel=.181)
            w.box(x,3.153,1.855,1.471,.057,2.421,"ice",bevel=.122)
            w.box(x,3.471,1.855,.913,.552,1.772,"alloy",bevel=.052)
            w.box(x-1.697,1.626,.272,.252,1.986,.082,"silver")
        w.box(0,.009,3.256,10.467,.019,.092,"aqua")
    north=Wall(g,(0,0,-5.973),"+z")
    north.box(0,1.674,.217,6.127,3.24,.406,"marine",True,.141)
    north.box(0,1.688,.444,5.848,2.96,.17,"sea",bevel=.084)
    north.text("INFIRMARY",0,1.901,.556,.255,"lamp",1.94)
    north.text("DECK   09     /     CARE",0,1.62,.556,.105,"ice",1.78)
    pulse=[(-1.721,0),(-.631,0),(-.464,.12),(-.291,-.237),(-.091,.361),(.116,-.134),(.251,0),(1.724,0)]
    for a,b in zip(pulse,pulse[1:]):
        g.rod(north.at(a[0],2.44+a[1],.567),north.at(b[0],2.44+b[1],.567),.021,"lamp",7)
    north.box(0,.514,1.408,4.176,1.028,1.153,"white",True,.184)
    north.box(0,1.071,1.436,4.25,.118,1.163,"aqua",bevel=.192)
    north.box(0,.68,1.984,3.964,.126,.052,"marine",bevel=.023)
    for s in (-1,1):
        north.box(s*1.458,1.324,1.277,.093,.468,.13,"silver")
        monitor(north,s*1.458,1.503,.838,.466,"cyan","INTAKE   /   03" if s<0 else "INTAKE   /   04",1.285)
        for j in range(2):
            locker(Wall(g,(0,0,5.934),"-z"),s*(2.276+.799*j),f"M{j+2+s}","cloud",.774)
        plants(g,s*2.894,-3.911,.864,seed=7+2*s)


def quarters(g):
    for name,color in [("marine","#426b83"),("plum","#8a5872"),("ember","#c25f46"),
                       ("linen","#f6eee0"),("taupe","#cb9b76"),("rug","#485269")]:
        g.material(name,color)
    for s in (-1,1):
        w=Wall(g,(0,0,s*5.828),"-z" if s==1 else "+z")
        w.box(0,1.669,.106,10.701,3.31,.223,"walnut",True,.064)
        w.box(0,1.648,.231,10.419,3.006,.083,"oak")
        w.box(0,3.031,.274,10.413,.067,.07,"warm")
        w.box(0,2.639,.434,10.191,.153,.565,"walnut")
        for i in range(2):
            x=-2.389+4.778*i
            index=i+(2 if s>0 else 0)
            bed(w,x,index,True)
            w.text(f"C    /    {index+1:02}",x,2.297,.314,.231,"porcelain")
            locker(w,x-1.536,f"C{index+1}","steel",.774,.931)
            w.box(x+1.39,.384,.731,.861,.768,.804,"walnut",True,.071)
            w.box(x+1.39,.803,.723,.889,.073,.875,"taupe",bevel=.084)
            if index%2==0:
                u,_,v=w.at(x+1.368,0,.698)
                plants(g,u,v,.556,.852,index+13)
            else:
                for j in range(4):
                    w.box(x+1.374,.857+j*.066,.773,.437,.064,.32,
                          ("navy","ochre","white","plum")[j])
                w.box(x+1.453,1.791,.291,.706,1.022,.112,"walnut")
                w.box(x+1.453,1.794,.353,.624,.892,.045,"navy")
                g.cyl(w.at(x+1.428,1.917,.388),.201,.022,"warm","z",24)
                for j in range(4):
                    w.box(x+1.48,1.516+.075*j,.401,.437+j*.044,.039,.024,"marine")
        privacy(w,0,.408,3.474,"taupe")
    desk=Wall(g,(-5.94,0,0),"+x")
    desk.box(0,1.618,.222,5.731,3.22,.436,"walnut",True,.129)
    desk.box(0,.481,.71,5.006,.961,1.407,"oak",True,.112)
    desk.box(0,1.002,.882,5.261,.122,1.438,"taupe",bevel=.089)
    for s in (-1,1):
        monitor(desk,s*1.266,1.797,1.926,1.021,"warm" if s==1 else "ice","PERSONAL   /   JOURNAL",.489)
        desk.box(s*1.266,1.089,1.127,1.027,.053,.316,"slate",bevel=.061)
        chair(g,-3.728,-s*1.242,90,"marine" if s<0 else "plum")
        mug(g,-4.696,1.065,-s*1.998,"sage")
        for j in range(8):
            book=.148*j+1.028
            h=.384+.027*(j*7%5)
            desk.box(s*book,2.472+h/2,.648,.119,h,.43,
                     ("ivory","sage","ochre","plum","marine")[j%5])
        plants(g,4.462,s*2.733,1.152,seed=17+s)
    desk.box(0,2.421,.632,5.006,.105,.851,"oak",bevel=.057)
    desk.box(0,2.35,.971,4.908,.044,.079,"warm")
    desk.text("WATCH   /   C",0,2.753,.464,.191,"porcelain")
    g.box((0,.014,0),(6.338,.03,4.737),"rug",bevel=.258)
    for s in (-1,1):
        g.box((0,.031,s*2.14),(6.001,.009,.092),"taupe")
    for x,z in [(0,0),(-3.448,0),(3.448,0)]:
        radius=1.408 if not x else .94
        ring(g,(x,3.018,z),radius,.102,"brass",v=Z,segments=32)
        ring(g,(x,2.948,z),radius,.047,"warm",v=Z,segments=32)
        for s in (-1,1):
            g.cyl((x+radius*s,3.389,z),.021,.766,"steel",sides=7)
    # Personal shelves face the cabin rather than the corridor.
    for s in (-1,1):
        frame=Wall(g,(5.927,0,0),"-x")
        frame.box(s*3.23,1.812,.206,2.22,1.513,.349,"walnut",True,.092)
        frame.box(s*3.23,1.805,.401,2.057,1.373,.067,"marine")
        frame.text("C  /  09",s*3.229,1.876,.45,.321,"warm")
        frame.text("SLEEP   •   STUDY",s*3.229,1.464,.45,.112,"ivory")
