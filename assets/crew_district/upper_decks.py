"""L3 upper avenue and the independent maintenance cross street. Metres, Y up."""
import plant_rooms
import quiet_rooms
import conservatory
from architecture import Wall, wall, floor_grid, room, threshold


def return_panel(side, x, tint):
    side.box(x, 1.63, .14, .264, 3.15, .237, "slate", True, .045)
    side.box(x, 1.69, .26, .181, 2.49, .064, "alloy")
    side.box(x, 2.13, .303, .048, 1.21, .031, "lamp")
    side.box(x, .93, .301, .196, .235, .026, tint)
    side.strip(x, .292, [(0,.09), (0,.49), (.64,.283), (.64,.09)], "steel")
    side.strip(x, .292, [(2.72,.02), (2.72,.266), (3.68,1.241), (3.79,.97)], "graphite")
    side.strip(x, .166, [(2.81,.304), (2.8,.35), (3.53,1.074), (3.54,1.032)], "ice")
    side.hit(x, .245, .272, .291, .49, .38)


def avenue(g):
    x1,x2=3.,36.6
    mid=(x1+x2)/2
    floor_grid(g,x1,x2,-2.7,2.7,3.81,"spine")
    for x,face,label,accent,shift in [(x1,"+x","QUARTERS C","teal",-.16),(x2,"-x","WATER","blue",.16)]:
        w=wall(g,(x,0,0),face,5.4,3.81,"spine",[(0,2.4,2.48)])
        w.jamb(0,2.4,2.48,label,"09",accent)
        threshold(g,(x+shift,0,0),face,2.4,2.48)
    near=[(9.18,"EQUIPMENT","blue"),(20.44,"INFIRMARY","teal"),(31.3,"AIR PLANT","blue")]
    far=[(10.74,"GREENHOUSE","teal"),(21.,"LIFT   A","blue"),(26.42,"STAIRS","teal")]
    for sign,ports,braces in [(1,near,[3.38,6.12,12.07,15.63,25.27,28.37,34.38,36.22]),
                              (-1,far,[3.38,6.12,8.11,13.45,16.22,18.81,23.39,29.32,32.5,36.22])]:
        face="+z" if sign==1 else "-z"
        def door(x,name):
            return (x-mid)*sign, *( (4.36,2.91) if name=="STAIRS" else (2.4,2.48) )
        side=wall(g,(mid,0,-sign*2.7),face,x2-x1,3.81,"spine",[door(x,name) for x,name,_ in ports])
        for x,name,tint in ports:
            a,w,h=door(x,name)
            if name=="STAIRS":
                side.sign(a,3.18,.125,3.53,"STAIRS","09","teal","down")
                for j in (-1,1):
                    side.box(a+j*2.24,1.45,.092,.108,2.88,.158,"teal")
                    side.box(a+j*2.24,1.71,.181,.056,1.92,.032,"green")
            else:
                side.jamb(a,w,h,name,"09",tint)
            threshold(g,(x,0,-sign*2.86),face,w,h)
            g.text(name,(x,.021,-sign*1.24),.204,"white",( (sign,0,0),(0,0,-sign)),max_width=2.99)
        for x in braces:
            return_panel(side,(x-mid)*sign,"teal")
        for z,y,sz,sy,mat in [(1.87,.005,.117,.012,"teal"),(2.006,.006,.036,.014,"ice"),
                              (1.71,3.69,.324,.185,"steel"),(1.71,3.585,.182,.036,"ice")]:
            g.box((mid,y,sign*z),(x2-x1-.31,sy,sz),mat)
    for i in range(12):
        x=x1+(i+.5)*2.8
        g.box((x,3.715,0),(2.71,.144,1.246),"alloy",bevel=.14)
        g.box((x,3.637,0),(2.46,.041,1.099),"ivory",bevel=.118)
        g.box((x,3.611,0),(1.903,.021,.348),"lamp")
        for s in (-1,1):
            g.box((x,3.605,s*.342),(2.038,.035,.084),"steel")
            g.box((x,.006,s*.625),(.31,.013,.069),"ivory")
    # Sight lines at the lift are angled toward both destinations.
    for x in (7.1,19.028,22.893,33.82):
        for direction,title,mat in [("+x","GREENHOUSE  /  QUARTERS C","teal"),("-x","AIR PLANT  /  WATER","blue")]:
            sign=Wall(g,(x,0,0),direction)
            sign.sign(0,3.14,.067,3.66,title,"09",mat,"up")
        g.box((x,3.475,0),(.126,.238,3.76),"graphite")
    for s in (-1,1):
        w=Wall(g,(20.44,0,-2.7),"+z")
        w.sign(s*3.214,1.882,.151,2.526,"AIR PLANT" if s==1 else "GREENHOUSE","09","blue" if s==1 else "teal",
               "right" if s==1 else "left")
    g.faces["teal"].extend(g.faces.pop("red",[]))


def service(g):
    z1,z2=-15.42,-3.02
    center=(z1+z2)*.5
    floor_grid(g,21.5,26.5,z1,z2,3.81,"spine")
    for z,f,label in [(z2,"-z","CONCOURSE"),(z1,"+z","WORKSHOP")]:
        end=wall(g,(24,0,z),f,5,3.81,"spine",[(0,2.4,2.48)])
        end.jamb(0,2.4,2.48,label,"05","red")
    threshold(g,(24,0,z1-.16),"+z",2.4,2.48)
    for s,x,f,at,label in [(-1,21.5,"+x",-9.14,"ELECTRICAL"),(1,26.5,"-x",-11.88,"MECHANICAL")]:
        local=(at-center)*s
        side=wall(g,(x,0,center),f,z2-z1,3.81,"spine",[(local,2.4,2.48)])
        side.jamb(local,2.4,2.48,label,"05","amber")
        threshold(g,(x+s*.16,0,at),f,2.4,2.48)
        for z in (-14.86,-12.56,-9.48,-6.73,-3.66):
            if abs(at-z)>2.16:
                return_panel(side,(z-center)*s,"amber")
        for d,y,w,h,mat in [(1.68,.006,.121,.014,"amber"),(1.82,.008,.033,.017,"lamp"),
                            (1.414,3.645,.312,.112,"graphite"),(1.414,3.58,.193,.038,"lamp")]:
            g.box((24+d*s,y,center),(w,h,z2-z1-.22),mat)
        g.text(label,(24+1.19*s,.019,at),.197,"ivory",((0,0,s),(s,0,0)),max_width=2.78)
    for j in range(6):
        z=z1+(j+.5)*(z2-z1)/6
        g.box((24,3.61,z),(4.79,.171,.152),"steel")
        g.box((24,3.551,z),(2.27,.081,.182),"ice")
    for i,x in enumerate((23.57,24,24.43)):
        g.cyl((x,3.564,center),.123,z2-z1-.115,"alloy" if i!=1 else "amber",axis="z",sides=10)
    w=Wall(g,(24,0,-5.154),"+z")
    w.sign(-.93,3.17,.05,1.845,"ELEC","05","amber","left")
    w.sign(.93,3.17,.05,1.845,"MECH","05","amber","right")
    g.faces["amber"].extend(g.faces.pop("red",[]))


def build(zone):
    for index,y,fn in [(11,20,avenue),(18,4,service)]:
        g=zone(index,(0,y,0))
        fn(g)
        g.save()
    rooms=[
        (12,(42.92,20,0),12,13.6,7.81,"+x","service"),
        (13,(31.30,20,-8.02),10,10,7.81,"-z","service"),
        (14,(20.44,20,-9.02),10.76,12,3.81,"-z","standard"),
        (15,(9.18,20,-8.22),10.4,10.4,3.81,"-z","service"),
        (16,(-3.32,20,0),12,12,3.81,"-x","living"),
        (17,(10.74,20,8.32),14.76,10.6,7.81,"+z","living"),
        (19,(33.14,4,-11.88),12.64,7,3.81,"+x","service"),
        (20,(18.70,4,-9.14),4.96,11.80,3.81,"-x","service"),
    ]
    for index,center,w,d,h,exit_side,style in rooms:
        g=zone(index,center)
        route=("05","SERVICE") if center[1]==4 else ("09","AVENUE")
        room(g,w,d,h,{exit_side:route},style)
        outfitting = {
            12: plant_rooms.waterworks,
            13: plant_rooms.atmosphere,
            14: quiet_rooms.infirmary,
            15: plant_rooms.equipment,
            16: quiet_rooms.quarters,
            17: conservatory.greenhouse,
            19: plant_rooms.mechanical,
            20: plant_rooms.electrical,
        }
        if index in outfitting:
            outfitting[index](g)
        g.save()
