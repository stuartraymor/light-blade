"""Read-only structural checks independent of export."""
from pathlib import Path
from struct import unpack_from
import json,numpy as np
for path in sorted(Path(__file__).parent.glob('SK_*.glb')):
    raw=path.read_bytes()
    magic,version,length,js,tag=unpack_from('<4sIII4s',raw)
    assert magic==b'glTF' and version==2 and length==len(raw) and tag==b'JSON'
    d=json.loads(raw[20:20+js])
    buf=raw[28+js:]
    assert len(buf)==d['buffers'][0]['byteLength']
    def read(i):
        a=d['accessors'][i];v=d['bufferViews'][a['bufferView']]
        dtype={5123:'H',5125:'I',5126:'f'}[a['componentType']]
        result=np.frombuffer(buf[v['byteOffset']:v['byteOffset']+v['byteLength']],dtype).reshape(a['count'],-1)
        assert np.all(np.isfinite(result))
        return result
    total=0
    n=len(d['skins'][0]['joints'])
    assert len(read(d['skins'][0]['inverseBindMatrices']))==n
    assert len(d['images'])==3
    for im in d['images']:
        v=d['bufferViews'][im['bufferView']]
        assert unpack_from('>II',buf,v['byteOffset']+16)==(1024,1024)
    assert len(d['animations'])==4
    ibm=read(d['skins'][0]['inverseBindMatrices']).reshape(n,4,4)
    w=np.asarray([node['translation'] for node in d['nodes'][:n]])
    for j,node in enumerate(d['nodes'][:n]):
        for child in node.get('children',[]):
            assert child>j
            w[child]+=w[j]
    assert np.allclose(ibm[:,3,:3],-w,atol=1e-6)
    for p in d['meshes'][0]['primitives']:
        attrs={k:read(v) for k,v in p['attributes'].items()}
        indices=read(p['indices'])
        assert indices.max()<len(attrs['POSITION'])
        assert attrs['JOINTS_0'].max()<n
        assert np.allclose(attrs['WEIGHTS_0'].sum(axis=1),1)
        assert np.allclose(np.linalg.norm(attrs['NORMAL'],axis=1),1,atol=.001)
        tri=attrs['POSITION'][indices.reshape(-1,3)]
        area=np.linalg.norm(np.cross(tri[:,1]-tri[:,0],tri[:,2]-tri[:,0]),axis=1)
        assert np.all(area>0)
        total+=len(indices)//3
    for clip in d.get('animations',[]):
        for ch in clip['channels']:
            sampler=clip['samplers'][ch['sampler']]
            t=read(sampler['input']).flatten()
            v=read(sampler['output'])
            assert (np.diff(t)>0).all() and len(t)==len(v)
            assert np.allclose(v[0],v[-1],atol=1e-6)
            assert ch['target']['node']<n
            if ch['target']['path']=='rotation':assert np.allclose(np.linalg.norm(v,axis=1),1)
    print(path.name,total,n,len(d.get('animations',[])))
