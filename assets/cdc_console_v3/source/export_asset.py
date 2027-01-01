"""Build one indexed, Y-up binary glTF from the active Kestrel authoring scene.

Run from Blender's Python environment. The source .blend keeps the editable objects,
while the game receives one mesh per interactive part and one static shell.
"""
from pathlib import Path
from collections import defaultdict
import json, struct, sys, math
import bpy
from mathutils import Matrix
import numpy as np

HERE=Path(__file__).resolve().parent
if str(HERE) not in sys.path:sys.path.insert(0,str(HERE))
import patina,export_mesh,bake
from importlib import reload
reload(bake)
reload(patina)

C=Matrix.Rotation(-math.pi/2,4,'X')
def y_up(a):
    return np.column_stack((a[:,0],a[:,2],-a[:,1]))

class Writer:
    def __init__(self):
        self.doc=dict(asset={'version':'2.0','generator':'Lumen Kestrel'},scene=0,
                      scenes=[dict(nodes=[0])],buffers=[],nodes=[],meshes=[],materials=[],
                      images=[],textures=[],bufferViews=[],accessors=[])
        self.stream=bytearray()
        self.textures={}
        self.materials={}
    def add(self,kind,obj):
        self.doc[kind].append(obj)
        return len(self.doc[kind])-1
    def view(self,raw,target=None):
        view=dict(buffer=0,byteOffset=len(self.stream),byteLength=len(raw))
        if target:view['target']=target
        self.stream.extend(raw)
        self.stream.extend(b'\0'*(-len(raw)%4))
        return self.add('bufferViews',view)
    def accessor(self,arr,position=False):
        index=arr.ndim==1
        size=1 if index else arr.shape[1]
        view=self.view(arr.tobytes(),34963 if index else 34962)
        component={'float32':5126,'uint32':5125,'uint16':5123,'uint8':5121}[str(arr.dtype)]
        a=dict(bufferView=view,componentType=component,count=len(arr),type='SCALAR' if index else 'VEC'+str(size))
        if position:a.update(min=arr.min(axis=0).tolist(),max=arr.max(axis=0).tolist())
        if component==5121:a['normalized']=True
        return self.add('accessors',a)
    def texture(self,image):
        key=image if image else 'Kestrel painted finish'
        if key not in self.textures:
            if image:
                data=bytes(image.packed_file.data) if image.packed_file else Path(bpy.path.abspath(image.filepath)).read_bytes()
                assert max(image.size)<=2048, image.name
            else:data=patina.texture_png()
            mime='image/png' if data.startswith(b'\x89PNG') else 'image/jpeg'
            idx=self.add('images',dict(name=image.name if image else key,mimeType=mime,bufferView=self.view(data)))
            self.textures[key]=self.add('textures',dict(source=idx))
        return self.textures[key]
    def edge_material(self,slot):
        import copy
        key=('wear',slot)
        if key not in self.materials:
            if 'wear' not in self.textures:
                i=self.add('images',dict(name='Rubbed enamel',mimeType='image/png',bufferView=self.view(patina.edge_png())))
                self.textures['wear']=self.add('textures',dict(source=i))
            material=copy.deepcopy(self.doc['materials'][slot])
            material['name']+=' | edges'
            pbr=material['pbrMetallicRoughness']
            pbr['baseColorTexture']={'index':self.textures['wear']}
            pbr['baseColorFactor']=[min(1,x*1.08) for x in pbr['baseColorFactor'][:3]]+[1.]
            pbr['roughnessFactor']=max(.18,pbr['roughnessFactor']-.07)
            self.materials[key]=(self.add('materials',material),True,False)
        return self.materials[key][0]

    def material(self,mat):
        if mat in self.materials:return self.materials[mat]
        bs=mat.node_tree.nodes.get('Principled BSDF') if mat and mat.node_tree else None
        images=[n.image for n in mat.node_tree.nodes if n.type=='TEX_IMAGE' and n.image] if bs else []
        color=list(bs.inputs['Base Color'].default_value[:3]) if bs else list(mat.diffuse_color[:3]) if mat else [.25]*3
        metal=bs.inputs['Metallic'].default_value if bs else 0
        rough=bs.inputs['Roughness'].default_value if bs else .5
        emit=[min(1,v*bs.inputs['Emission Strength'].default_value) for v in bs.inputs['Emission Color'].default_value[:3]] if bs else [0]*3
        textured=bool(images)
        coated=not textured and max(emit)<.1
        if textured:
            color=[1.,1.,1.]
            # A linked emission socket's fallback is white. Exporting the fallback
            # would wash the entire printed dial out in the game renderer.
            emit=[0.,0.,0.]
        elif coated:color=[min(1,v*1.10) for v in color]
        pbr=dict(baseColorFactor=color+[1.],metallicFactor=metal,roughnessFactor=rough)
        if coated or textured:pbr['baseColorTexture']=dict(index=self.texture(images[0] if images else None))
        ident=self.add('materials',dict(name=mat.name if mat else 'Natural',pbrMetallicRoughness=pbr,
                                        emissiveFactor=emit,doubleSided=False))
        self.materials[mat]=(ident,coated,textured)
        return self.materials[mat]
    def primitive(self,mat,rows):
        # Evaluate the final float32 positions. A bevel may collapse only after
        # transformation and quantization, even when its source mesh is valid.
        triangles=rows[:,:3].reshape(-1,3,3).astype(np.float64)
        u,v=triangles[:,1]-triangles[:,0],triangles[:,2]-triangles[:,0]
        valid=np.any(np.cross(u,v)!=0,axis=1)
        if not valid.all():
            rows=rows.reshape(-1,3,9)[valid].reshape(-1,9)
            if not len(rows):return None
        packed=rows.view(np.dtype('V36')).ravel()
        _,keep,indices=np.unique(packed,return_index=True,return_inverse=True)
        rows=rows[keep]
        attrs={'POSITION':self.accessor(rows[:,:3],True),'NORMAL':self.accessor(rows[:,3:6]),
               'TEXCOORD_0':self.accessor(rows[:,6:8])}
        if np.min(rows[:,8])<.997:
            colors=np.clip(np.round(rows[:,8]*255),0,255).astype('uint8')
            attrs['COLOR_0']=self.accessor(np.column_stack((colors,colors,colors,np.full(len(rows),255,dtype='uint8'))))
        return dict(attributes=attrs,indices=self.accessor(indices.ravel().astype('<u2' if len(rows)<65535 else '<u4')),material=mat)
    def save(self,path):
        self.doc['buffers']=[dict(byteLength=len(self.stream))]
        header=json.dumps(self.doc,ensure_ascii=False,allow_nan=False,separators=(',',':')).encode()
        header+=b' '*(-len(header)%4)
        blob=struct.pack('<4sIIII',b'glTF',2,28+len(header)+len(self.stream),len(header),0x4E4F534A)
        blob+=header+struct.pack('<II',len(self.stream),0x004E4942)
        pending=path.with_suffix('.glb.tmp')
        pending.write_bytes(blob+self.stream)
        pending.replace(path)
        print('Exported model',path.name,path.stat().st_size,'bytes',len(self.doc['nodes']),'nodes')

def export(root,path):
    bpy.context.view_layer.update()
    deps=bpy.context.evaluated_depsgraph_get()
    out=Writer()
    nodes=out.doc['nodes']
    children=root.children_recursive
    tagged=[root]+[o for o in children if 'kestrel_json' in o]
    index={ob:i for i,ob in enumerate(tagged)}
    for ob in tagged:
        if ob==root:
            nodes.append(dict(name='Kestrel'))
            continue
        e=json.loads(ob['kestrel_json'])
        m=C@ob.matrix_basis@C.inverted()
        q=m.to_quaternion()
        nodes.append(dict(name=e.get('pixie_id',ob.name),translation=list(m.translation),
                          rotation=[q.x,q.y,q.z,q.w],extras=e))
    for ob in tagged[1:]:
        nodes[index[ob.parent]].setdefault('children',[]).append(index[ob])
    cache={}
    groups=defaultdict(lambda:defaultdict(list))
    for ob in children:
        if ob.type not in ('MESH','FONT','CURVE','SURFACE'):continue
        owner=ob
        transform=Matrix.Identity(4)
        while owner not in index:
            transform=owner.matrix_basis@transform
            owner=owner.parent
        for material,p,n,uv in export_mesh.triangles(ob,transform,deps,cache):
            if not len(p):continue
            slot,paint,printed=out.material(material)
            if printed:
                assert uv is not None,ob.name
                uv[:,1]=1-uv[:,1]
            else:uv=patina.uv(p,n) if paint else np.zeros((len(p),2),np.float32)
            tone=patina.vertex_tone(p,n) if paint else np.ones(len(p),np.float32)
            if paint and owner==root and ob.data.name.startswith('Casting') and material.name[:6] in {'314C59','343B42','273942','597382','FFB52B'}:
                local=n@np.array(transform.to_3x3(),dtype='f')
                corner=np.max(np.abs(local),axis=1)<.972
                mask=np.repeat(corner.reshape(-1,3).all(axis=1),3)
                if mask.any():
                    worn=out.edge_material(slot)
                    edge_uv=patina.edge_uv(p[mask],n[mask])
                    groups[index[owner]][worn].append((y_up(p[mask]),y_up(n[mask]),edge_uv,tone[mask]))
                    p,n,uv,tone=p[~mask],n[~mask],uv[~mask],tone[~mask]
            if len(p):groups[index[owner]][slot].append((y_up(p),y_up(n),uv,tone))
    matrices=[np.array(C@root.matrix_world.inverted()@o.matrix_world@C.inverted(),dtype='f') for o in tagged]
    coated={idx for idx,paint,_ in out.materials.values() if paint}
    chunks=[]
    for i,batches in groups.items():
        for mat,batch in sorted(batches.items()):
            rows=np.column_stack([np.concatenate(col) for col in zip(*batch)]).astype('<f4')
            chunk=dict(owner=i,material=mat,shade=mat in coated,rows=rows)
            batches[mat]=chunk
            chunks.append(chunk)
    bake.finish(chunks,matrices)
    for i,batches in groups.items():
        prims=[prim for mat,batch in sorted(batches.items()) if (prim:=out.primitive(mat,batch['rows']))]
        assert prims,nodes[i]['name']
        nodes[i]['mesh']=out.add('meshes',dict(name=nodes[i]['name'],primitives=prims))
    # Keep structural geometry outside the floor origin node itself.
    if 'mesh' in nodes[0]:
        nodes[0].setdefault('children',[]).append(out.add('nodes',dict(name='Cabinet',mesh=nodes[0].pop('mesh'))))
    out.save(path)
if __name__=='__main__':
    root=next(o for o in bpy.context.scene.objects if o.get('kestrel_root'))
    export(root,HERE.parent/'kestrel.glb')

