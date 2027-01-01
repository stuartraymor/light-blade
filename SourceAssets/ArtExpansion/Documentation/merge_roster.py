"""Build a VI-only artist integration roster after audit.py and monster_review.py."""
import csv
from pathlib import Path
d=Path(__file__).resolve().parent
def read(name):
 with (d/name).open(encoding='utf-8-sig') as f:return list(csv.DictReader(f))
models=read('Monsters.csv')
packages=read('Unreal.csv')
active=[x for x in models if x['Version']=='Current']
assert len(active)==53 and all(x['Verified in UE']=='True' for x in active)
with (d/'CurrentMonsters.csv').open('w',encoding='utf-8-sig',newline='') as f:
 w=csv.writer(f)
 w.writerow(['Subject','Mesh','Skeleton','Physics assets','Triangle count','Animation count','Package folder','Source','Animation packages'])
 for x in active:
  assert x['GLB'].endswith('VI.glb')
  folder=x['UE mesh'].split('/SkeletalMeshes/')[0]+'/'
  group=[a for a in packages if a['Package'].startswith(folder)]
  mesh,=[a for a in group if a['Class']=='SkeletalMesh']
  anim=[a for a in group if a['Class']=='AnimSequence']
  assert len(anim)==int(x['Clips']) and all(a['Skeleton']==mesh['Skeleton'] for a in anim)
  assert mesh['Skeleton'].startswith(folder)
  phys=[a['Package'] for a in group if a['Class']=='PhysicsAsset']
  w.writerow([x['Subject'],mesh['Package'],mesh['Skeleton'],'|'.join(phys),x['Triangles'],len(anim),folder,x['GLB'],'|'.join(a['Package'] for a in anim)])
print('Verified 53 current mesh and animation skeleton assignments')
