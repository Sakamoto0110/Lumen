"""Kestrel geometry and scale studies. The production builder uses variant P."""
from pathlib import Path
import sys, math, random, json, bmesh, bpy
from mathutils import Matrix, Vector, Euler
from math import sin,cos,pi,radians
from functools import lru_cache

sys.dont_write_bytecode=True
here=Path(__file__).resolve().parent
repo=here.parents[3]
sys.path.insert(0,str(here))
out=here.parent
cache=here/'cache'
live=globals().get('live',False)
args=live_args if live else sys.argv[sys.argv.index('--')+1:]
v,width,kinds,quality=args[0],int(args[1]),args[2].split(','),int(args[3])
names={'A':'Kestrel','B':'Foundry','C':'Meridian','D':'Meridian Enamel','R':'Kestrel Revision','S':'Kestrel Dual','T':'Kestrel Mk IV','U':'Kestrel Mk V','V':'Kestrel Mk VI','P':'Kestrel 06'}
design=v
name=names[design]
if design=='D':v='B'
if design in ('R','S','T','U','V','P'):v='A'
if not live:
    bpy.ops.wm.read_factory_settings(use_empty=True)
scene=bpy.context.scene
scene.render.engine='CYCLES'
if not live:
    prefs=bpy.context.preferences.addons['cycles'].preferences
    prefs.compute_device_type='OPTIX'
    prefs.refresh_devices()
    for dev in prefs.devices:
        dev.use=dev.type=='OPTIX'
    scene.cycles.device='GPU' if any(d.use for d in prefs.devices) else 'CPU'
else:
    scene.cycles.device='GPU'
scene.cycles.samples=quality
scene.cycles.use_denoising=True
scene.cycles.max_bounces=4
scene.cycles.diffuse_bounces=2
scene.cycles.glossy_bounces=2
scene.cycles.sample_clamp_indirect=4
scene.render.resolution_x=width
scene.render.resolution_y=round(width*9/16)
scene.render.resolution_percentage=100
scene.render.image_settings.file_format='PNG'
scene.render.image_settings.color_mode='RGB'
scene.render.image_settings.compression=18
scene.view_settings.view_transform='AgX'
scene.view_settings.look='AgX - Medium High Contrast'
scene.view_settings.exposure=-.34
scene.world=bpy.data.worlds.new('Room')
scene.world.color=(.032,.052,.082)
random.seed(7834)
def rgb(h):
    return tuple((int(h[i:i+2],16)/255)**2.2 for i in (0,2,4))
@lru_cache(None)
def mat(h,metal=0,rough=.41,glow=0):
    m=bpy.data.materials.new(h)
    m.use_nodes=True
    shader=m.node_tree.nodes.get('Principled BSDF')
    shader.inputs['Base Color'].default_value=(*rgb(h),1)
    shader.inputs['Roughness'].default_value=rough
    shader.inputs['Metallic'].default_value=metal
    if glow:
        shader.inputs['Emission Color'].default_value=(*rgb(h),1)
        shader.inputs['Emission Strength'].default_value=glow
    return m

ink=mat('101418',.2)
seal=mat('151B1F',.05,.64)
iron=mat('343B42',.75,.3)
silver=mat('A6ACAF',.85,.28)
bronze=mat('BD8455',.78,.25)
wire=mat('252C32',.14,.7)
white=mat('F0F3DC',.05,.48,.47)
ochre=mat('FFB52B',.32,.33)
red=mat('C13F22',.21,.32)
lime=mat('6DEFD7',0,.3,1.25)
lamp=mat('FFB549',.1,.3,2.35)
dark=mat('171C22',.12)
key=mat('CED1C7',.19,.32)
oxide=mat('9D3D27',.46)
body,cover,plate,trim,printmat,knob,button= {
 'A':(mat('314C59',.55),mat('597382',.5),mat('273942',.32),ochre,white,mat('64949A',.35),key),
 'B':(mat('AC9E81',.39),mat('DBCCA7',.26),mat('C6B998',.2),oxide,ink,mat('302925',.15),mat('76533B',.25)),
 'C':(mat('29333B',.70),mat('4B5B5E',.55),mat('19252D',.5),bronze,mat('C7E3DC',0,.35,.34),mat('74A9A2',.45),mat('A4D5CA',.22))
}[v]
if design=='D':bronze=oxide
metal_trim=bronze if v=='C' else silver
font=bpy.data.fonts.load('C:/Windows/Fonts/consolab.ttf')
headline=bpy.data.fonts.load('C:/Windows/Fonts/arialbd.ttf')
def worn(m):
    # The same grain runs across connected castings in world units.
    tree=m.node_tree
    bs=tree.nodes.get('Principled BSDF')
    color=tuple(bs.inputs['Base Color'].default_value)
    geo=tree.nodes.new('ShaderNodeNewGeometry')
    noise=tree.nodes.new('ShaderNodeTexNoise')
    noise.inputs['Scale'].default_value=47
    noise.inputs['Detail'].default_value=6
    noise.inputs['Roughness'].default_value=.64
    tree.links.new(geo.outputs['Position'],noise.inputs['Vector'])
    patina=tree.nodes.new('ShaderNodeValToRGB')
    for element,scale,pos in zip(patina.color_ramp.elements,(.57,1.12),(.24,.68)):
        element.position=pos
        element.color=tuple(x*scale for x in color[:3])+(1,)
    tree.links.new(noise.outputs['Fac'],patina.inputs[0])
    tree.links.new(patina.outputs[0],bs.inputs['Base Color'])
    rough=tree.nodes.new('ShaderNodeMapRange')
    rough.inputs['To Min'].default_value=.16
    rough.inputs['To Max'].default_value=.62
    tree.links.new(noise.outputs['Fac'],rough.inputs[0])
    tree.links.new(rough.outputs[0],bs.inputs['Roughness'])
    pressed=tree.nodes.new('ShaderNodeBump')
    pressed.inputs['Strength'].default_value=.22
    pressed.inputs['Distance'].default_value=.0008
    tree.links.new(noise.outputs['Fac'],pressed.inputs['Height'])
    tree.links.new(pressed.outputs['Normal'],bs.inputs['Normal'])
for enamel in {body,plate,cover,trim,iron,bronze,seal,button,knob}:worn(enamel)
def empty(label):
    o=bpy.data.objects.new(label,None)
    scene.collection.objects.link(o)
    return o
created=[]
root=empty('STUDY '+v)
root.location=(0,7.26,4)
root.rotation_euler.z=pi
def pose(x=0,y=0,z=0,tilt=0,yaw=0,roll=0):
    return Matrix.Translation((x,y,z)) @ Matrix.Rotation(radians(yaw),4,'Z') @ Matrix.Rotation(-radians(tilt),4,'X') @ Matrix.Rotation(radians(roll),4,'Y')
I=Matrix.Identity(4)
def obj(mesh,t,label='Part'):
    o=bpy.data.objects.new(label,mesh)
    scene.collection.objects.link(o)
    if design=='P':created.append(o)
    o.parent=root
    o.matrix_basis=t
    return o
@lru_cache(None)
def blockmesh(w,d,h,r,m):
    me=bpy.data.meshes.new('Casting')
    bm=bmesh.new()
    bmesh.ops.create_cube(bm,size=1)
    bmesh.ops.scale(bm,vec=(w,d,h),verts=bm.verts[:])
    if r:
        bmesh.ops.bevel(bm,geom=bm.edges[:],offset=min(r,min(w,d,h)*.47),segments=(1 if r<.009 else 2) if design=='P' else (3 if r<.032 else 5),profile=.5,affect='EDGES')
    bm.to_mesh(me)
    bm.free()
    me.materials.append(m)
    return me
def box(t,x,y,z,w,d,h,m,r=.005,roll=0):
    return obj(blockmesh(round(w,5),round(d,5),round(h,5),r,m),t @ pose(x,y,z,roll=roll))
@lru_cache(None)
def roundmesh(rad,dep,m,n,rin=0):
    if design=='P' and n>=16:
        n=min(n,12 if rad<.013 else 20 if rad<.033 else 32 if rad<.1 else 64)
    me=bpy.data.meshes.new('Turned')
    b=min(.0025,rad*.09,dep*.29)
    profile=[(rad-b,-dep/2),(rad,-dep/2+b),(rad,dep/2-b),(rad-b,dep/2)]
    if rin:
        profile += [(rin,dep/2),(rin,-dep/2)]
    pts=[(r*sin(i*2*pi/n),y,r*cos(i*2*pi/n)) for r,y in profile for i in range(n)]
    faces=[]
    for a in range(len(profile) if rin else len(profile)-1):
        for i in range(n):
            j=(i+1)%n
            p,q=a*n,((a+1)%len(profile))*n
            faces.append((p+i,p+j,q+j,q+i))
    if not rin:
        faces.extend((tuple(reversed(range(n))),tuple(range(3*n,4*n))))
    me.from_pydata(pts,[],faces)
    me.materials.append(m)
    for p in me.polygons:
        p.use_smooth=p.index//n==1
    return me
def cyl(t,x,y,z,r,d,m,n=40,inner=0):
    return obj(roundmesh(r,d,m,n,inner),t @ pose(x,y,z))
def line(t,a,b,r,m,n=12):
    a,b=Vector(a),Vector(b)
    vec=b-a
    return obj(roundmesh(r,vec.length,m,n),t @ Matrix.Translation((a+b)/2) @ vec.to_track_quat('Y','Z').to_matrix().to_4x4())
@lru_cache(None)
def letters(s,m,bold):
    cur=bpy.data.curves.new(s,'FONT')
    cur.body=s
    cur.font=headline if bold else font
    cur.align_x='CENTER'
    cur.align_y='CENTER'
    cur.resolution_u=2 if design=='P' else 3
    cur.materials.append(m)
    return cur
def text(t,x,y,z,s,h=.017,m=None,maxw=None,bold=False,roll=0):
    if not s:return
    scale=h*(1.42 if bold else 1.762)
    sx=min(scale,maxw/(len(s)*(.585 if bold else .55))) if maxw else scale
    return obj(letters(s,m or printmat,bold),t @ pose(x,y,z,roll=roll) @ Matrix.Rotation(pi/2,4,'X') @ Matrix.Diagonal((sx,scale,scale,1)),'Legend')
@lru_cache(None)
def tex(file,strength):
    prefix='R' if design in ('R','S','T','U','V','P') and (file.startswith('meter') or file=='thermal') and (cache/('R_'+file+'.png')).exists() else v
    if design in ('T','U','V','P') and file.startswith('meter'):prefix='T'
    image=bpy.data.images.load(str(cache/(prefix+'_'+file+'.png')),check_existing=True)
    m=mat('071219',.0,.36).copy()
    nodes,links=m.node_tree.nodes,m.node_tree.links
    shader=nodes.get('Principled BSDF')
    img=nodes.new('ShaderNodeTexImage')
    img.image=image
    shader.inputs['Specular IOR Level'].default_value=.105
    shader.inputs['Emission Strength'].default_value=strength
    links.new(img.outputs['Color'],shader.inputs['Base Color'])
    links.new(img.outputs['Color'],shader.inputs['Emission Color'])
    return m
def art(t,x,y,z,w,h,file,strength=1.45,disk=False):
    me=bpy.data.meshes.new(file)
    if disk:
        pts=[(sin(i*pi/48),cos(i*pi/48)) for i in range(96)][::-1]
    else:
        pts=[(-1,-1),(1,-1),(1,1),(-1,1)]
    me.from_pydata([(a*w/2,0,b*h/2) for a,b in pts],[],[list(range(len(pts)))])
    uv=me.uv_layers.new()
    for i,(u,l) in enumerate(pts):
        uv.data[i].uv=((u+1)/2,(l+1)/2)
    me.materials.append(tex(file,strength))
    return obj(me,t@pose(x,y,z),file)
def bolt(t,x,z,y=-.002,size=.005):
    cyl(t,x,y,z,size,.004,silver,8)
    box(t,x,y-.0021,z,size*1.45,.0006,size*.29,seal,0,roll=random.randint(-75,75))
def corners(t,w,h,y=-.002,inset=.015):
    for a in [-1,1]:
        for b in [-1,1]:
            bolt(t,a*(w/2-inset),b*(h/2-inset),y)
def vents(t,x,y,z,w,h,count=8):
    for i in range(count):
        box(t,x+(i-(count-1)*.5)*w/count,y,z,w/count*.52,.006,h,seal,.002)
def panel(t,w,h,dep=.145,m=None,ed=.022):
    box(t,0,dep/2+.018,0,w+.009,dep,h+.009,body,ed)
    box(t,0,.017,0,w,.029,h,cover,.012)
    box(t,0,.003,0,w-.017,.006,h-.017,seal,.003)
    box(t,0,.001,0,w-.022,.003,h-.022,m or plate,.0014)
    corners(t,w,h,inset=.022)
    return t
def screen(t,k,x,z,w,h,hood=False):
    st=t@pose(x,-.001,z)
    box(st,0,-.006,0,w+.054,.017,h+.054,metal_trim if v=='C' else body,.008)
    box(st,0,-.017,0,w+.04,.021,h+.04,seal,.01)
    box(st,0,-.029,0,w+.014,.012,h+.014,iron,.005)
    art(st,0,-.036,0,w,h,k,1.58 if 'log' not in k else 1.1)
    corners(st,w+.05,h+.05,-.029,.012)
    if hood:
        box(st,0,-.071,h/2+.047,w+.105,.165,.035,body,.011)
        box(st,0,-.145,h/2+.046,w+.092,.023,.021,trim,.005)
        for a in (-1,1):
            box(st,a*(w/2+.043),-.048,0,.021,.115,h+.063,body,.01)
    return st
dials=['TRAVERSE','ELEV','RATE','TEMP','LIFE','LOAD','BUS °C','FLOW','STORE','GEAR','MOTOR','OIL','LOOP °C','SPEED','DRIVE','HYD']
def meter(t,x,z,r,kind,angle):
    gt=t @ pose(x,0,z)
    cyl(gt,0,-.009,0,r,.027,seal,56)
    cyl(gt,0,-.023,0,r*.95,.019,metal_trim,56)
    cyl(gt,0,-.032,0,r*.90,.019,iron,56)
    art(gt,0,-.042,0,r*1.685,r*1.685,'meter'+str(dials.index(kind)),.37 if v=='B' else .81,True)
    cyl(gt,0,-.042,0,r*.91,.014,ink,56,r*.82)
    a=gt@pose(roll=angle)
    if design in ('T','U','V','P'):
        reach=.52*.8425
        box(a,0,-.045,r*(reach-.087)/2,r*.047,.004,r*(reach+.087),lamp,.001)
    else:
        box(a,0,-.045,r*.274,r*.055,.004,r*.93,red if v=='B' else lamp,.001)
    cyl(a,0,-.049,0,r*.102,.011,iron,16)
    cyl(a,0,-.055,0,r*.049,.002,metal_trim,16)
def tag(t,x,z,s,w=.105,color=None,h=.028):
    box(t,x,-.004,z,w,.01,h,seal,.004)
    box(t,x,-.011,z,w-.007,.007,h-.006,color or iron,.002)
    text(t,x,-.015,z,s,min(h*.56,.017),ink if color else mat('C0C6BD',.1,.64,.24),w-.014,True)


def dial(t,x,z,s,r=.036,angle=24):
    dt=t @ pose(x,0,z)
    cyl(dt,0,-.006,0,r*1.37,.014,ink)
    for j in range(-6,7):
        mark=dt@pose(roll=j*22)
        box(mark,0,-.014,r*1.18,.0025,.002,.010 if j%3==0 else .005,white,0)
    cyl(dt,0,-.025,0,r*.94,.03,knob,16)
    for j in range(16):
        q=dt@pose(roll=j*22.5)
        box(q,0,-.027,r*.935,.004,.024,.0025,iron,.001)
    cyl(dt,0,-.042,0,r*.79,.009,iron,32)
    box(dt@pose(roll=angle),0,-.048,r*.49,.006,.003,r*.93,white,.001)
    text(dt,0,-.002,-r*1.59,s,.016,maxw=r*2.98,bold=True)
def keycap(t,x,z,s,w=.082,h=.047,fill=None):
    kt=t@pose(x,0,z)
    box(kt,0,-.007,0,w+.011,.02,h+.013,seal,.006)
    box(kt,0,-.021,0,w,.025,h,fill or button,.006)
    box(kt,0,-.034,0,w-.01,.008,h-.009,fill or button,.003)
    text(kt,0,-.039,0,s,.016,ink if fill or v!='B' else white,w-.012,True)
def toggle(t,x,z,s,up=True,guard=False,w=.086):
    ft=t@pose(x,0,z)
    if guard:
        box(ft,0,-.005,0,.068,.011,.086,ink,.005)
        for a in (-1,1):
            box(ft,a*.031,-.03,0,.009,.063,.084,red if v!='C' else bronze,.004)
        line(ft,(-.034,-.059,.038),(.034,-.059,.038),.006,red)
        for a in range(-2,3):
            line(ft,(a*.012,-.06,.038),(a*.012+.005,-.06,.038),.0063,seal)
    cyl(ft,0,-.008,0,.023,.019,iron,12)
    cyl(ft,0,-.019,0,.017,.009,silver,6)
    cyl(ft,0,-.024,0,.012,.006,ink,20)
    sign=1 if up else -1
    line(ft,(0,-.021,0),(0,-.059,.023*sign),.0065,silver)
    line(ft,(0,-.048,.016*sign),(0,-.065,.027*sign),.0119,ochre if guard else key)
    if design in ('R','S','T','U','V','P') and s in {'LOCK','FOLLOW'}:
        text(ft,.069,-.002,-.007,s,.017,white,.078,True)
    else:
        text(ft,0,-.002,-.059 if guard else -.047,s,.016,maxw=w-.007,bold=True)
def stick(t,x,z):
    t=t @ pose(x,-.002,z) @ Matrix.Diagonal((1,.73,1,1))
    box(t,0,-.012,0,.194,.023,.177,iron,.011)
    corners(t,.185,.167,-.024,.008)
    for i in range(6):
        cyl(t,0,-.026-i*.011,0,.078-i*.008,.017,seal if i%2==0 else wire,24)
    line(t,(0,-.065,0),(0,-.165,.035),.023,silver,24)
    grip=t@pose(0,-.171,.042,tilt=18)
    cyl(grip,0,.009,0,.054,.024,ink,20)
    box(grip,0,-.036,0,.065,.137,.065,seal,.026)
    for i in range(4):
        cyl(grip,0,-.013-i*.025,0,.037,.011,wire,16)
    grip=grip@pose(0,-.086,0,tilt=-42)@pose(0,.086,0)
    box(grip,0,-.119,.009,.098,.069,.096,iron,.019)
    box(grip,0,-.153,.012,.09,.02,.084,seal,.008)
    cyl(grip,.014,-.168,.017,.028,.017,ink)
    cyl(grip,.014,-.181,.017,.023,.014,red)
    box(grip,-.026,-.167,.017,.014,.011,.041,ochre,.005)
    text(grip,.014,-.189,.017,'FIRE',.011,white,.035,True)
    for side in (-1,1):
        box(t,side*.115,-.022,0,.021,.049,.179,seal,.01)
def grip(t,x,z,w):
    for a in (-1,1):
        cyl(t,x+a*w*.5,-.012,z,.016,.025,iron)
        line(t,(x+a*w*.5,-.021,z),(x+a*w*.5,-.081,z),.009,metal_trim)
    line(t,(x-w*.5,-.081,z),(x+w*.5,-.081,z),.012,metal_trim)
    line(t,(x-w*.375,-.081,z),(x+w*.375,-.081,z),.017,seal)
def idplate(t,x,z,s,w):
    box(t,x,-.003,z,w,.008,.042,ink,.003)
    box(t,x-w*.5+.012,-.008,z,.018,.003,.04,trim,0)
    text(t,x+.008,-.008,z,s,.019,white,w-.045,True)
def power(t,vertical=False):
    # Instrument cassette with two blind covers for expansion.
    for i,bus in enumerate('ABCD'):
        x,z=(0,.249-i*.166) if vertical else (-.237+i*.158,0)
        sub=t@pose(x,-.004,z)
        if vertical:
            w,h=.387,.16
        else:
            w,h=.153,.418
        box(sub,0,-.005,0,w,.013,h,body if i>1 else cover,.005)
        corners(sub,w,h,-.013,.011)
        p=sub@pose(0,-.013,0)
        if i<2:
            for j,label in enumerate(('LOAD','BUS °C')):
                meter(p,-.093+j*.125 if vertical else 0, .004 if vertical else .13-j*.133,.061,label,(35,-47,7,-29)[i*2+j])
            text(p,-.174 if vertical else -.054,-.002,.003 if vertical else -.071,bus,.024,printmat,.03,True)
            tag(p,.139 if vertical else 0,.053 if vertical else -.078,'TRIP',.082)
            toggle(p,.135 if vertical else 0,-.012 if vertical else -.132,'RESET',True,True)
        else:
            text(p,0,-.002,.018,bus,.046,printmat,.07,True)
            text(p,0,-.002,-.026,'BLANK',.015,printmat,.09)
            if not vertical:
                for a in [-1,1]:
                    vents(p,0,-.003,a*.118,.094,.072,6)
            else:
                for a in [-1,1]:
                    vents(p,a*.119,-.003,0,.085,.077,6)
def barrels(t):
    # Three physical instrument pairs with mechanical flags.
    for j in range(3):
        x=(j-1)*.21
        box(t,x,-.004,0,.204,.009,.202,body,.004)
        text(t,x,-.01,.076,'BARREL 0'+str(j+1),.016,printmat,.15,True)
        a=t@pose(x,-.011)
        meter(a,-.049,.012,.048,'TEMP',(4,43,-32)[j])
        meter(a,.049,.012,.048,'LIFE',(73,88,69)[j])
        tag(a,-.048,-.055,'LOCK',.09,None,.025)
        tag(a,.048,-.055,'STALL',.09,None,.025)
        tag(a,0,-.084,'RELOAD' if j==1 else 'READY',.186,lamp if j==1 else lime,.026)
def flags(t):
    for i,(label,color) in enumerate(zip(['UNSTABLE','VALID','EXPIRED','JAM','BRAKE','TIE','CUT'],[None,lime,None,None,None,None,None])):
        tag(t,(i-3)*.104,0,label,.099,color,.037)
def sight(t,x,z):
    for i,(s,a) in enumerate([('TRAVERSE',38),('ELEV',8),('SPEED',-26)]):
        meter(t,x+(i-1)*.185,z,.083,s,a)
def drive(t):
    panel(t,.68,.63)
    idplate(t,0,.263,'04   /   DRIVE TRAIN',.36)
    for i in range(4):
        x=(i-1.5)*.144
        meter(t,x,.162,.067,['MOTOR','OIL','MOTOR','OIL'][i],[-9,19,37,-30][i])
        meter(t,x,.017,.067,'GEAR',76-i*13)
        toggle(t,x,-.101,'GEAR '+str(i+1))
    for i,s in enumerate(['MOTOR','RPM','INJECT']):
        dial(t,-.257+.112*i,-.215,s,angle=i*53-66)
    for i,s in enumerate(['REG','BOOST','SHIFT','CLUTCH']):
        toggle(t,.067+i*.075,-.217,s,i%2==0,i%2==1,.072)
    keycap(t,-.266,.266,'REPAIR',.095)
    box(t,.252,-.011,.261,.084,.026,.061,seal)
    text(t,.252,-.026,.261,'3',.041,white)
def cooling(t):
    panel(t,.68,.389)
    idplate(t,0,.145,'05   /   THERMAL',.36)
    for i,s in enumerate(['LOOP °C','FLOW','DRIVE','STORE']):
        meter(t,(i-1.5)*.151,.036,.071,s,[-20,34,28,83][i])
    for i,s in enumerate(['PUMP','FIRST','CROSS','SPEED','RELOAD','RETURN']):
        x=(i-2.5)*.102
        if i==2:toggle(t,x,-.102,s,False)
        else:dial(t,x,-.095,s,.032,angle=96-i*32)
def logs(t,a,b):
    panel(t,.665,.866,.225)
    for i,log in enumerate((a,b)):
        z=.226-i*.394
        text(t,0,-.002,z+.162,log.upper()+'   /   EVENT RECORDER',.016,maxw=.5)
        screen(t,'log_'+log,0,z-.019,.563,.272)
        cyl(t,-.294,-.007,z+.16,.008,.012,lime,20)
    grip(t,0,-.387,.27)
def track(t):
    for i,label in enumerate(['POWER','SCALE','ARC','SWEEP','TRACK','STARE']):
        x=(i-2.5)*.102
        if i in (1,3):dial(t,x,0,label,.031,angle=-23 if i==1 else 70)
        else:toggle(t,x,0,label,i in (0,4))
def hail(t):
    for i,label in enumerate(['QUERY','HAIL','WARN','VERIFY','ACCEPT']):
        keycap(t,(i-2)*.112,0,label,.098)
    toggle(t,.309,.006,'KEEP')
def keys(t):
    for i,s in enumerate(['NEXT','CLEAR','LOCK']):
        if i==2:toggle(t,.128,.01,s)
        else:keycap(t,-.127+.127*i,0,s,.106,fill=lime if i==0 else None)
def cameras(t):
    for i,s in enumerate(['<','MAIN','>']):
        keycap(t,-.151+i*.092,0,s,.076)
    toggle(t,.133,.007,'FOLLOW')
def breakers(t):
    toggle(t,-.29,.006,'TIE',False)
    for j,label in enumerate(['INJ','HULL','CHG','IDLE','RAD','COOL','ACT']):
        x=-.216+j*.064
        a=t@pose(x,-.002,.003)
        cyl(a,0,-.008,0,.023,.018,iron,6)
        cyl(a,0,-.019,0,.016,.008,silver,12)
        if design=='P':shed_start=len(created)
        line(a,(0,-.022,0),(0,-.058,.026),.007,silver)
        c=key if j<4 else knob
        if j in [0,3,5]:
            box(a,0,-.059,.026,.037 if j==0 else .023,.02,.02 if j==0 else .033,c,.004,roll=45 if j==3 else 0)
        elif j in [1,4]:
            cyl(a,0,-.058,.026,.016,.024,c,6 if j==1 else 32)
        else:
            line(a,(-.019,-.059,.026),(.019,-.059,.026),.008,c)
            if j==6:box(a,0,-.059,.026,.019,.018,.035,ochre)
        if design=='P':load_switch(j,a,created[shed_start:])
        text(a,0,-.002,-.042,label,.014,maxw=.055,bold=True)
    keycap(t,.26,0,'ACK',.089,fill=ochre)
def action(t):
    toggle(t,-.179,0,'ARM',True,True)
    toggle(t,-.091,0,'SALVO',False)
    dial(t,.006,0,'CADENCE',.036,angle=51)
    toggle(t,.104,0,'THERM',True,True)
    p=t@pose(.196,-.009,0)
    box(p,0,.006,-.002,.084,.011,.127,cover,.005)
    toggle(p,0,0,'AUTO',False)
    corners(p,.084,.127,-.005,.008)
def station(t):
    dial(t,-.058,0,'STATION',.048,angle=-68)
    toggle(t,.067,0,'EXTEND')
def scope(t,x,z,r):
    s=t@pose(x,0,z)
    cyl(s,0,-.013,0,r+.02,.029,seal,72)
    cyl(s,0,-.033,0,r+.008,.026,metal_trim,96)
    cyl(s,0,-.052,0,r,.031,ink,96)
    art(s,0,-.07,0,2*r-.024,2*r-.024,'radar',1.67,True)
    cyl(s,0,-.07,0,r,.025,iron,96,r-.019)
    for i in range(36):
        q=s@pose(roll=i*10)
        box(q,0,-.084,r-.01,.004,.002,.016 if i%3==0 else .008,ochre if i%9==0 else white,0)
def accessory(t,kind):
    panel(t,.68,.42)
    screen(t,kind,0,0,.584,.32)
def support(x,y,z=1.28,yaw=0):
    p=pose(x,y,0,0,yaw)
    box(p,0,0,.044,.405,.61,.088,iron,.03)
    box(p,0,0,.087,.31,.44,.085,body,.025)
    box(p,0,0,z/2,.258,.28,z-.12,body,.035)
    for a in (-1,1):
        box(p,a*.106,-.14,z/2,.026,.04,z-.24,trim,.01)
        line(p,(a*.151,.084,.13),(a*.151,.084,z-.118),.021,metal_trim)
    for h in (.22,.37,.52):
        vents(p,0,-.14,h,.156,.101)
def back(t,w,h,d):
    q=t@pose(0,d,0,yaw=180)
    box(q,0,0,0,w,.085,h,body,.028)
    for a in (-1,1):
        box(q,a*w*.426,-.06,0,.036,.09,h-.043,metal_trim,.012)
    box(q,0,-.045,0,w*.74,.026,h*.73,plate,.012)
    vents(q,0,-.06,h*.21,w*.59,h*.165,20)
    text(q,0,-.061,-h*.013,'LUMEN',.069,maxw=w*.65,bold=True)
    idplate(q,0,-h*.20,'CDC   /   03    '+design,min(.34,w*.6))
def brace(t,x1,y1,z1,x2,y2,z2):
    line(t,(x1,y1,z1),(x2,y2,z2),.036,iron,12)
    for a,b,c in [(x1,y1,z1),(x2,y2,z2)]:
        cyl(t,a,b,c,.05,.105,metal_trim,12)
        cyl(t,a,b-.057,c,.032,.014,seal,8)


def kestrel():
    main=panel(pose(0,0,1.34),1.053,.697,.271)
    screen(main,'camera_main',0,.047,.925,.466,True)
    screen(main,'limit_line',0,-.266,.804,.052)
    back(main,1.038,.677,.298)
    # Narrow annunciator sill, then a suspended control shelf.
    lower=panel(pose(0,-.049,.891,17),1.063,.227,.212)
    flags(lower@pose(0,0,.066))
    cameras(lower@pose(-.268,0,-.021))
    keys(lower@pose(.243,0,-.023))
    for a in (-1,1):
        vents(lower,.45*a,-.003,.046,.1,.065)
    deck=panel(pose(0,-.427,.716,68),1.35,.686,.106,body)
    panel(deck @ pose(0,-.02,.147),1.27,.315,.042,plate)
    sight(deck@pose(0,-.024),-.332,.155)
    barrels(deck @ pose(.338,-.03,.13)@Matrix.Diagonal((.903,1,1,1)))
    sub=deck@pose(0,-.01,-.114)
    stick(sub,0,-.046)
    station(sub@pose(-.428,0,-.021))
    action(sub@pose(.39,0,-.027))
    meter(sub,-.205,.004,.059,'RATE',24)
    for a in (-1,1):
        wedge=pose(.739*a,-.339,.682,59,-a*18)
        box(wedge,0,.056,0,.293,.134,.529,iron,.019)
        box(wedge,0,-.008,.06,.276,.024,.29,plate,.01)
        vents(wedge,0,-.021,.063,.25,.167,10)
        line(wedge,(-.012,-.029,-.024),(-.012,-.029,.149),.011,trim)
        grip(deck,a*.37,-.297,.334)
        support(.51*a,.039,.933)
        brace(I,.51*a,.03,.61,.52*a,-.651,.59)
        arm=pose(a*.829,-.134,1.261,2,-a*28)
        panel(arm,.668,.918,.199)
        back(arm,.668,.902,.234)
        if a==-1:
            scope(arm,0,.14,.26)
            screen(arm,'contact',0,-.289,.541,.206)
            for s in [-1,1]:
                vents(arm,.238*s,-.002,.37,.104,.082)
        else:
            screen(arm,'thermal',-.136,.207,.289,.322)
            screen(arm,'camera_aux',.168,.254,.207,.214)
            idplate(arm,.168,.073,'CAM  02',.23)
            power(arm@pose(0,0,-.212))
        shelf=panel(pose(1.018*a,-.592,.71,55,-a*38),.683,.429,.125)
        if a==-1:
            track(shelf@pose(0,0,.093))
            hail(shelf@pose(-.022,0,-.072))
        else:
            breakers(shelf@pose(0,0,.109))
            idplate(shelf,0,-.011,'02   /   DISTRIBUTION',.38)
            grip(shelf,0,-.137,.425)
        for i in [-1,1]:
            box(arm,i*.323,-.016,0,.025,.041,.854,trim,.006)
            for j in [-1,1]:
                box(arm,i*.324,-.03,j*.331,.035,.053,.068,iron)
                bolt(arm,i*.324,j*.331,-.059,.008)
        box(arm,0,.017,.484,.676,.133,.062,cover,.011)
        idplate(arm,0,.438,'01   /   CONTACT' if a==-1 else '03   /   PLANT',.327)
        support(a*1.556,-.434,1.38,-a*52)
        outer=pose(1.345*a,-.59,1.253,0,-a*59)
        logs(outer,*(['weapons','hull'] if a==-1 else ['power','cooling']))
        p=pose(1.438*a,-1.334,1.166,5,-a*87)
        if a==-1:drive(p)
        else:cooling(p)
        brace(I,1.526*a,-.428,.59,1.534*a,-1.452,1.104)
        if a==-1:accessory(p@pose(0,.038,-.544,28),'gear_setup')
    return deck@pose(.164,-.037,-.083)

def newcam(position,target,vfov):
    data=bpy.data.cameras.new('Lens')
    data.sensor_fit='VERTICAL'
    data.sensor_height=24
    data.lens=12/math.tan(radians(vfov/2))
    data.clip_start=.019
    data.clip_end=80
    cam=obj(data,Matrix.Translation(position)@(Vector(target)-Vector(position)).to_track_quat('-Z','Y').to_matrix().to_4x4(),'Eye')
    return cam
def light(pos,target,energy,size,clr):
    ld=bpy.data.lights.new('Task luminaire','AREA')
    ld.shape='RECTANGLE'
    ld.size=size
    ld.size_y=size*.24
    ld.energy=energy
    ld.color=clr
    return obj(ld,Matrix.Translation(pos)@(Vector(target)-Vector(pos)).to_track_quat('-Z','Y').to_matrix().to_4x4(),'Task luminaire')
if design in ('R','S','T','U','V','P'):
    exec((here/'kestrel.py').read_text('utf-8'))
    if design in ('T','U','V','P'):
        exec((here/'cockpit.py').read_text('utf-8'))
    if design=='P':
        exec((here.parents[1]/'source'/'assembly.py').read_text('utf-8'))
    detail=revision()
elif design=='A':detail=kestrel()
else:
    exec((here/'alternates.py').read_text('utf-8'))
    detail=foundry() if design=='B' else meridian()
import chair,bridge
chair_root=chair.build_chair(root,v)
if design=='P':finish_parts()
wide=bridge.bridge_view(repo)
light((-1.3,-1.22,2.45),(0,0,.76),55,1.2,(1,.78,.55))
light((1.19,-1.41,1.96),(0,0,.92),32,.98,(.52,.83,1))
light((0,-.155,1.732),(0,-.48,.685),5,.78,(.66,1,1) if v!='B' else (1,.76,.46))
light((0,-.71,1.33),(0,-.96,.48),3,.68,(.52,.74,1))
eye=newcam((0,-1.45,1.2),(0,0,1.035),60)
close=newcam((.192,-.94,.316),(0,0,0),32)
close.matrix_basis=detail@close.matrix_basis
logx,logy={'A':(1.345,-.59),'B':(1.605,-.147),'C':(1.463,-.735),'D':(1.463,-.735),'R':(1.76,-.65),'S':(1.76,-.65),'T':(1.76,-.65),'U':(1.76,-.65),'V':(1.76,-.65),'P':(1.76,-.65)}[design]
port=newcam((0,-1.45,1.2),(-logx,logy,1.251),42 if design!='B' else 33)
starboard=newcam((0,-1.45,1.2),(logx,logy,1.251),42 if design!='B' else 33)
if design in ('R','S','T','U','V','P'):
    eye=newcam((0,-1.45,1.2),(0,0,1.03),60)
    port=newcam((0,-1.45,1.2),(-1.81,-.639,1.055),50)
    starboard=newcam((0,-1.45,1.2),(1.81,-.639,1.055),50)
    close=newcam((.145,-1.127,.216),(0,0,.006),38)
    close.matrix_basis=detail@close.matrix_basis
    wide.matrix_world=bridge._look((-2.83,11.89,7.36),(.25,7.15,4.81))
    for sign in (-1,1):
        light((1.01*sign,-1.62,2.02),(1.84*sign,-.716,1.037),30,1.51,(.86,.91,1))
grip_view=newcam((.266,-.473,1.114),(.432,-.788,.849),34)
if design=='S':
    light((.13,-.61,1.142),(.432,-.792,.855),1.45,.38,(1,.84,.68))
front_right=newcam((.226,-1.115,1.055),(.42,-.804,.827),32)
front_left=newcam((-.226,-1.115,1.055),(-.42,-.804,.827),32)
radar_view=newcam((0,-1.45,1.2),(-1.01,-.009,1.221),39)
if design in ('T','U','V','P'):
    grip_view=newcam((.27,-.487,1.057),(.434,-.788,.794),34)
    for sign in [-1,1]:
        light((sign*.18,-1.111,1.07),(sign*.41,-.8,.85),1.48,.39,(.96,.89,.73))
    bpy.context.view_layer.update()
    if (here/'occlusion.py').exists():exec((here/'occlusion.py').read_text('utf-8'))
if design in ('U','V','P'):
    front_right=newcam((.171,-1.115,1.031),(.413,-.812,.797),33)
    front_left=newcam((-.126,-1.113,1.032),(-.423,-.811,.78),31)
    grip_view=newcam((.163,-.49,1.027),(.43,-.784,.802),31)
    for cam,target in [(front_right,(.4,-.834,.806)),(front_left,(-.402,-.841,.806)),(grip_view,(.433,-.772,.803))]:
        dof=cam.data.dof
        dof.use_dof=True
        dof.focus_distance=(cam.matrix_basis.translation-Vector(target)).length
        dof.aperture_fstop=6.4
        dof.aperture_blades=8
    for s in (-1,1):
        light((s*.654,-.72,1.023),(s*.425,-.82,.791),1.23,.35,(.55,.8,1))
pair_view=None
if design in ('V','P'):
    pair_view=newcam((0,-1.48,1.177),(0,-.817,.777),49)
    pair_view.data.shift_x=-.083
    focus=pair_view.data.dof
    focus.use_dof=True
    focus.focus_distance=(pair_view.matrix_basis.translation-Vector((0,-.836,.796))).length
    focus.aperture_fstop=4.2
    focus.aperture_blades=8
four_close=newcam((0,-1.45,1.2),(0,-.033,1.392),24)
if live or design=='P':
    exec((here/'stage.py').read_text('utf-8'))
for shot in kinds:
    if shot=='stage':continue
    if design in ('T','U','V','P'):
        bpy.data.objects['camera_main'].data.materials[0]=tex('quad' if shot in ('quad','screen') else 'camera_main',1.58)
    if design not in ('R','S','T','U','V','P') and shot in ('port','starboard'):
        scene.render.resolution_x=1088
        scene.render.resolution_y=612
        scene.cycles.samples=min(12,quality)
    scene.camera={'seated':eye,'bridge':wide,'detail':close,'port':port,'starboard':starboard,'grip':grip_view,'right':front_right,'left':front_left,'contact':radar_view,'quad':eye,'screen':four_close,'pair':pair_view}[shot]
    scene.render.filepath=str(cache/f'{design}_{shot}.png')
    print('Rendering',name,shot,scene.cycles.device,len(scene.objects),flush=True)
    bpy.ops.render.render(write_still=True)

