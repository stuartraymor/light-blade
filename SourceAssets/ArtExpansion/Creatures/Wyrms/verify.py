"""Check each model, joint palette, bind transform, indexed triangle and motion channel."""
import json,struct,numpy as np
from pathlib import Path
def check(p):
 data=p.read_bytes()
 magic,version,size,length,header=struct.unpack('<4sIII4s',data[:20])
 assert magic==b'glTF' and version==2 and size==len(data) and header==b'JSON'
 g=json.loads(data[20:20+length])
 offset=28+length
 def get(i):
  a=g['accessors'][i];v=g['bufferViews'][a['bufferView']]
  assert v.get('byteOffset',0)+v['byteLength']<=len(data)-offset and not v.get('byteStride')
  cols={'VEC3':3,'SCALAR':1,'VEC4':4,'VEC2':2,'MAT4':16}[a['type']]
  arr=np.frombuffer(data,dtype={5126:'<f4',5125:'<u4',5123:'<u2'}[a['componentType']],count=cols*a['count'],offset=offset+v.get('byteOffset',0)+a.get('byteOffset',0)).reshape(-1,cols)
  assert np.isfinite(arr).all()
  return arr
 skin=g['skins'][0]
 inv=get(skin['inverseBindMatrices']).reshape(-1,4,4)
 parents={child:i for i,node in enumerate(g['nodes']) for child in node.get('children',[])}
 pos={}
 for k,i in enumerate(skin['joints']):
  pos[i]=np.array(g['nodes'][i]['translation'])+pos.get(parents.get(i),0)
  assert np.linalg.norm(pos[i]+inv[k,3,:3])<1e-5
 count=0
 for m in g['meshes'][0]['primitives']:
  a={name:get(i) for name,i in m['attributes'].items()}
  f=get(m['indices'])
  assert len(f)%3==0 and np.max(f)<len(a['POSITION'])
  assert np.allclose(a['WEIGHTS_0'].sum(1),1,atol=1e-5)
  assert a['JOINTS_0'].max()<len(inv)
  count+=len(f)//3
 for clip in g['animations']:
  for channel in clip['channels']:
   sm=clip['samplers'][channel['sampler']]
   t=get(sm['input'])[:,0];val=get(sm['output'])
   assert len(t)==len(val) and (np.diff(t)>0).all()
   assert channel['target']['node'] in pos
   if channel['target']['path']=='rotation':assert np.allclose(np.linalg.norm(val,axis=1),1,atol=1e-5)
 print(p.stem,count,len(pos),len(g['animations']))
if __name__=='__main__':
 for path in sorted(Path(__file__).parent.glob('*.glb')):check(path)
