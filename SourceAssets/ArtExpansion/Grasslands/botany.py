"""Deterministic, metre-scale highland kit. Run with numpy, Pillow, trimesh."""
from pathlib import Path
import numpy as np, random as R, json,struct,io
from math import *
from PIL import Image
import trimesh
base=Path(__file__).resolve().parent
R.seed(287)
U=R.uniform
V=lambda *p: np.array(p,float)
def dir2(a):return V(cos(a),sin(a),0)
Z=V(0,0,1)
doc=dict(asset=dict(version='2.0',generator='Light Blade | Sunfield'),scene=0,scenes=[dict(nodes=[])],nodes=[],meshes=[],buffers=[],bufferViews=[],accessors=[],materials=[],textures=[],images=[])
blob=bytearray()
def view(b):
 i=len(doc['bufferViews']);doc['bufferViews'].append(dict(buffer=0,byteOffset=len(blob),byteLength=len(b)))
 blob.extend(b);blob.extend(bytes(-len(blob)%4));return i
def acc(a,d='f'):
 a=np.asarray(a,dtype=d);n=a.shape[1] if a.ndim==2 else 1
 b=dict(bufferView=view(a.tobytes()),componentType=5126 if d=='f' else 5125,type=['','SCALAR','VEC2','VEC3','VEC4'][n],count=len(a))
 if n==3:b.update(min=a.min(0).tolist(),max=a.max(0).tolist())
 doc['accessors'].append(b);return len(doc['accessors'])-1
def texture(name,im):
 b=io.BytesIO();im.save(b,'PNG');i=len(doc['images'])
 doc['images'].append(dict(name=name,bufferView=view(b.getvalue()),mimeType='image/png'));doc['textures'].append(dict(source=i));return dict(index=i)
def material(name,src=None):
 p=dict(metallicFactor=0,roughnessFactor=.79)
 m=dict(name=name,doubleSided=True,pbrMetallicRoughness=p)
 if src:
  def read(k):return Image.open(base.parents[1]/'tex'/(src+'_'+k+'.jpg')).convert('RGB')
  p.update(baseColorTexture=texture(name+'_D',read('diff')),metallicRoughnessTexture=texture(name+'_ORM',read('arm')),roughnessFactor=1)
  m.update(normalTexture=texture(name+'_N',read('nor_gl')),occlusionTexture=p['metallicRoughnessTexture'])
 doc['materials'].append(m)
P=[];C=[];F=[];T=[]
def vertex(p,c,uv,w=0):
 P.append(p);C.append([*c,w]);T.append(uv)
def finish(name,mat=0):
 xyz=np.array(P)[:,[0,2,1]]*[1,1,-1]
 mesh=trimesh.Trimesh(xyz,F,process=False)
 # Accumulate angle-weighted normals without a sparse-matrix dependency.
 index=np.arange(len(xyz))
 if mat==1:
  # Recalculate smooth normals across UV projection islands without welding UVs.
  compact,index=np.unique(xyz,axis=0,return_inverse=True)
  index=index.ravel()
 summed=np.zeros_like(xyz)
 ff=index[np.asarray(F)]
 for j in range(3):
  np.add.at(summed,ff[:,j],mesh.face_normals*mesh.face_angles[:,j,None])
 normal=summed[index]
 normal/=np.maximum(np.linalg.norm(normal,axis=1)[:,None],1e-14)
 if mat in (2,3):
  # The trail repeats every eight metres. Share endpoint shading.
  seam=normal[:65]+normal[-65:]
  normal[:65]=normal[-65:]=seam/np.linalg.norm(seam,axis=1)[:,None]
 if mat==0:
  normal[:,1]=np.abs(normal[:,1])*.65+.55
  normal/=np.linalg.norm(normal,axis=1)[:,None]
  # Two-sided bent foliage has a preferred sun-facing side.
  ff=np.asarray(F)
  tri=xyz[ff]
  geometric=np.cross(tri[:,1]-tri[:,0],tri[:,2]-tri[:,0])
  flip=(geometric*normal[ff].mean(axis=1)).sum(axis=1)<0
  ff[flip]=ff[flip,::-1]
  F[:]=ff.tolist()
 attrs=dict(POSITION=acc(xyz),NORMAL=acc(normal),TEXCOORD_0=acc(T),COLOR_0=acc(np.clip(C,0,1)))
 i=len(doc['nodes']);doc['scenes'][0]['nodes'].append(i);doc['nodes'].append(dict(name=name,mesh=i))
 doc['meshes'].append(dict(name=name,primitives=[dict(attributes=attrs,indices=acc(np.ravel(F),'I'),material=mat)]))
 print(name,len(F))
 P.clear();C.clear();F.clear();T.clear()
def strip(path,width,a,c,w=1,twist=.55):
 for i,p in enumerate(path):
  t=i/(len(path)-1);b=len(P);v=dir2(a+t*twist)*width[i]/2
  if i==len(path)-1 and width[i]<=.00031:
   # Single centered terminal point avoids a second, nearly collapsed triangle.
   vertex(p,c*(.47+.64*t)*.92,[.5,t],w*min(1,max(0,p[2]*1.55))**2)
   F.append((b-2,b-1,b))
   continue
  for sign in (-1,1):
   vertex(p+v*sign,c*(.47+.64*t)*(.92+.08*sign),[(sign+1)/2,t],w*min(1,max(0,p[2]*1.55))**2)
  if i:F.extend([(b-2,b-1,b+1),(b-2,b+1,b)])
def blade(p,a,h,r,c,lean,n=5):
 d=dir2(a);wind=V(.35,.08,0);s=U(.12,.86)
 def bend(t):return p+h*(Z*(t-s*.6*t**3)+d*(.09*t+s*t*t)+wind*t*t*lean)
 ts=np.linspace(0,1,n)
 strip([bend(t) for t in ts],[r*(1-t**2.2)*(.65+.6*sin(pi*t))+.00012 for t in ts],a+1.57,c,1,U(-1.4,1.4))
def seed(p,h,a,lod):
 d=dir2(a);b=V(.23,.045,0)+d*.16;c=V(.62,.39,.125)*U(.74,1.28)
 fn=lambda t:p+h*(Z*(t-.11*t**4)+b*t*t)
 strip([fn(t) for t in (0,.45,.78,1)],[.005,.004,.003,.001],a,c)
 for j in range(3 if lod else 11):
  t=.78+.21*j/(3 if lod else 11);q=fn(t);s=dir2(a+j*2.4);v=(s*.015+Z*.034+b*.032)*h
  strip([q,q+v*.48,q+v,q+v*1.6],[.002,.012 if lod else .008,.003,.0002],a+j,c*U(.82,1.4))
def save(name):
 doc['buffers']=[dict(byteLength=len(blob))]
 s=json.dumps(doc,separators=(',',':')).encode();s+=b' '*(-len(s)%4)
 (base/name).write_bytes(struct.pack('<4sIII4s',b'glTF',2,28+len(s)+len(blob),len(s),b'JSON')+s+struct.pack('<I4s',len(blob),b'BIN')+blob)
