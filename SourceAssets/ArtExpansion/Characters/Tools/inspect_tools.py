"""Check each exported workshop item independently of the generator."""
import json,struct,io,sys
from pathlib import Path
import numpy as np
from PIL import Image,ImageDraw
here=Path(__file__).resolve().parent
b=(here/'TradeTools.glb').read_bytes()
magic,version,size,n,tag=struct.unpack_from('<4sIII4s',b)
assert magic==b'glTF' and version==2 and size==len(b) and tag==b'JSON'
g=json.loads(b[20:20+n])
def read(i):
 v=g['bufferViews'][i]
 o=28+n+v['byteOffset']
 return b[o:o+v['byteLength']]
for im in g['images']:Image.open(io.BytesIO(read(im['bufferView']))).verify()
def arr(i):
 a=g['accessors'][i]
 q=np.frombuffer(read(a['bufferView']),dtype='f4' if a['componentType']==5126 else 'u4').reshape(a['count'],-1)
 assert np.isfinite(q).all()
 return q
im=Image.new('RGB',(1200,800),'#b9b4a7')
dr=ImageDraw.Draw(im)
assert len(g['meshes'])==len(g['nodes'])==11
for j,node in enumerate(g['meshes']):
 mesh=[]
 for p in node['primitives']:
  a={k:arr(i) for k,i in p['attributes'].items()}
  assert len(set(map(len,a.values())))==1
  assert np.allclose(np.linalg.norm(a['NORMAL'],axis=1),1,atol=.0001)
  v=a['POSITION']
  f=arr(p['indices']).reshape(-1,3)
  assert f.max()<len(v)
  x,y,z=v[f].transpose(1,0,2)
  assert (np.linalg.norm(np.cross(y-x,z-x),axis=1)>1.e-12).all()
  mesh.append((v,f,p['material']))
 allv=np.concatenate([v for v,_,_ in mesh])
 assert np.min(np.linalg.norm(allv,axis=1))<.065
 print(node['name'],sum(len(f) for _,f,_ in mesh),np.round(np.ptp(allv,axis=0)*1000).astype(int))
 if '--image' in sys.argv:
  scale=215/max(np.ptp(allv,axis=0))
  offset=np.array([150+300*(j%4),119+265*(j//4)])
  pivot=offset-((allv.max(0)+allv.min(0))[:2]*.5)*[scale,-scale]
  items=[]
  for v,f,m in mesh:
   xy=np.c_[v[:,0]+v[:,2]*.18,v[:,1]-v[:,2]*.16]*[scale,-scale]+pivot
   col=['#745334','#48281c','#4b5052','#b37b37','#aa783e','#6a6258','#267050','#e5d6b9'][m]
   items.extend(zip(v[f,2].mean(1).tolist(),xy[f].astype(int).reshape(-1,6).tolist(),[col]*len(f)))
  for _,tri,col in sorted(items):dr.polygon(tri,col)
  dr.text(offset+[-48,114],node['name'],'black')
  dr.ellipse([*(pivot-3),*(pivot+3)],'#ff2233')
if '--image' in sys.argv:im.save(here/'pivot.png')
