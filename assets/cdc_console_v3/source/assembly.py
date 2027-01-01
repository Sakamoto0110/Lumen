"""Interactive visual asset for the Kestrel bench. All geometry is authored in metres."""
from contextlib import contextmanager
from collections import defaultdict
from runpy import run_path
spec=run_path(str(repo/'tools/check_console_model.py'))
asset=here.parents[1]
source=asset/'source'
parts,frames,surface_lookup,screen_keys,preview_angles={},{},{},{},{}
series=defaultdict(int)
def ordinal(label):
    series[label]+=1
    return series[label]
def rigid(t):
    return Matrix.Translation(t.translation)@t.to_quaternion().to_matrix().to_4x4()
def gl_vector(v):
    return [v[0],v[2],-v[1]]
def register(ob,id,role,**extra):
    assert id not in parts,id
    parts[id]=ob
    frames[ob]=ob.matrix_basis.copy()
    if role=='reserved':meta=dict(reserved_for=id)
    elif role=='lamp_lit':meta=dict(pixie_role=role,**extra)
    else:meta=dict(pixie_role=role,pixie_id=id,**extra)
    for k,val in meta.items():
        if isinstance(val,(str,int,float)):ob[k]=val
    ob['kestrel_json']=json.dumps(meta,separators=(',',':'))
    return ob
def attach(node,items):
    inv=frames[node].inverted()
    for ob in items:
        if ob.parent!=root or ob==node:continue
        mat=ob.matrix_basis.copy()
        ob.parent=node
        ob.matrix_basis=inv@mat
@contextmanager
def group(node):
    seen=set(scene.objects)
    yield
    attach(node,[ob for ob in scene.objects if ob not in seen])
def part(id,role,t,**p):
    ob=obj(None,rigid(t),id)
    ob.empty_display_size=.015
    if role!='control':return register(ob,id,role,**p)
    kind=spec['CONTROLS'][id.split('__')[0]]
    unit='m' if p.get('motion')=='slide' else 'deg'
    stops=p['positions']
    names=spec['AXES'].get(id,['travel' if unit=='m' else 'angle'])
    axes=[dict(name=key,unit=unit,axis=gl_vector(p[ax]),range=[min(stops),max(stops)])
          for key,ax in zip(names,['axis','axis2'])]
    extra=dict(kind=kind,axes=axes)
    labels=spec['SWITCHES'].get(id) or (['closed','open'] if kind=='cover' else None)
    if labels:
        assert len(stops)==len(labels),id
        extra['positions']=[dict(name=n,at=a) for n,a in zip(labels,stops)]
    for k,val in spec['COVERS'].items():
        if val==id:extra['guard']=k
    if id in spec['WITH_AUTO']:extra['auto_at']=-151.
    if 'spring' in p:extra['spring']=p['spring']
    return register(ob,id,role,**extra)
def control(id,t,axis,stops,items,slide=False):
    node=part(id,'control',t,axis=axis,positions=stops,motion='slide' if slide else 'rotate')
    attach(node,items)
    return node
def switch_stops(id,extent=31):
    n=len(spec['SWITCHES'].get(id,[])) or 2
    return [round(-extent+2*extent*i/(n-1),5) for i in range(n)]
def contact_parts(index,q,lid,caps,lever):
    id=['master_arm','barrel_heat_lock','overload','coupling','distributor_a','distributor_b'][index]
    control('guard_'+id,lid,[-1,0,0],[0,51],caps)
    control(id,q@pose(0,-.028,0),[1,0,0],[27,-27,0] if index>=4 else [27,-27],lever)
def gear_drum(t):
    positions=[dict(name=s,at=-72*i) for i,s in enumerate(('none','1','2','3','4'))]
    with group(part('indicator_gear','drum',t,axis=[1,0,0],unit='deg',positions=positions)):
        for i,title in enumerate(('-','1','2','3','4')):
            f=t@pose(tilt=-72*i)
            box(f,0,-.038,0,.129,.004,.058,seal,.002)
            text(f,0,-.041,0,title,.045,white,.074,True)
def finish_parts():
    register(chair_root,'chair','chair')
    part('stand_point','stand',pose(.842,-2.079,0))
    # The glTF view marker looks down -Z. A Blender Empty looks down +Y here.
    t=pose(0,-1.45,1.2,math.degrees(math.atan2(.17,1.45)))
    part('seat_eye','view',t,vertical_fov_deg=60.)
    for node in parts.values():
        if node.get('pixie_role')=='lamp_lit':
            for ob in node.children:
                ob.hide_render=True
                ob.hide_viewport=True

base_meter,base_tag,base_dial,base_key,base_toggle=meter,tag,dial,keycap,toggle
def meter(t,x,z,r,kind,angle):
    suffix={'TRAVERSE':'traverse','ELEV':'elevation','RATE':'cadence','SPEED':'turret_rpm',
          'HYD':'hydraulic_pressure','DRIVE':'motor_load','STORE':'local_reserve','LOOP °C':'coolant_temp','FLOW':'coolant_flow'}.get(kind)
    if kind in ('MOTOR','OIL'):
        suffix=('motor' if kind=='MOTOR' else 'gearbox')+'_temp_'+('traverse' if ordinal(kind)==1 else 'elevation')
    if kind in ('GEAR','LIFE','TEMP'):
        suffix={'TEMP':'barrel_temp_','LIFE':'barrel_condition_','GEAR':'gear_condition_'}[kind]+str(ordinal(kind))
    if kind in ('LOAD','BUS °C'):
        suffix='distributor_'+('a' if ordinal(kind)==1 else 'b')+('_temp' if kind=='BUS °C' else '')
    id='gauge_'+suffix
    limits=spec['NEEDLES'][id] or {'TRAVERSE':(-180,180),'ELEV':(-90,90)}.get(kind,(0,200))
    base_meter(t,x,z,r,kind,0)
    hand=created[-3:]
    needle=part(id,'needle',t@pose(x,-.045,z),axis=[0,0,-1],angles=[-135,135],values=list(limits),unit='deg')
    attach(needle,hand)
    preview_angles[id]=angle
def light_variant(node,id,t,state,caption,w,h,fill):
    lit=part(id+' / '+state,'lamp_lit',t,state=state)
    with group(lit):base_tag(t,0,0,caption,w,fill,h)
    attach(node,[lit])
def tag(t,x,z,s,w=.105,color=None,h=.028):
    if s=='TRACK':
        return track_plate(t,x,z,w,h)
    suffix={'UNSTABLE':'chamber_unstable','VALID':'solution_valid','EXPIRED':'solution_expired',
            'JAM':'gear_jammed','BRAKE':'brake_dropped','TIE':'tie_closed','CUT':'load_cut'}.get(s)
    if s in ('LOCK','STALL','READY','RELOAD'):
        key={'LOCK':'locked','STALL':'stalled'}.get(s,'state')
        suffix='barrel_'+key+'_'+str(ordinal('lamp_'+key))
    if s=='TRIP':suffix='tripped_'+('a' if ordinal('trip')==1 else 'b')
    if not suffix:return base_tag(t,x,z,s,w,color,h)
    id='lamp_'+suffix
    frame=t@pose(x,0,z)
    node=part(id,'lamp',frame)
    with group(node):base_tag(t,x,z,'' if 'state' in suffix else s,w,None,h)
    for state in spec['LAMPS'][id]:
        title=s if state=='on' else state.upper()
        light_variant(node,id,frame,state,title,w,h,lime if title in ('VALID','READY','TIE') else lamp)


def magnification_switch(t,x,z):
    frame=t@pose(x,0,z)
    stops=switch_stops('camera_mag',135)
    cyl(frame,0,-.01,0,.043,.009,ink,48)
    for i,degrees in enumerate(stops):
        mark=frame@pose(roll=degrees)
        major=i%5==0
        box(mark,0,-.016,.037,.0028 if major else .0016,.002,.009 if major else .004,
            ochre if major else white,0)
    with group(part('camera_mag','control',frame,axis=[0,1,0],positions=stops)):
        cyl(frame,0,-.029,0,.027,.029,knob,24)
        for i in range(24):
            box(frame@pose(roll=i*15),0,-.029,.027,.003,.025,.002,iron,.0006)
        cyl(frame,0,-.045,0,.024,.006,ochre,36)
        cyl(frame,0,-.049,0,.020,.004,iron,36)
        box(frame,0,-.052,.013,.004,.002,.023,white,.0006)
    text(t,x,-.014,-.043,'MAG',.019,white,.081,True)
    preview_angles['camera_mag']=stops[0]

def dial(t,x,z,s,r=.036,angle=24):
    id={'STATION':'station_select','CADENCE':'cadence','MODE':'radar_mode','SCALE':'radar_scale',
        'POWER':'motor_power','RPM':'requested_rpm','INJECT':'injection','PUMP':'coolant_force',
        'FIRST':'coolant_first','SPEED':'projectile_speed','RELOAD':'reload_speed','RETURN':'return_speed',
        '':'display_page_main' if abs(x-.047)<.0001 else 'radar_sweep'}[s]
    i=len(created)
    base_dial(t,x,z,s,r,0)
    moving=created[i+14:len(created)-(1 if s else 0)]
    ctrl=control(id,t@pose(x,0,z),[0,1,0],switch_stops(id,135),moving)
    if id in spec['WITH_AUTO']:
        text(t,x-.042,-.002,z-.036,'A',.013,white,.014,True)
    preview_angles[id]=angle
def toggle(t,x,z,s,up=True,guard=False,w=.086):
    id={'EXTEND':'weapon_extend','SALVO':'salvo_mode','LOCK':'lock_mode','FOLLOW':'camera_target',
        'ARC':'radar_arc','':'keep_expired','AUTO':'auto_fire','POLICY':'shift_policy',
        'REGULATE':'regulation','CROSS':'coolant_cross','TIE':'bus_tie'}.get(s)
    if s.startswith('GEAR '):id='gear_enable_'+s[-1]
    i=len(created)
    base_toggle(t,x,z,s,up,guard,w)
    offset=31 if up else -31
    stops=[a-offset for a in switch_stops(id)]
    control(id,t@pose(x,-.021,z),[-1,0,0],stops,created[i+3:i+5])
def keycap(t,x,z,s,w=.082,h=.047,fill=None):
    id={'GRID':'display_main_layout','PANE':'display_main_quarter','NEXT':'contact_next','CLEAR':'contact_clear',
        '<':'camera_previous','MAIN':'camera_main','>':'camera_next','QUERY':'interrogate','CAUTION':'master_caution',
        'HAIL':'ask_intent','WARN':'warn_zone','VERIFY':'confirm_sighting','ACCEPT':'accept_claim',
        'REPAIR':'repair','ACK':'master_caution__2'}[s]
    base_key(t,x,z,s,w,h,fill)
    frame=t@pose(x,-.021,z)
    n=control(id,frame,[0,1,0],[0,.005],created[-3:],True)
    if id=='master_caution':
        lit=part(id+' / on','lamp_lit',frame,state='on')
        with group(lit):
            box(frame,0,0,0,w,.025,h,lamp,.006)
            box(frame,0,-.013,0,w-.01,.008,h-.009,lamp,.003)
            text(frame,0,-.018,0,s,.016,ink,w-.012,True)
        attach(n,[lit])
def load_switch(j,a,lever):
    id='shed_'+['injection','hull_services','reserve_charging','idle_stations','radar','cooling','active_station'][j]
    control(id,a@pose(0,-.022,0),[1,0,0],[0,70],lever)
exec((source/'glass.py').read_text('utf-8'))

