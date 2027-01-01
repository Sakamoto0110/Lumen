"""Kestrel chair controls and their visual pivots. All coordinates are bench-local."""
from contextlib import nullcontext


def _grip_art(identifier, transform, kind, axis, positions, **options):
    """Preserve the original study meshes without adding production nodes to them."""
    if design != 'P':
        return nullcontext()
    return group(part(identifier, 'control', transform, kind=kind, axis=axis,
                      positions=positions, **options))


def roll_blank():
    """Solid cover over the unused outer seat mount."""
    bracket=pose(-.579,-.808,.64,90)
    box(bracket,.031,.041,-.006,.208,.056,.147,iron,.014)
    box(bracket,0,.017,0,.151,.059,.18,body,.015)
    box(bracket,0,-.011,0,.141,.019,.17,seal,.009)
    box(bracket,0,-.021,0,.131,.01,.159,rim_blue,.004)
    corners(bracket,.129,.155,-.027,.011)
    cyl(bracket,0,-.027,.013,.05,.006,iron,64)
    cyl(bracket,0,-.03,.013,.045,.004,seal,64)
    cyl(bracket,0,-.032,.013,.041,.005,body,64)
    for x in (-.031,.031):
        bolt(bracket,x,.013,-.035,.003)
    text(bracket,0,-.027,-.05,'ROLL  /  RES',.009,cream,.096,True)


def hand_controls():
    if design=='P':
        with group(part('ship_roll', 'reserved', pose(-.579,-.808,.64,90))):
            roll_blank()
    elif design=='V':
        roll_blank()
    for s in (-1,1):
        x=.425*s
        # Twin outboard rests extend from the same rail as the cushion.
        beam=pose(s*.356,-1.045,.641,0,-s*19)
        box(beam,0,0,0,.097,.423,.062,iron,.018)
        box(beam,0,-.019,.034,.108,.328,.026,body,.011)
        box(beam,0,-.016,.056,.101,.30,.034,seal,.014)
        box(beam,s*.048,-.025,.014,.008,.348,.008,trim,.003)
        base=pose(x,-.817,.64,90)
        box(base,0,.034,-.023,.154,.087,.228,body,.02)
        box(base,0,.003,-.02,.152,.029,.214,iron,.013)
        box(base,0,-.011,-.02,.14,.012,.198,plate,.005)
        corners(base,.144,.169,-.021,.012)
        if s<0 and design not in ('V','P'):
            box(base,0,-.023,0,.058,.009,.136,seal,.004)
            for a in [-1,1]:
                for i in range(7):
                    box(base,.042*a,-.018,-.058+.019*i,.012 if i in (0,6) else .006,.002,.002,white,0)
                line(base,(a*.027,-.027,-.058),(a*.027,-.027,.058),.004,metal_trim)
            text(base,0,-.018,-.095,'BRAKE',.011,white,.085,True)
        else:
            cyl(base,0,-.018,0,.055,.014,iron)
            cyl(base,0,-.029,0,.047,.011,metal_trim)
            if design in ('V','P'):
                badge=beam@pose(0,.092,.074,90)
                box(badge,0,0,0,.084,.004,.039,iron,.002)
                box(badge,0,-.002,0,.079,.002,.034,body,.001)
                text(badge,0,-.0035,0,'COUNTER' if s<0 else 'AIM',.012,cream,.062,True)
                for edge in (-1,1):
                    bolt(badge,edge*.035,0,-.004,.002)
            else:
                text(base,0,-.021,-.094,'AZ  /  EL',.012,white,.088,True)
        for i in range(5):
            cyl(base,0,-.035-i*.006,0,.043-.004*i,.01,wire if i%2 else ink,32)
        # The rubber skirt and the nameplates stay with the stationary base.
        with _grip_art('aim' if s>0 else 'aim_counter', pose(x,-.817,.685),
                       'stick', [0,1,0], [-12,0,12], axis2=[-1,0,0], spring=s>0):
            line(I,(x,-.817,.685),(x,-.801,.745),.018,metal_trim,20)
            h=pose(x,-.8,.754,7,-s*24)
            if design in ('U','V','P'):
                if s<0 and design=='U':brake_lever(h)
                else:helm(h,s)
            else:
                import palm
                palm.make_grip(root,h,s)
                head(h,s)
            if s>0:
                _right_grip_details(h)


def _right_grip_details(h):
    rear=h@pose(0,.037,.043,0,180)
    with _grip_art('fire', rear@pose(0,-.015,.027), 'hold', [1,0,0], [0,7]):
        shell(rear,1,[(-.027,0,-.012,.011,.006),(-.024,0,-.016,.013,.006),
            (-.014,0,-.012,.014,.006),(-.002,0,-.011,.014,.007),(.011,0,-.015,.015,.008),
            (.022,0,-.019,.016,.008),(.03,0,-.015,.017,.012)],ochre)
        for j in range(5):
            z=(j-2)*.004
            line(rear,(-.01,-.018+z*-.17,z),(.01,-.018+z*-.17,z),.00075,iron)
    shell(rear,1,[(-.03,0,.004,.015,.007),(.021,0,.004,.016,.01),
        (.032,0,.002,.02,.018)],seal)
    rim=[(-.001,.032),(-.034,.033),(-.046,.028),(-.051,.013),
         (-.051,-.017),(-.043,-.032),(-.028,-.036),(-.006,-.035),(.003,-.03)]
    if design in ('U','V','P'):
        piping(rear,[(0,y*1000,z*1000) for y,z in rim],6.25,iron)
        rim=[]
    for (y,z),(ny,nz) in zip(rim,rim[1:]):
        line(rear,(0,y,z),(0,ny,nz),.006,iron,24)
        line(rear,(-.005,y,z),(-.005,ny,nz),.0018,knob,16)

    # Keep the illustrative scaling on the geometry, never on the pivots.
    crown=h@pose(.006,.005,.121,90)
    cap=crown@Matrix.Diagonal((.88,.92,.812,1))
    box(cap,0,-.002,0,.074,.01,.075,ink,.005)
    with _grip_art('fire_secondary', crown@pose(0,-.009*.92,0),
                   'hold', [0,1,0], [0,.0025], motion='slide'):
        cyl(cap,0,-.009,0,.022,.01,wire)
    with _grip_art('secondary_guard', crown@pose(0,-.012*.92,.034*.812),
                   'cover', [-1,0,0], [0,105]):
        box(cap,0,-.016,0,.065,.015,.069,red,.006)
        box(cap,0,-.025,-.009,.054,.005,.019,seal,.002)
        text(cap,0,-.028,-.008,'INOP',.009,white,.038,True)
        text(cap,0,-.024,.013,'MSL / TORP',.0078,white,.054,True)
        line(cap,(-.035,-.012,.034),(.035,-.012,.034),.006,iron)
        for i in range(4):
            box(cap,(i-1.5)*.011,-.024,-.026,.006,.003,.008,ochre,0,roll=25)
    for j in (-1,1):
        line(cap,(j*.018,-.012,.034),(j*.033,-.012,.034),.0066,silver)


def shell(t,s,levels,paint):
    """Smoothly taper the asymmetric cast top into the palm."""
    verts=[]
    faces=[]
    n=48
    for z,dx,dy,rx,ry in levels:
        for i in range(n):
            a=i*2*pi/n
            u,w=cos(a),sin(a)
            x=math.copysign(abs(u)**.62,u)*rx
            y=math.copysign(abs(w)**.68,w)*ry
            verts.append((s*dx+x,dy+y,z))
    for j in range(len(levels)-1):
        for i in range(n):
            a=j*n+i
            b=j*n+(i+1)%n
            faces.append((a,b,b+n,a+n))
    faces.append(tuple(reversed(range(n))))
    faces.append(tuple(range(len(verts)-n,len(verts))))
    mesh=bpy.data.meshes.new("Moulded cheek")
    mesh.from_pydata(verts,[],faces)
    for f in mesh.polygons[:-2]:f.use_smooth=True
    mesh.materials.append(paint)
    obj(mesh,t,"Thumb rest")

def head(h,s):
    shell(h,s,[(.043,0,0,.029,.032),(.047,0,0,.033,.034),
        (.055,-.005,-.002,.041,.037),(.06,-.007,-.004,.046,.039),
        (.066,-.008,-.005,.049,.041),(.087,-.009,-.003,.05,.042),
        (.102,-.007,0,.048,.04),(.112,-.002,.002,.044,.036),
        (.119,.002,.004,.039,.033),(.122,.002,.004,.034,.029)],body)
    shell(h,s,[(.053,-.005,-.003,.04,.037),(.056,-.005,-.004,.044,.039),(.059,-.006,-.004,.046,.04)],iron)
    # Thumb side has a broad castle hat and a single contrasting raised key.
    face=h@pose(-.009*s,-.042,.086,15,-s*4)
    # A single sculpted fascia follows the two lobes of the thumb rest.
    for size,depth,paint in [(1.04,-.004,iron),(.977,-.009,plate)]:
        mesh=bpy.data.meshes.new('Cast thumb plate')
        outline=[(-.048,-.012),(-.05,.008),(-.046,.021),(-.035,.029),
                 (-.018,.03),(-.005,.024),(.008,.028),(.018,.032),(.03,.03),
                 (.04,.023),(.044,.01),(.041,-.021),(.035,-.031),(.021,-.034),
                 (-.028,-.033),(-.042,-.028)]
        n=len(outline)
        verts=[(x*s*scale,y,z*scale) for scale,y in [(size*.915,-.015+depth*.25),(size,depth),(size*.8,.016)] for x,z in outline]
        faces=[]
        for j in range(2):
            for i in range(n):
                a=j*n+i
                b=j*n+(i+1)%n
                faces.append((a,b,b+n,a+n))
        faces.extend((tuple(range(n-1,-1,-1)),tuple(range(2*n,3*n))))
        mesh.from_pydata(verts,[],faces)
        bm=bmesh.new()
        bm.from_mesh(mesh)
        bmesh.ops.recalc_face_normals(bm,faces=bm.faces[:])
        bmesh.ops.bevel(bm,geom=bm.edges[:],offset=.001,segments=3,affect='EDGES',clamp_overlap=True)
        bm.to_mesh(mesh)
        bm.free()
        mesh.materials.append(paint)
        obj(mesh,face,'Scalloped control shroud')
    box(face,0,-.017,-.025,.075,.006,.012,ink,.003)
    pad=face@pose(-.022*s,-.015,.002)
    cyl(pad,0,-.002,0,.02,.007,silver,24)
    cyl(pad,0,-.006,0,.018,.009,seal,24)
    cyl(pad,0,-.013,0,.0155,.014,knob,24)
    cyl(pad,0,-.019,0,.0145,.006,iron,24)
    cyl(pad,0,-.022,0,.0136,.004,knob,24)
    cyl(pad,0,-.024,0,.007,.002,body,24)
    for i in range(4):
        p=pad@pose(roll=i*90)
        box(p,0,-.024,.0106,.003,.001,.004,white,.0004)
    text(pad,0,-.006,-.027,'CONTACT' if s==1 else 'CAM',.005,white,.034,True)
    b=face@pose(.02*s,-.017,.01)
    cyl(b,0,-.002,0,.0145,.007,ink,24)
    cyl(b,0,-.007,0,.0118,.009,metal_trim,24)
    cyl(b,0,-.012,0,.0103,.011,ochre if s<0 else key,20)
    text(b,0,-.018,0,'ACK' if s<0 else 'LOCK',.0054,ink,.018,True)
    wheel=face@pose(.02*s,-.018,-.012)
    box(wheel,0,-.002,0,.036,.007,.017,ink,.003)
    line(wheel,(-.014,-.005,0),(.014,-.005,0),.008,metal_trim,24)
    for i in range(12):
        a=radians(i*30)
        line(wheel,(-.012,-.005-.008*cos(a),.008*sin(a)),(.012,-.005-.008*cos(a),.008*sin(a)),.0014,seal,8)
    text(wheel,0,-.003,-.013,'INJECT' if s<0 else 'CADENCE',.0049,white,.031,True)
    for i in [-1,1]:
        bolt(face,i*.037,.014,-.018,.0018)
    # The page key sits on the shoulder, independent from the camera hat.
    if s<0:
        cap=h@pose(0,.004,.122,90)
        box(cap,0,.001,0,.061,.01,.05,seal,.005)
        box(cap,0,-.005,0,.05,.012,.034,knob,.006)
        text(cap,0,-.012,0,"PAGE",.009,white,.035,True)
        for j in (-1,1):
            box(cap,0,-.011,.011*j,.036,.003,.002,ink,.001)
    for k in [-1,1]:
        flank=h@pose((.04 if k==s else .058)*k,0,.083,0,90*k)
        box(flank,0,0,0,.042,.005,.022,seal,.002)
        text(flank,0,-.003,0,'BRAKE' if s<0 else 'MAIN',.007,white,.038,True)

