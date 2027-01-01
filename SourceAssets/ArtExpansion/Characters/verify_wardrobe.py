"""Validate outfit skeletons, geometry and animation storage without Unreal."""
from pathlib import Path
import json,struct
import numpy as np

def parse(file):
    data=file.read_bytes()
    tag,version,total,n,kind=struct.unpack_from('<4sIII4s',data)
    assert tag==b'glTF' and kind==b'JSON' and version==2 and total==len(data)
    d=json.loads(data[20:20+n])
    buf=data[28+n:]
    assert len(buf)==d['buffers'][0]['byteLength']
    def read(i):
        a=d['accessors'][i]
        v=d['bufferViews'][a['bufferView']]
        raw=buf[v['byteOffset']:v['byteOffset']+v['byteLength']]
        return np.frombuffer(raw,{5126:'f',5125:'I',5123:'H'}[a['componentType']]).reshape(a['count'],-1)
    return d,read

def validate():
    folder=Path(__file__).resolve().parent
    files=sorted(folder.glob('*.glb'))+list((folder/'Distance').glob('*.glb'))+list((folder/'Artisans').glob('*.glb'))
    assert len(files)==26
    for file in files:
        d,read=parse(file)
        if 'skins' in d:
            base='hero' if file.stem.startswith('Kaelen') else 'folk_f' if file.stem.removesuffix('Master') in ('Elder','Hunter','Healer','Innkeeper','Merchant') else 'folk_m'
            ref,original=parse(folder.parents[1]/'models'/(base+'.glb'))
            assert d['nodes'][:53]==ref['nodes'][:53]
            assert d['nodes'][27]['name']=='hand_r'
            assert np.array_equal(read(d['skins'][0]['inverseBindMatrices']),original(ref['skins'][0]['inverseBindMatrices']))
            if base!='hero' or file.stem=='KaelenTrail':
                clip=d['animations'][0]
                for channel in clip['channels']:
                    sampler=clip['samplers'][channel['sampler']]
                    t=read(sampler['input'])
                    q=read(sampler['output'])
                    assert np.all(np.diff(t[:,0])>0) and len(t)==len(q)
                    assert np.allclose(q[0],q[-1])
                    if q.shape[1]==4:
                        assert np.allclose(np.linalg.norm(q,axis=1),1)
                        assert len(q)==1 or (q[1:]*q[:-1]).sum(axis=1).min()>0
        count=0
        for f in d['meshes'][0]['primitives']:
            attrs={k:read(i) for k,i in f['attributes'].items()}
            n=len(attrs['POSITION'])
            assert all(len(v)==n and np.isfinite(v).all() for v in attrs.values())
            ind=read(f['indices'])
            assert ind.max()<n and len(ind)%3==0
            assert np.allclose(np.linalg.norm(attrs['NORMAL'],axis=1),1)
            if 'skins' in d:
                assert np.allclose(attrs['WEIGHTS_0'].sum(1),1)
                assert attrs['JOINTS_0'].max()<53
            count+=len(ind)//3
        print(file.name,count,len(d['materials']))

if __name__=='__main__':
    validate()
