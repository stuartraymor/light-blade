"""Attach the source hero idle to KaelenRanger with eased endpoint closure."""
from pathlib import Path
import json,struct,copy
import numpy as np
from verify_wardrobe import parse
folder=Path(__file__).resolve().parent
hero,source=parse(folder.parents[1]/'models/hero.glb')
ranger=folder/'KaelenRanger.glb'
g,r=parse(ranger)
assert g['nodes'][:53]==hero['nodes'][:53]
assert np.array_equal(r(0),source(0))
data=ranger.read_bytes()
buf=bytearray(data[28+struct.unpack_from('<I',data,12)[0]:])
idle=next(x for x in hero['animations'] if x['name']=='idle')
clip=copy.deepcopy(idle)
clip['name']='KaelenTrailIdle'
mapping={}
outputs={s['output'] for s in idle['samplers']}
def adjusted(i):
    q=source(i).copy()
    if i in outputs and len(q)>1:
        n=min(7,len(q))
        t=np.linspace(0,1,n)[:,None]
        q[-n:]+=(q[0]-q[-1])*(t*t*(3-2*t))
        if q.shape[1]==4:
            q[-n:]/=np.linalg.norm(q[-n:],axis=1)[:,None]
        q[-1]=q[0]
    return q
def append(i):
    if i not in mapping:
        chunk=adjusted(i).tobytes()
        a=copy.deepcopy(hero['accessors'][i])
        a['bufferView']=len(g['bufferViews'])
        g['bufferViews'].append(dict(buffer=0,byteOffset=len(buf),byteLength=len(chunk)))
        buf.extend(chunk)
        buf.extend(bytes(-len(buf)%4))
        mapping[i]=len(g['accessors'])
        g['accessors'].append(a)
    return mapping[i]
for sampler in clip['samplers']:
    for field in ('input','output'):sampler[field]=append(sampler[field])
g['animations']=[clip]
g['meshes'][0]['name']=g['nodes'][-1]['name']='KaelenTrail'
g['buffers'][0]['byteLength']=len(buf)
j=json.dumps(g,separators=(',',':')).encode()
j+=b' '*(-len(j)%4)
path=folder/'Artisans'/'KaelenTrail.glb'
path.parent.mkdir(exist_ok=True)
path.write_bytes(struct.pack('<4sIII4s',b'glTF',2,28+len(j)+len(buf),len(j),b'JSON')+j+struct.pack('<I4s',len(buf),b'BIN\0')+buf)
d,read=parse(path)
for i,k in mapping.items():
    assert np.array_equal(adjusted(i),read(k))
errors=[]
for sampler in clip['samplers']:
    q=read(sampler['output'])
    errors.append(np.abs(q[0]-q[-1]).max())
print(len(mapping),'idle accessors verified. Max loop endpoint delta',max(errors))
