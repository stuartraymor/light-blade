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
    for p in d['meshes'][0]['primitives']:
        attrs={k:read(v) for k,v in p['attributes'].items()}
        indices=read(p['indices'])
        assert indices.max()<len(attrs['POSITION'])
        assert attrs['JOINTS_0'].max()<n
        assert np.allclose(attrs['WEIGHTS_0'].sum(axis=1),1)
        assert np.allclose(np.linalg.norm(attrs['NORMAL'],axis=1),1,atol=.001)
        total+=len(indices)//3
    for clip in d.get('animations',[]):
        for ch in clip['channels']:
            sampler=clip['samplers'][ch['sampler']]
            t=read(sampler['input']).flatten()
            v=read(sampler['output'])
            assert (np.diff(t)>0).all() and len(t)==len(v)
            assert ch['target']['node']<n
            if ch['target']['path']=='rotation':assert np.allclose(np.linalg.norm(v,axis=1),1)
    print(path.name,total,n,len(d.get('animations',[])))
    # Compare decoded channels against the matching previous Elder export.
    family=next(k for k in ('Hart','Shroud','Vesper','Blackthorn','Griever') if k in path.stem)
    elder=path.parent.parent/'Horde'/('SK_'+family+'Elder.glb')
    b=elder.read_bytes()
    length=unpack_from('<I',b,12)[0]
    base=json.loads(b[20:20+length])
    source=b[28+length:]
    assert len(base['animations'])==len(d['animations'])==8
    for old,new in zip(base['animations'],d['animations']):
        assert old['name']==new['name'] and old['channels']==new['channels']
        for a1,a2 in zip(old['samplers'],new['samplers']):
            for attr in ('input','output'):
                oldview=base['bufferViews'][base['accessors'][a1[attr]]['bufferView']]
                start=oldview['byteOffset']
                assert read(a2[attr]).tobytes()==source[start:start+oldview['byteLength']]
    print('All 8 clip channels and sampled keys match',elder.name)
