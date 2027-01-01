"""Revenant variants. Units metres, +Z muzzle. Run with Python, numpy and Pillow."""
import numpy as np, json, struct, io, sys, random
from pathlib import Path
from PIL import Image
from math import pi, sin, cos
A=np.array
random.seed(719)
r=random.uniform
low='--low' in sys.argv
defiant=False
winter=False
enhanced=False
model='SK_DiremawAlpha' if enhanced else 'SK_Diremaw'
parts={}
bones={}
def bone(name,parent,x,y,z):
    bones[name]=(parent,A([x,y,z],float))
    return name
root=bone('root',None,0,0,0)
hips=bone('hips',root,0,1.16,0)
sp=bone('spine',hips,0,1.40,.02)
ch=bone('chest',sp,0,1.78,.13)
nk=bone('neck',ch,0,2.22,.31)
h=bone('head',nk,0,2.24,.65)
jaw=bone('jaw',h,0,2.14,.84)
skin=(89,85,91); muscle=(74,66,70); gum=(101,47,49); wet=(36,20,27); mane=(53,51,60)
ivory=(213,192,154); black=(26,21,25); tusk=(155,138,119)
def unit(v):return v/np.maximum(np.linalg.norm(v,axis=-1,keepdims=True),1e-10)
def loft(b,c,points,n=16,k=3,m='hide',noise=.025):
    # Hermite-interpolated cross sections and parallel-transport frames
    base=A([(*p,p[3]) if len(p)==4 else p for p in points])
    if enhanced:
        if b==jaw:base[:,1]-=np.clip(base[:,2]-.91,0,.4)*.194
        if b=='chest' and c==muscle:base[:,2]-=.021
        if b==h and m=='glow':base[:,2]+=.006
        if m=='hair' and len(points)==5 and base[1,3]<.106:
            base[2,1]+=.028
            base[3,1]+=.039
            base[3,0]+=.025*sin(base[0,2]*42)
            base[2,4]*=.61
        if m=='bone' and abs(base[0,0])>1.13 and base[0,1]<1.333:
            base[:,2]+=.071*np.linspace(0,1,len(base))
            base[:,1]-=.053*np.sin(np.linspace(0,pi,len(base)))
    if low:n=max(4,n//2);k=max(1,k//2)
    a=np.linspace(0,len(points)-1,k*(len(points)-1)+1)
    i=np.minimum(a.astype(int),len(points)-2)
    t=(a-i)[:,None]
    a0,a1,a2,a3=base[np.maximum(0,i-1)],base[i],base[i+1],base[np.minimum(len(points)-1,i+2)]
    P=a1+.5*t*((a2-a0)+t*((2*a0-5*a1+4*a2-a3)+t*(3*(a1-a2)+a3-a0)))
    d=unit(np.gradient(P[:,:3],axis=0))
    x=A([1,0,0]) if abs(d[0,0])<.9 else A([0,0,1])
    U=[]
    for ax in d:
        x=unit(x-ax*np.dot(x,ax));U.append(x)
    V=np.cross(d,U)
    ang=np.linspace(0,2*pi,n+1)[None,:]
    s=np.linspace(0,1,len(d))[:,None]
    q=r(0,6)
    rip=1+noise*(np.sin(ang*5+s*4+q)+.6*np.sin(ang*9-s*3)+.35*np.cos(s*29+ang*3))
    if m=='bone':rip+=.046*np.sin(s*59+np.sin(ang*3))*(1-s)
    R=np.maximum(.00015,P[:,3:])
    R[[0,-1]]=.00008
    offs=(np.cos(ang)[:,:,None]*A(U)[:,None]*R[:,None,0:1]+np.sin(ang)[:,:,None]*V[:,None]*R[:,None,1:2])*rip[:,:,None]
    pos=P[:,None,:3]+offs
    normal=unit(np.cross(np.roll(offs[:,:-1],-1,1)-np.roll(offs[:,:-1],1,1),np.gradient(pos[:,:-1],axis=0)))
    normal=np.concatenate([normal,normal[:,0:1]],1)
    normal[0]=-d[0];normal[-1]=d[-1]
    length=np.linalg.norm(np.diff(P[:,:3],axis=0),axis=1).sum()
    u,v=np.broadcast_arrays(ang*r(.087,.18)+r(0,1),s*max(.26,length*1.7)+r(0,1))
    tint=(.86+.1*np.sin(ang*3+s*8)+.04*np.cos(ang*7-s*5))
    if m in ('bone','hair'):tint*=.52+.67*s**.6
    col=np.clip((A(c)/255)**2.2*tint[:,:,None],0,1)
    joints=np.zeros((*pos.shape[:2],4),np.uint16);weights=np.zeros_like(joints,dtype='f')
    if isinstance(b,str):b=[b]
    for j,z in enumerate(b):
        w=np.maximum(0,1-abs(s*(len(b)-1)-j))
        joints[:,:,j%2]+=np.uint16(w>0)*list(bones).index(z)
        weights[:,:,j%2]+=np.maximum(0,1-abs(s*(len(b)-1)-j))
    I=np.arange(pos.shape[0]*(n+1)).reshape(-1,n+1)[:-1,:-1].reshape(-1,1)
    F=(I+A([[0,1,n+1,1,n+2,n+1]])).reshape(-1,3)
    parts.setdefault(m,[]).append(([z.reshape(-1,z.shape[-1]) for z in [pos,normal,np.stack([u,v],2),col,joints,weights]],F))
def stripe(b,c,p,q,w,f=1,m='hide',n=12):
    p,q=A(p),A(q)
    loft(b,c,[(*(p+(q-p)*x),w*y,w*f*y) for x,y in [(0,0),(.16,.73),(.45,1),(.79,.75),(1,0)]],n,2,m)
def spur(b,p,v,w,c=tusk,n=12,m='bone',bend=(0,0,-.22)):
    p,v=A(p),A(v)
    loft(b,c,[(*(p+v*t+A(bend)*(np.linalg.norm(v)*t*(1-t)*-2)),w*a) for t,a in [(0,0),(.15,1),(.33,.81),(.68,.44),(1,0)]],n,2,m,.04)

sys.path.insert(0,str(Path(__file__).resolve().parent.parent/'Revenants'))
from sculpt import roster,finish
role=sys.argv[1]
kin,scale,light=roster[role]
random.seed(sum(map(ord,role)))
if kin:
    from revenants import necropolis
    parts.clear()
    necropolis(kin,bones,bone,loft,stripe,spur,r,cos,sin,low)
    if kin=='Blackthorn':
        from armor import harness
        harness(loft,stripe,spur)
    model='SK_'+kin
if not kin: raise ValueError('Supply Hart, Blackthorn, Griever, Vesper or Shroud')
from foundation import revise
revise(kin,parts,bones,loft,stripe,spur,r)
finish(role,kin,parts,bones,bone,loft,stripe,spur,r,scale)
from second import revise_mesh
light=revise_mesh(role,parts,bones,bone,loft,stripe,spur,r,A(scale),light)
from cranial import carve
if role in ('ChainedPaleGhoul','GraveyardRevenant','SpinebackCorpseCrawler','HoodedScytheRevenant'):
    carve(role,parts,bones,bone,loft,stripe,spur,r,A(scale))
from resolve import polish
polish(role,kin,parts,bones,loft,stripe,spur,r,A(scale))
model='SK_'+role+'HauntIV'
animal=None
nodes=[];views=[];acc=[];buf=bytearray();mats=[];prims=[];images=[];textures=[]
def view(data):
    views.append(dict(buffer=0,byteOffset=len(buf),byteLength=len(data)))
    buf.extend(data);buf.extend(bytes(-len(buf)%4))
    return len(views)-1
def write(x,typ='f',bounds=False):
    x=A(x,dtype=typ)
    assert np.isfinite(x).all()
    acc.append(dict(bufferView=view(x.tobytes()),count=len(x),componentType={'f':5126,'I':5125,'H':5123}[typ],type={1:'SCALAR',2:'VEC2',3:'VEC3',4:'VEC4',16:'MAT4'}[x.size//len(x)]))
    if bounds:acc[-1].update(min=x.min(0).tolist(),max=x.max(0).tolist())
    return len(acc)-1
ibm=[]
for name,(parent,p) in bones.items():
    node=dict(name=name+'IV',translation=(p-bones[parent][1] if parent else p).tolist())
    if parent:nodes[list(bones).index(parent)].setdefault('children',[]).append(len(nodes))
    nodes.append(node)
    M=np.eye(4);M[3,:3]=-p;ibm.append(M.flatten())
N=1024
rng=np.random.default_rng(241+sum(map(ord,role)))
def noise(x,y):
    return np.asarray(Image.fromarray(rng.standard_normal((y,x)).astype('f')).resize((N,N),Image.Resampling.BICUBIC))
def texture(data,name):
    out=io.BytesIO()
    Image.fromarray(np.clip(data,0,255).astype('uint8')).save(out,'PNG',compress_level=2)
    images.append(dict(name='T_'+model[3:]+'_'+name,bufferView=view(out.getvalue()),mimeType='image/png'))
    textures.append(dict(source=len(images)-1))
    return dict(index=len(images)-1)
field=sum(noise(i,i)*f for i,f in [(12,.24),(47,.22),(154,.26),(362,.26),(795,.18)])
field-=np.exp(-abs(noise(56,56)+field*.24)*12)*.63
field+=noise(N,N)*.13
if True:
    field+=noise(N//2,45)*.18+noise(843,143)*.134
    # periodic boundary blend
    border=N//64
    for axis in range(2):
        for i in range(border):
            mix=.5*(1-i/border)**2
            dif=(field[i]-field[-i-1])*mix
            field[i]-=dif
            field[-i-1]+=dif
        field=field.T
albedo=texture(np.repeat((222+field*39)[:,:,None],3,2),'Hide')
dy,dx=np.gradient(field)
norm=texture(unit(np.stack([-dx,-dy,np.ones_like(dx)*.69],2))*127+128,'Normal')
orm=texture(np.stack([235+field*26,198+field*52,np.zeros_like(field)],2),'ORM')
if winter:coat,fibres=rime.textures(noise,texture,unit,N)
for m,sections in parts.items():
    attrs,faces=zip(*sections)
    val=[np.concatenate(x) for x in zip(*attrs)]
    assert np.allclose(val[-1].sum(axis=1),1)
    indices=np.concatenate([z+off for z,off in zip(faces,np.cumsum([0]+[len(q[0]) for q in attrs]))]).flatten()
    attr={name:write(x,'H' if j==4 else 'f',j==0) for j,(name,x) in enumerate(zip(['POSITION','NORMAL','TEXCOORD_0','COLOR_0','JOINTS_0','WEIGHTS_0'],val))}
    prims.append(dict(attributes=attr,indices=write(indices,'H' if indices.max()<65536 else 'I'),material=len(mats)))
    pbr=dict(metallicFactor=.88 if m=="steel" else 0,roughnessFactor=dict(hide=.75,hair=1,steel=.44,wet=.26,bone=.59,glow=.14)[m])
    mat=dict(name='M_'+model[3:]+'_'+m,pbrMetallicRoughness=pbr)
    if m=='glow':mat.update(emissiveFactor=light)
    else:
        pbr.update(baseColorTexture=albedo,metallicRoughnessTexture=orm)
        if m=="steel":pbr.pop("metallicRoughnessTexture")
        mat.update(normalTexture=dict(**norm,scale=.59),occlusionTexture=orm)
    if winter and m=="hair":
        pbr.update(baseColorTexture=coat)
        mat.update(normalTexture=dict(**fibres,scale=.85))
    mats.append(mat)
    print(m,len(indices)//3)
nodes.append(dict(mesh=0,name=model,skin=0))
doc=dict(asset=dict(version='2.0'),scene=0,scenes=[dict(nodes=[0,len(bones)])],nodes=nodes,meshes=[dict(name=model,primitives=prims)],skins=[dict(skeleton=0,joints=list(range(len(bones))),inverseBindMatrices=write(ibm))],materials=mats,textures=textures,images=images,accessors=acc,bufferViews=views,buffers=[dict(byteLength=len(buf))])
if enhanced or kin:
    from motion import motion
    doc['animations']=([snarl(bones,write)] if defiant else [])+motion(bones,write)
    for clip in doc['animations']: clip['name']=clip['name'].replace('Diremaw',role+'HauntIV')
    doc['buffers'][0]['byteLength']=len(buf)
js=json.dumps(doc).encode();js+=b' '*(-len(js)%4)
path=Path(__file__).with_name(model+('_Low' if low else '')+'.glb')
path.write_bytes(struct.pack('<4sIII4s',b'glTF',2,len(js)+len(buf)+28,len(js),b'JSON')+js+struct.pack('<I4s',len(buf),b'BIN\0')+buf)

