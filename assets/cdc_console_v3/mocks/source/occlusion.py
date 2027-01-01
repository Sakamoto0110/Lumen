"""Sample the eye-to-glass lines in the mock's neutral pose."""
from mathutils.bvhtree import BVHTree
from bpy_extras.object_utils import world_to_camera_view
from collections import Counter

def glass_check():
    coords=[]
    polys=[]
    owners=[]
    bpy.context.view_layer.update()
    start=eye.matrix_world.translation
    for ob in scene.objects:
        if ob.type!='MESH' or not (ob.parent==root or (design=='P' and ob.parent in parts.values())) or ob.hide_render:
            continue
        n=len(coords)
        coords.extend(ob.matrix_world@pt.co for pt in ob.data.vertices)
        for face in ob.data.polygons:
            polys.append(tuple(n+i for i in face.vertices))
            owners.append(ob.name)
    tree=BVHTree.FromPolygons(coords,polys,all_triangles=False)
    checks={}
    for name in ['camera_main','contact','radar','thermal','limit_line','log_weapons','log_power','log_cooling','log_hull']:
        surf=surface_lookup[name] if design=='P' else next(ob for ob in scene.objects if ob.type=='MESH' and ob.data.name.split('.')[0]==name and ob.parent==root)
        w=max(vv.co.x for vv in surf.data.vertices)
        h=max(vv.co.z for vv in surf.data.vertices)
        blocked=Counter()
        clips=Counter()
        count=0
        cameras=[eye]
        if name in ('contact','radar'):
            cameras.append(radar_view)
            if name=='contact':cameras.append(port)
        if name.startswith("log_"):
            cameras=[port if name in ('log_weapons','log_hull') else starboard]
        for i in range(-20,21):
            for j in range(-13,14):
                u=.997*i/20
                vv=.997*j/13
                if name=='radar' and u*u+vv*vv>.94**2:continue
                pt=surf.matrix_world@Vector((w*u,0,h*vv))
                diff=pt-start
                count+=1
                hit=tree.ray_cast(start,diff.normalized(),diff.length-.0003)
                if hit[2] is not None:
                    blocked[owners[hit[2]]]+=1
                for cam in cameras:
                    q=world_to_camera_view(scene,cam,pt)
                    if q.z<0 or not (0<=q.x<=1 and 0<=q.y<=1):
                        clips[cam.name]+=1
        checks[name]={'rays':count,'blocked':dict(blocked),'clipped':dict(clips)}
    (cache/'visibility.json').write_text(json.dumps(checks,indent=2),'utf-8')
glass_check()
