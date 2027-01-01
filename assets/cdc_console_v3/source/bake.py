"""Contact occlusion for the bench's flat-light rendering path.

All visibility queries are in the same Y-up frame as the exported asset. Lit
variants, label ink and interchangeable glass never darken the neighbouring
instruments. Moving elements receive light without leaving shadows on the deck
once the operator changes their position.
"""
import hashlib
import math
from pathlib import Path
import time
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

CACHE=Path(__file__).resolve().parents[1]/'mocks/source/cache'
EYE=np.array([0.,1.2,1.45])
RAYS=26

def _norm(v):
    return np.sqrt((v*v).sum(axis=-1))

def _rays(normal):
    n=Vector(normal)
    n.normalize()
    u=n.orthogonal().normalized()
    v=n.cross(u)
    for i in range(RAYS):
        a=2.39996322973*i
        r=math.sqrt((i+.5)/RAYS)
        yield n*math.sqrt(1-r*r)+u*(r*math.cos(a))+v*(r*math.sin(a))

def _sample(tree,points,normals):
    """Distance-weighted cosine hemisphere. A nearby lip matters more than the far wall."""
    cast=tree.ray_cast
    directions={}
    out=np.empty(len(points),dtype='f')
    for i,(p,n) in enumerate(zip(points.tolist(),normals.tolist())):
        axis=tuple(round(k*12) for k in n)
        rays=directions.get(axis)
        if rays is None:
            rays=directions[axis]=list(_rays(n))
        start=Vector(p)+Vector(n)*.00036
        shadow=0.
        for ray in rays:
            hit=cast(start,ray,.145)[3]
            if hit is not None:
                shadow+=(1.-hit/.145)/(1.+hit*17.)
        out[i]=shadow/RAYS
    return out

def _refine(chunks,tree):
    """Split only larger, operator-facing panel triangles. Keep silhouettes fixed."""
    origin=Vector(EYE)
    candidates=[]
    for k,chunk in enumerate(chunks):
        if chunk['owner']!=0 or not chunk['shade']:continue
        f=chunk['rows'].reshape(-1,3,9)
        p=f[:,:,:3]
        center=p.mean(axis=1)
        n=np.cross(p[:,1]-p[:,0],p[:,2]-p[:,0])
        area=_norm(n)*.5
        facing=((EYE-center)*n).sum(axis=1)>0
        use=np.where(facing & (area>.00016) & (center[:,1]>.42))[0]
        if len(use)==0:continue
        score=np.zeros(len(f))
        for j in use:
            count=0
            for t in (center[j], .76*p[j,0]+.24*center[j], .76*p[j,1]+.24*center[j], .76*p[j,2]+.24*center[j]):
                vec=Vector(t)-origin
                if tree.ray_cast(origin,vec.normalized(),vec.length-.0008)[0] is None:count+=1
            if count:
                dist=np.linalg.norm(center[j]-EYE)
                score[j]=area[j]*(.53+.47*count/4)/max(.8,dist)**1.4
        # The two halves of a long panel can have different visibility samples.
        # Use a shared density on coplanar neighbours to avoid a diagonal seam.
        adjacent={}
        for j in use:
            for edge in (0,1,2):
                a,b=sorted((tuple(p[j,edge]),tuple(p[j,(edge+1)%3])))
                other=adjacent.setdefault((a,b),j)
                if other!=j and n[j]@n[other]>3.99*area[j]*area[other]:
                    density=max(score[j]/area[j],score[other]/area[other])
                    score[j],score[other]=area[j]*density,area[other]*density
        candidates.append((chunk,f,score))
    # Iterate all candidate materials together to distribute a fixed triangle budget.
    budget=102000
    for step in range(15):
        if not budget:break
        ids=[np.flatnonzero(scores>.000103) for _,_,scores in candidates]
        total=sum(map(len,ids))
        if total==0:break
        if total>budget:
            weights=np.concatenate([scores[m] for (_,_,scores),m in zip(candidates,ids)])
            limit=np.partition(weights,total-budget)[total-budget]
            ids=[m[scores[m]>limit] for (_,_,scores),m in zip(candidates,ids)]
        updated=[]
        for (chunk,f,scores),m in zip(candidates,ids):
            if not len(m):
                updated.append((chunk,f,scores))
                continue
            p=f[m,:,:3]
            side=np.argmax(((p-np.roll(p,-1,axis=1))**2).sum(axis=2),axis=1)
            a,b,c=(f[m,(side+j)%3,:] for j in range(3))
            mid=(a+b)*.5
            mid[:,3:6]/=np.maximum(1e-10,_norm(mid[:,3:6])[:,None])
            first=np.stack((a,mid,c),axis=1)
            second=np.stack((mid,b,c),axis=1)
            f[m]=first
            f=np.concatenate((f,second))
            scores[m]*=.5
            scores=np.concatenate((scores,scores[m]))
            updated.append((chunk,f,scores))
            budget-=len(m)
        candidates=updated
    for chunk,f,_ in candidates:chunk['rows']=f.reshape(-1,9)
    print('Refinement:',102000-budget,'additional triangles')

def finish(chunks,matrices):
    start=time.perf_counter()
    surfaces=[c['rows'][:,:3] for c in chunks if c['owner']==0 and c['shade']]
    shell=np.concatenate(surfaces).reshape(-1,3,3)
    p=shell.reshape(-1,3)
    tree=BVHTree.FromPolygons(p.tolist(),np.arange(len(p)).reshape(-1,3).tolist(),all_triangles=True)
    _refine(chunks,tree)
    samples=[]
    for c in chunks:
        if not c['shade']:continue
        table=c['rows']
        m=matrices[c['owner']]
        points=table[:,:3]@m[:3,:3].T + m[:3,3]
        normals=table[:,3:6]@m[:3,:3].T
        samples.append(np.column_stack((points,normals)).astype('f'))
    rows=np.concatenate(samples)
    keys=np.rint(rows*np.array([8000]*3+[130]*3)).astype('i').view('V24').ravel()
    _,indexes,reverse=np.unique(keys,return_index=True,return_inverse=True)
    sample=rows[indexes]
    digest=hashlib.sha256(shell.tobytes()+sample.tobytes()+str(RAYS).encode()).hexdigest()[:24]
    cache=CACHE/f'ao-{digest}.npy'
    CACHE.mkdir(exist_ok=True,parents=True)
    if cache.exists():occlusion=np.load(cache,allow_pickle=False)
    else:
        occlusion=_sample(tree,sample[:,:3],sample[:,3:])
        np.save(cache,occlusion,allow_pickle=False)
    pos=sample[:,:3]
    n=sample[:,3:]
    # Recesses keep bounced light. Upper-facing paint picks up the ceiling.
    inward=(EYE-pos)
    inward/=_norm(inward)[:,None].clip(.01)
    facing=(n*inward).sum(axis=1).clip(0,1)
    light=(.835+.165*n[:,1]+.116*facing-.04*n[:,0]).clip(.62,1.05)
    value=(light*np.exp(-1.94*occlusion)).clip(.30,1.)
    # A soft return at the base of the cabinets anchors them to the deck.
    value*=1.-.29*np.exp(-pos[:,1].clip(0)/.14)
    tone=value[reverse.ravel()]
    start_idx=0
    for c in chunks:
        if not c['shade']:continue
        f=c['rows']
        end=start_idx+len(f)
        f[:,8]=np.clip(tone[start_idx:end]*(.42+.6*f[:,8]),.3,1)
        start_idx=end
    print('Visibility:',len(sample),'points,',round(time.perf_counter()-start,2),'seconds',np.percentile(value,[0,10,25,50,90,100]))

