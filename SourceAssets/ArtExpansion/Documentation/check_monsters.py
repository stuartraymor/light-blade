"""Independent GLB checks for all monster revisions. Requires numpy. Run after monster_review.py."""
from pathlib import Path
from collections import Counter
import csv,hashlib,json,struct
import numpy as np
d=Path(__file__).resolve().parent
def parse(p):
 raw=p.read_bytes()
 magic,version,size,l,kind=struct.unpack('<4sIII4s',raw[:20])
 assert (magic,version,size,kind)==(b'glTF',2,len(raw),b'JSON'),p
 g=json.loads(raw[20:20+l]);start=28+l
 assert raw[start-4:start]==b'BIN\0' and len(raw)-start>=g['buffers'][0]['byteLength']
 for v in g['bufferViews']:assert v.get('byteOffset',0)+v['byteLength']<=len(raw)-start
 def acc(i):
  a=g['accessors'][i];v=g['bufferViews'][a['bufferView']]
  cols=dict(MAT4=16,VEC4=4,VEC3=3,VEC2=2,SCALAR=1)[a['type']]
  dtype=np.dtype({5126:'<f4',5125:'<u4',5123:'<u2',5121:'u1'}[a['componentType']])
  stride=v.get('byteStride',cols*dtype.itemsize)
  arr=np.ndarray((a['count'],cols),dtype,raw,start+v.get('byteOffset',0)+a.get('byteOffset',0),(stride,dtype.itemsize))
  assert np.isfinite(arr).all(),(p,i)
  return arr
 assert len(g['skins'])==1
 j=g['skins'][0]['joints']
 assert len(acc(g['skins'][0]['inverseBindMatrices']))==len(j)
 tris=verts=sections=0;minimum=1e10;maximum=-minimum
 for m in g['meshes']:
  for v in m['primitives']:
   atr={k:acc(i) for k,i in v['attributes'].items()}
   idx=acc(v['indices'])
   n=len(atr['POSITION'])
   assert len(idx)%3==0 and idx.max()<n and all(len(a)==n for a in atr.values()),p
   assert atr['JOINTS_0'].max()<len(j)
   w=atr['WEIGHTS_0']
   assert w.min()>=-1e-6 and abs(w.sum(axis=1)-1).max()<.0005,p
   minimum=min(minimum,atr['POSITION'][:,1].min())
   maximum=max(maximum,atr['POSITION'][:,1].max())
   tris+=len(idx)//3;verts+=n;sections+=1
 cliptime=0
 for a in g['animations']:
  ends=[]
  for c in a['channels']:
   i=a['samplers'][c['sampler']]
   t=acc(i['input'])[:,0];q=acc(i['output'])
   assert len(t)==len(q) and (np.diff(t)>0).all() and t[-1]>0
   if c['target']['path']=='rotation':assert np.max(abs((q*q).sum(1)-1))<.002,p
   ends.append(t[-1])
  cliptime+=max(ends)
 assert g['images'] and g['animations']
 return [verts,tris,sections,len(j),len(g['animations']),round(float(cliptime),3),round(float(minimum),4),round(float(maximum),4),len(g['images']),hashlib.sha256(raw).hexdigest()]
data=[]
for r in csv.DictReader((d/'Monsters.csv').open(encoding='utf-8-sig')):
 check=parse(d/r['GLB'])
 assert check[1]==int(r['Triangles'])
 data.append([r['Subject'],r['Version'],r['GLB'],*check])
assert len(data)==len({r[-1] for r in data})
with (d/'MonsterGeometry.csv').open('w',encoding='utf-8-sig',newline='') as f:
 w=csv.writer(f);w.writerow(['Subject','Version','Source','Vertices','Triangles','Sections','Joints','Clips','Total clip seconds','Bind lowest Y m','Bind highest Y m','Images','SHA256']);w.writerows(data)
print(Counter(r[1] for r in data))
