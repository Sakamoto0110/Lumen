"""Kestrel grip housings, thumb surfaces and movable controls."""
from mathutils import Vector
from math import cos, sin, pi

def mould(t,levels,m,power=.8):
    """Soft superellipse sections through a die-cast enclosure or a palm cushion."""
    pts,fs=[],[]
    N=56
    samples=[]
    for j in range(len(levels)-1):
        a,b=Vector(levels[j][1:]),Vector(levels[j+1][1:])
        z0,z1=levels[j][0],levels[j+1][0]
        lo,hi=levels[max(0,j-1)],levels[min(len(levels)-1,j+2)]
        m0=(b-Vector(lo[1:]))*((z1-z0)/(z1-lo[0]))
        m1=(Vector(hi[1:])-a)*((z1-z0)/(hi[0]-z0))
        for k in range(6):
            u=k/6
            p=a.lerp(b,u*u*(3-2*u)) + m0*(u*(1-u)**2) - m1*(u*u*(1-u))
            samples.append((z0+(z1-z0)*u,*p))
    samples.append(levels[-1])
    for j,(z,x,y,w,d) in enumerate(samples):
        for i in range(N):
            th=i*2*pi/N
            rx,ry=cos(th),sin(th)
            pts.append(((x+w*math.copysign(abs(rx)**power,rx))*.001,
                        (y+d*math.copysign(abs(ry)**power,ry))*.001,z*.001))
            if j:
                a=(j-1)*N+i
                b=(j-1)*N+(i+1)%N
                fs.append((a,b,b+N,a+N))
    fs.extend((tuple(reversed(range(N))),tuple(range(len(pts)-N,len(pts)))))
    mesh=bpy.data.meshes.new('Formed shell')
    mesh.from_pydata(pts,[],fs)
    for f in mesh.polygons[:-2]:f.use_smooth=True
    mesh.materials.append(m)
    return obj(mesh,t,'Enclosure')

def piping(t,points,r,m):
    line_data=bpy.data.curves.new('Edge band','CURVE')
    line_data.dimensions='3D'
    line_data.resolution_u=12
    line_data.bevel_depth=r/1000
    line_data.bevel_resolution=3
    line_data.use_fill_caps=True
    path=line_data.splines.new('BEZIER')
    path.bezier_points.add(len(points)-1)
    for b,co in zip(path.bezier_points,points):
        b.co=Vector(co)*.001
        b.handle_left_type='AUTO'
        b.handle_right_type='AUTO'
    line_data.materials.append(m)
    return obj(line_data,t,'Grip trim')

def softface(t,points,depth,material,edge):
    """An inset panel with scallops around the switches."""
    pts=[]
    for i,(x,z) in enumerate(points):
        a,b,c=Vector(points[i-1]),Vector((x,z)),Vector(points[(i+1)%len(points)])
        for k in range(6):
            y=k/6
            q=(a+b)*.5*(1-y)**2 + 2*y*(1-y)*b + (b+c)*.5*y*y
            pts.append((q.x*.001,q.y*.001))
    count=len(pts)
    verts=[(x,y,z) for y in (0,depth) for x,z in pts]
    faces=[tuple(range(count)),tuple(range(2*count-1,count-1,-1))]
    for i in range(count):
        a=i
        b=(i+1)%count
        faces.append((a,b,b+count,a+count))
    mesh=bpy.data.meshes.new('Moulded fascia')
    mesh.from_pydata(verts,[],faces)
    mesh.materials.append(material)
    bm=bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.recalc_face_normals(bm,faces=bm.faces[:])
    bmesh.ops.bevel(bm,geom=bm.edges[:],offset=edge,segments=4,affect='EDGES',clamp_overlap=True)
    bm.to_mesh(mesh)
    bm.free()
    return obj(mesh,t,'Inset panel')

def rosette(t,size=1,identifier=None):
    r=t@Matrix.Diagonal((size,size,size,1))
    cyl(r,0,-.002,0,.0215,.006,ink,64)
    cyl(r,0,-.006,0,.0203,.005,metal_trim,64)
    cyl(r,0,-.009,0,.0192,.004,seal,48)
    with _grip_art(identifier,t@pose(0,-.010*size,0),'hat',[0,0,1],[-8,0,8],
                   axis2=[-1,0,0],spring=True):
        cyl(r,0,-.012,0,.0173,.004,ochre,48)
        cyl(r,0,-.016,0,.0167,.01,iron,48)
        for i in range(32):
            p=r@pose(roll=i*11.25)
            box(p,0,-.017,.0164,.0011,.0054,.0016,ink,.0005)
        cyl(r,0,-.021,0,.0145,.005,body,48)
        cyl(r,0,-.023,0,.0087,.003,seal,48)
        for i in range(4):
            p=r@pose(roll=i*90)
            piping(p,[(-2.6,-23.7,9.8),(0,-23.7,12.6),(2.6,-23.7,9.8)],.68,white)
        for x,z in [(0,0),(0,.003),(.003,0),(-.003,0),(0,-.003)]:
            cyl(r,x,-.025,z,.00086,.0013,iron,12)

def rollkey(t,caption,identifier=None):
    box(t,0,-.001,0,.043,.013,.022,ink,.006)
    box(t,0,-.007,0,.038,.009,.018,metal_trim,.004)
    box(t,0,-.011,0,.035,.006,.017,seal,.003)
    with _grip_art(identifier,t@pose(0,-.013,0),'roller',[1,0,0],[-135,135]):
        line(t,(-.015,-.013,0),(.015,-.013,0),.0082,iron,36)
        for i in range(16):
            a=i*pi/8
            line(t,(-.014,-.013-.008*cos(a),.008*sin(a)),(.014,-.013-.008*cos(a),.008*sin(a)),.0009,knob,10)
        line(t,(-.0015,-.013,0),(.0015,-.013,0),.0091,cream,24)
    text(t,0,-.001,-.017,caption,.0052,white,.042,True)

def thumbkey(t,legend,colour,identifier=None):
    cyl(t,0,-.003,0,.0148,.009,seal,48)
    cyl(t,0,-.007,0,.0137,.006,metal_trim,48)
    cyl(t,0,-.011,0,.0128,.005,ink,48)
    with _grip_art(identifier,t@pose(0,-.015,0),'push',[0,1,0],[0,.003],motion='slide'):
        cyl(t,0,-.015,0,.0112,.009,colour,32)
        text(t,0,-.020,0,legend,.0058,ink,.018,True)
        for i in (-1,1):box(t,0,-.02,i*.0056,.009,.0005,.0008,iron,0)

cream=mat('E6DBC1',.22,.29)
rim_blue=mat('365762',.55,.29)
race=mat('E89025',.41,.31)
grip_black=mat('191E22',.07,.63)
for paint in [grip_black,rim_blue,race]:worn(paint)
def helm(h,s=1):
    import palm
    palm.make_grip(root,h@Matrix.Diagonal((1.18,1.12,1,1)),s)
    # Mirror the casing only. Legends and pictograms retain their handedness.
    mirror=Matrix.Diagonal((s,1,1,1))
    h=h@mirror
    # A palm heel and a single shoulder grow out of the same curved grip.
    mould(h,[(-52,0,0,30,30),(-48,-1,-3,43,45),(-43,-2,-4,47,47),(-40,-1,-3,44,45),(-34,0,0,34,35)],body,.82)
    mould(h,[(-45,-2,-4,47,47),(-43,-2,-4,47.6,47.6),(-42,-2,-4,47,47)],race,.82)
    mould(h,[(19,-5,-3,26,33),(34,-7,-3,33,36),(45,-9,-4,39,39),(54,-11,-4,45,43),(67,-12,-5,50,45),
             (77,-15,-3,55,44),(89,-15,-2,56,44),(102,-14,1,52,40),(114,-11,4,45,37),
             (119,-8,5,39,34),(123,-6,6,34,30)],rim_blue)
    piping(h,[(-32,-5,-31),(-31,-9,-8),(-33,-16,21),(-46,-18,45),(-60,-15,61),(-65,0,81)],2.5,body)
    piping(h,[(30,-5,-33),(29,-5,-12),(29,-14,18),(31,-23,50),(40,-18,75),(39,-7,93)],2,ink)
    piping(h,[(32,-6,-23),(31,-7,4),(31,-15,25),(33,-22,45)],.75,race)
    face=h@pose(-.009,-.051,.076,18,-6,roll=-7)
    outline=[(-66,2),(-59,27),(-37,40),(-14,34),(-3,26),(10,30),(31,27),(42,12),(41,-19),(26,-35),(-10,-35),(-23,-24),(-46,-19)]
    softface(face@pose(0,.009,0)@Matrix.Diagonal((1.004,1,1.011,1)),outline,.028,rim_blue,.005)
    softface(face,outline,.012,iron,.004)
    softface(face@pose(0,-.002,0)@Matrix.Diagonal((.937,1,.924,1)),outline,.009,seal,.002)
    softface(face@pose(0,-.004,0)@Matrix.Diagonal((.902,1,.884,1)),outline,.007,body,.002)
    fascia=face@mirror
    rosette(fascia@pose(-.033*s,-.005,.01),1.02,'hat_contact' if s>0 else 'hat_camera')
    text(fascia,-.032*s,-.005,-.014,'CONTACT' if s>0 else 'CAM',.005,white,.035,True)
    thumbkey(fascia@pose(.014*s,-.004,.012),'LOCK' if s>0 else 'ACK',cream if s>0 else ochre,
             'stick_lock' if s>0 else 'stick_ack')
    rollkey(fascia@pose(.008*s,-.005,-.013),'CADENCE' if s>0 else 'INJECT',
            'roller_cadence' if s>0 else 'roller_injection')
    for x,z in ((-.053,.003),(-.011,.024),(.033,.001),(-.018,-.019)):
        bolt(face,x,z,-.006,.0022)
    for a in (-1,1):
        q=h@pose(a*.048-.012,-.001,.079,0,a*90)
        cyl(q,0,-.004,0,.017,.011,ink,40)
        cyl(q,0,-.01,0,.014,.007,metal_trim,40)
        cyl(q,0,-.014,0,.010,.005,iron,12)
        box(q,0,-.017,0,.012,.001,.0022,seal,0,roll=36*a)
    piping(h,[(-44,8,108),(-42,25,104),(-26,38,101),(12,38,106),(28,26,109),(31,13,110)],1.45,race)
    q=h@pose(-.008,.041,.089,0,180)
    box(q,0,-.001,0,.042,.005,.018,seal,.002)
    text(q@mirror,0,-.004,0,'MAIN' if s>0 else 'COUNTER',.007,white,.035,True)
    crown=h@pose(.004,.005,.105)
    mould(crown,[(0,0,0,38,36),(6,0,0,41,36),(14,0,0,40,35),(18,0,0,36,33),(19,0,0,35,32)],iron,.41)
    for sign in [-1,1]:
        box(crown,sign*.036,-.001,.013,.007,.048,.016,body,.003)
        for j in [-1,0,1]:
            box(crown,sign*.04,.009*j,.011,.002,.005,.006,seal,.001)
    if s<0:
        page_key=(h@pose(.004,-.001,.126,70))@mirror
        box(page_key,0,0,0,.066,.012,.054,seal,.005)
        box(page_key,0,-.006,0,.056,.01,.044,metal_trim,.004)
        box(page_key,0,-.012,0,.052,.01,.04,ink,.003)
        with _grip_art('stick_page',page_key@pose(0,-.017,0),'push',[0,1,0],
                       [0,.003],motion='slide'):
            box(page_key,0,-.017,0,.046,.009,.036,knob,.0035)
            text(page_key,0,-.022,0,'PAGE',.009,white,.035,True)
            for side in (-1,1):
                box(page_key,0,-.022,side*.011,.032,.001,.0012,iron,0)
    for i in [-1,1]:
        piping(h,[(i*27,-6,-36),(i*32,-9,-31),(i*32,-11,-23)],1.3,iron)

def brake_lever(h):
    # A wide throttling yoke on a slotted pedestal, low enough to see over.
    mould(h,[(-62,0,0,25,24),(-51,0,0,34,30),(-46,0,0,32,28),(-39,0,0,25,22),
             (-24,0,1,21,19),(8,0,0,25,21),(23,0,0,39,27),(35,0,0,63,36)],body,.48)
    face=h@pose(0,-.026,-.013,0,0)
    box(face,0,-.001,0,.033,.009,.067,iron,.003)
    for i in range(4):box(face,0,-.006,.014-i*.007,.019,.003,.003,ink,.001)
    box(face,0,-.007,-.02,.036,.005,.014,ink,.002)
    text(face,0,-.01,-.02,'BRAKE',.006,cream,.031,True)
    for s in (-1,1):box(face,s*.014,-.005,.004,.002,.004,.039,ochre,.0008)
    for s in [-1,1]:
        line(h,(s*.024,-.014,-.038),(s*.024,-.022,.024),.0037,metal_trim)
    mould(h,[(15,0,0,30,27),(23,1,-2,60,36),(32,2,-3,78,44),(48,3,-3,85,49),
             (62,3,-3,87,51),(86,4,-4,84,49),(100,6,-4,75,40),(109,5,-1,59,32)],body,.73)
    # Thick rubber over the left palm. The crossed ridges follow the crown.
    cross=h@pose(-.025,.001,.084,0,0,90)
    crown_sections=[(-53,0,0,19,31),(-48,0,0,26,40),(-37,-2,0,29,43),
                 (-20,-3,-1,31,45),(1,-4,-1,33,46),(15,-4,-2,33,46),(29,-3,-2,31,46),
                 (40,-3,-2,28,43),(44,-3,-2,22,39)]
    mould(cross,crown_sections,grip_black,.78)
    for i in range(9):
        along=-45+10.5*i
        a,b=next((a,b) for a,b in zip(crown_sections,crown_sections[1:]) if a[0]<=along<=b[0])
        x,y,w,d=Vector(a[1:]).lerp(Vector(b[1:]),(along-a[0])/(b[0]-a[0]))
        rib=[]
        for j in range(-8,9):
            angle=j*pi/16
            rib.append((x-w*max(0,cos(angle))**.78,y+d*math.copysign(abs(sin(angle))**.78,sin(angle)),along))
        trim=i in (0,8)
        piping(cross,rib,1.75 if trim else 1.35,race if trim else iron)
    face=h@pose(-.003,-.057,.062,17,4)
    outline=[(-79,-4),(-77,18),(-65,28),(-23,24),(9,25),(27,36),(55,34),(75,19),(78,-11),(56,-29),(19,-27),(-12,-29),(-58,-28)]
    softface(face,outline,.035,iron,.004)
    softface(face@pose(0,-.003,0)@Matrix.Diagonal((.954,1,.91,1)),outline,.013,seal,.003)
    softface(face@pose(0,-.005,0)@Matrix.Diagonal((.92,1,.86,1)),outline,.012,rim_blue,.003)
    rosette(face@pose(.043,-.006,.004),1.04)
    text(face,.044,-.007,-.02,'CAM',.0052,cream,.025,True)
    thumbkey(face@pose(.002,-.006,.003),'ACK',ochre)
    rollkey(face@pose(-.039,-.006,.003),'INJECT')
    for x,z in [(-.063,-.006),(-.062,.013),(.021,-.017),(.064,.001)]:bolt(face,x,z,-.007,.002)
    q=h@pose(.049,-.012,.111,64,19)
    box(q,0,0,0,.063,.025,.048,iron,.008)
    box(q,0,-.012,0,.054,.014,.041,ink,.007)
    box(q,0,-.019,0,.045,.012,.031,knob,.005)
    text(q,0,-.026,0,'PAGE',.009,white,.036,True)
    for s in (-1,1):
        box(q,0,-.025,s*.011,.031,.002,.001,iron,0)
        side=h@pose(.002+s*.08,-.002,.063,0,s*90)
        cyl(side,0,-.003,0,.028,.017,iron,48)
        cyl(side,0,-.012,0,.024,.009,race,48)
        cyl(side,0,-.016,0,.021,.01,seal,48)
        text(side,0,-.022,0,'BRAKE',.008,white,.033,True)

