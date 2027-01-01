"""Run after export. Read the emitted GLB directly, independent of construction."""
import io,json,struct
from pathlib import Path
import numpy as np
from PIL import Image
def read(path):
    b=path.read_bytes()
    magic,version,length,n=struct.unpack_from('<4sIII',b)
    assert magic==b'glTF' and version==2 and length==len(b)
    data=json.loads(b[20:20+n])
    start=28+n
    def view(i):
        v=data['bufferViews'][i]
        o=start+v['byteOffset']
        return b[o:o+v['byteLength']]
    def arr(i):
        a=data['accessors'][i]
        ar=np.frombuffer(view(a['bufferView']),dtype={5126:'<f4',5125:'<u4'}[a['componentType']])
        assert np.isfinite(ar).all()
        return ar.reshape(a['count'],-1)
    for img in data['images']:
        Image.open(io.BytesIO(view(img['bufferView']))).verify()
    out={}
    for node in data['nodes']:
        count=0
        for p in data['meshes'][node['mesh']]['primitives']:
            a={k:arr(v) for k,v in p['attributes'].items()}
            v=a['POSITION']
            assert all(len(el)==len(v) for el in a.values())
            assert np.allclose(np.linalg.norm(a['NORMAL'],axis=1),1)
            i=arr(p['indices']).reshape(-1,3)
            assert i.max()<len(v)
            x,y,z=v[i].transpose(1,0,2)
            assert np.min(np.linalg.norm(np.cross(y-x,z-x),axis=1))>0
            count+=len(i)
        out[node['name']]=count
    return out
for name in ('Whisperfang.glb','Understory.glb','RoadWardens.glb'):
    path=Path(__file__).parent/name
    a,b=read(path),read(path.parent/'Distance'/name)
    assert a.keys()==b.keys()
    for k in a:
        assert b[k]<a[k]
        print(k,a[k],b[k])
    print('Total',sum(a.values()),sum(b.values()))
