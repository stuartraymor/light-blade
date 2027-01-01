"""Regenerate the source and import inventory after UE import."""
from pathlib import Path
import csv,hashlib,json,struct
src=Path(__file__).resolve().parents[1]
ue=src.parents[1]/'Content/LightBlade/ArtExpansion'
with (src/'Documentation/Inventory.csv').open('w',newline='',encoding='utf-8-sig') as stream:
 w=csv.writer(stream)
 w.writerow(['Source','Node mesh','Triangles','Materials','Skin joints','Clip names','Embedded maps','UE packages in source folder','Source SHA256'])
 for f in sorted(src.rglob('*.glb')):
  raw=f.read_bytes()
  ident,ver,size,length,tag=struct.unpack('<4sIII4s',raw[:20])
  assert ident==b'glTF' and ver==2 and len(raw)==size and tag==b'JSON'
  g=json.loads(raw[20:20+length]);sha=hashlib.sha256(raw).hexdigest()
  for v in g['bufferViews']:assert v.get('byteOffset',0)+v['byteLength']<=g['buffers'][0]['byteLength']
  packages=list((ue/f.relative_to(src).with_suffix('')).rglob('*.uasset'))
  if 'Extras' in f.parts:packages=list((ue/'Animations'/f.stem).rglob('*.uasset'))
  if f.parent.name in ('Work','Actions'):packages=list((ue/'Animations'/f.parent.name/f.stem).rglob('*.uasset'))
  if not g.get('meshes'):w.writerow([f.relative_to(src).as_posix(),'Animation only',0,0,0,', '.join(a.get('name','unnamed') for a in g.get('animations',[])),0,len(packages),sha])
  for m in g.get('meshes',[]):
   n=0
   for p in m['primitives']:
    assert p.get('mode',4)==4
    count=g['accessors'][p['indices']]['count'];assert count%3==0
    n+=count//3
    assert len({g['accessors'][idx]['count'] for idx in p['attributes'].values()})==1
   w.writerow([f.relative_to(src).as_posix(),m.get('name',f.stem),n,len(m['primitives']),sum(len(s['joints']) for s in g.get('skins',[])),', '.join(a.get('name','unnamed') for a in g.get('animations',[])),len(g.get('images',[])),len(packages),sha])
  print(f.name,len(packages))

