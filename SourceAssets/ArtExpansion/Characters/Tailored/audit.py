"""Tailoring fit audit. All distances in mm. Processes one mapped output at a time."""
import json,mmap,struct,sys,csv
from pathlib import Path
import numpy as np
here=Path(__file__).resolve().parent
class Asset:
    def __init__(self,file):
        with file.open('rb') as f:self.raw=mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ)
        n=struct.unpack_from('<I',self.raw,12)[0]
        self.g=json.loads(self.raw[20:20+n])
        self.base=n+28
        self.slots={self.g['materials'][p['material']]['name']:p for p in self.g['meshes'][0]['primitives']}
    def read(self,k):
        a=self.g['accessors'][k];v=self.g['bufferViews'][a['bufferView']]
        return np.frombuffer(self.raw[self.base+v['byteOffset']:self.base+v['byteOffset']+v['byteLength']],dtype={5126:'f',5125:'I',5123:'H'}[a['componentType']]).reshape(a['count'],-1)
    def pos(self,name):
        return self.read(self.slots[name]['attributes']['POSITION'])
def clearance(P,Q):
    gaps=[]
    for a in P[::max(1,len(P)//86)]:
        near=Q[np.abs(Q[:,1]-a[1])<.16]
        if not len(near):near=Q
        gaps.append(np.min(np.linalg.norm(near-a,axis=1)))
    return tuple(int(round(n*1000)) for n in np.percentile(gaps,[0,50,95]))
def rotate(q):
    x,y,z,w=q
    return np.array([[1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)],[2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)],[2*(x*z-y*w),2*(y*z+x*w),1-2*x*x-2*y*y]])
def audit(path):
    src=here.parent/'Portraits'/path.name.replace('Tailored','Portrait')
    ref=Asset(src)
    asset=Asset(path)
    g=asset.g
    assert g['nodes'][:53]==ref.g['nodes'][:53] and g['skins']==ref.g['skins']
    assert np.array_equal(asset.read(0),ref.read(0))
    for slot in ('brows','eyes','skin'):
        assert asset.slots[slot]==ref.slots[slot]
        for k in asset.slots[slot]['attributes'].values():assert np.array_equal(asset.read(k),ref.read(k))
    bind=-asset.read(0)[:,12:15]
    shoulder=np.linalg.norm(bind[6]-bind[25])
    arm=np.linalg.norm(bind[7]-bind[6])+np.linalg.norm(bind[8]-bind[7])
    height=asset.pos('skin')[:,1].max()
    cloth=asset.pos(list(asset.slots)[-1])
    inner=np.concatenate([asset.pos(n) for n in ('belt','skirt','shirt','jerkin','bracers','plate','thread','pine') if n in ref.slots])
    hem=cloth[cloth[:,1]>.9]
    root=cloth[cloth[:,1]>cloth[:,1].max()-.072]
    # Check wrist center positions along idle without evaluating full skinning.
    motion=g['animations'][0]
    samplers=motion['samplers']
    values={ch['target']['node']:asset.read(samplers[ch['sampler']]['output']) for ch in motion['channels'] if ch['target']['path']=='rotation'}
    t0=np.repeat(np.eye(4)[None,:,:],53,axis=0)
    for i,node in enumerate(g['nodes'][:53]):t0[i,:3,3]=node.get('translation',[0]*3)
    wrists=[]
    for k in range(min(map(len,values.values()))):
        t=t0.copy()
        for a,value in values.items():t[a,:3,:3]=rotate(value[k])
        for a,node in enumerate(g['nodes'][:53]):
            for child in node.get('children',[]):t[child]=t[a]@t[child]
        p=t[[8,27],:3,3]-t[1,:3,3]
        wrists.append(np.linalg.norm(p[:,[0,2]],axis=1))
    return [path.stem,*[round(float(v)*1000) for v in [height,shoulder,arm,min(np.ravel(wrists))]],*clearance(root,inner),*clearance(hem,inner)]
if __name__=='__main__':
    print('Name,skin height,shoulder width,arm reach,min wrist radius,top edge nearest,top median,top P95,upper nearest,upper median,upper P95')
    for path in sorted(here.glob('*Tailored.glb')):
        print(*audit(path),sep=',',flush=True)
