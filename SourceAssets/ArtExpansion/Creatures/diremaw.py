"""Diremaw original biped. Units metres, +Z muzzle. Run with Python, numpy and Pillow."""
import numpy as np, json, struct, io, sys, random
from pathlib import Path
from PIL import Image
from math import pi, sin, cos
A=np.array
random.seed(719)
r=random.uniform
low='--low' in sys.argv
defiant='--defiant' in sys.argv
winter='--rime' in sys.argv or defiant
enhanced='--alpha' in sys.argv or winter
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
loft([hips,sp,ch,ch],muscle,[(0,.99,0,0),(0,1.16,0,.34,.23),(0,1.43,.02,.298,.236),(0,1.76,.13,.43,.31),(0,2.03,.21,.605,.38),(0,2.28,.19,.59,.336),(0,2.49,.12,.32,.27),(0,2.58,.15,0)],36,5)
loft([ch,nk,h],mane,[(0,2.18,-.22,0),(0,2.35,.06,.48,.37),(0,2.37,.35,.43,.42),(0,2.3,.65,.32,.32),(0,2.25,.85,0)],28,4,'hair')
# sagittal ridge
for j in range(7):
    z=.81-.175*j
    spur(h if j<2 else nk if j<4 else ch,(0,2.46+.218*sin(j*.57),z),(r(-.048,.048),.23+.136*sin(j*.55),-.122-j*.031),.055+.009*j,ivory,18)
tail=[]
for i in range(5):tail.append(bone('tail_'+str(i),hips if not i else tail[-1],.125*i,1.19+.075*i,-.14-.31*i))
loft(tail,mane,[(0,1.2,0,0),(0,1.15,-.27,.105),(.19,1.16,-.65,.113),(.32,1.41,-.92,.145),(.52,1.63,-1.37,.123),(.74,1.39,-1.73,0)],16,3,'hair')

# skull, nasal plane, open mandible and pharynx
loft(h,skin,[(0,2.28,.47,0),(0,2.27,.69,.294,.31),(0,2.235,.854,.265,.252),(0,2.21,1.02,.173,.139),(0,2.179,1.205,.147,.098),(0,2.162,1.257,0)],32,4)
loft(jaw,muscle,[(0,2.17,.769,0),(0,2.025,.92,.19,.12),(0,1.91,1.056,.129,.074),(0,1.89,1.17,.107,.06),(0,1.89,1.214,0)],24,4)
stripe(h,black,(0,1.91,.955),(0,2.197,.96),.146,.61,'wet')
stripe(jaw,gum,(0,2.047,.966),(0,1.937,1.161),.091,.48,'wet')
stripe(h,black,(0,2.142,1.235),(0,2.265,1.205),.108,.64,'wet',24)
for i in range(-3,4):
    x=i*.025
    for b,y,z,e in [(h,2.113,1.222,-1),(jaw,1.927,1.17,1)]:
        spur(b,(x,y,z-.22*abs(x)),(0,e*r(.053,.077),.009),.015,ivory,9)
for s,name in [(-1,'l'),(1,'r')]:
    stripe(h,(65,51,52),(.039*s,2.19,1.29),(.09*s,2.237,1.24),.024,.47,'wet')
    stripe(h,black,(.144*s,2.231,1.006),(.218*s,2.302,.946),.054,1,'wet',18)
    stripe(h,(255,211,120),(.151*s,2.248,1.051),(.194*s,2.28,1.018),.018,.93,'glow',16)
    stripe(h,skin,(.049*s,2.258,1.074),(.278*s,2.422,.79),.083,.85,'hide',20)
    stripe(h,skin,(.103*s,2.171,1.056),(.32*s,2.21,.789),.057)
    for j in range(0 if enhanced and s>0 else 3):
        stripe(h,skin,(-.101,2.258+j*.02,1.171-j*.041),(.101,2.258+j*.02,1.171-j*.041),.021)
    stripe(h,mane,(.166*s,2.278,.698),(.471*s,2.577,.491),.126,.55,'hair')
    stripe(h,(79,48,50),(.234*s,2.338,.736),(.437*s,2.541,.558),.077,.41)
    for b,y,z,e in [(h,2.111,1.193,-1),(jaw,1.92,1.14,1)]:
        stripe(b,gum,(.07*s,y,z+.026),(.152*s,y+.05,.939),.036,.78,'wet')
        spur(b,(.099*s,y,z),(.018*s,e*(.156 if e<0 else .113),-.026 if e<0 else .06),.034,ivory,18,bend=(0,0,e*.29))
        for j in range(5):
            spur(b,((.116+.007*j)*s,y+.012*j,z-.042*(j+1)),(.009*s,e*r(.047,.075),-.011),.019,ivory)
    # flowing cheek locks and layered mantle
    for j in range(46 if not low else 18):
        a=r(-1.34,1.55)
        spur(h,(s*.224*cos(a),2.249+.217*sin(a),r(.735,.878)),(s*r(.057,.198),.178*sin(a)-.082,-r(.13,.29)),r(.026,.069),mane,7,'hair')
    for j in range(132 if not low else 32):
        a=r(-.26,1.56);z=r(-.108,.685)
        spur(nk if z>.28 else ch,(s*(.426-.21*z)*cos(a),2.355+.338*sin(a),z),(s*r(.05,.186),r(.038,.19)*sin(a),-r(.19,.445)),r(.037,.093),mane,7,'hair')
    # serratus, pectorals
    stripe(ch,muscle,(.005*s,1.848,.442),(.647*s,2.219,.314),.226,.72,'hide',24)
    for j in range(3):
        y=1.28+j*.143
        stripe(sp,muscle,(.013*s,y,.193+j*.087),(.286*s,y+.095,.103+j*.071),.094)
        stripe(ch,muscle,(.213*s,y+.125,.232+j*.073),((.391 if enhanced else .461)*s,y+.384,.051+j*.016),.084)
    a=bone('f'+name+'_upper',ch,s*.616,2.236,.141)
    b=bone('f'+name+'_lower',a,s*1.112,1.973,-.008)
    f=bone('f'+name+'_foot',b,s*1.369,1.466,.343)
    loft([a,a,b,b,f],skin,[(.39*s,2.22,.171,0),(.666*s,2.22,.144,.285),(.878*s,2.096,.08,.206),(1.072*s,1.979,.018,.161),(1.192*s,1.847,.04,.192),(1.314*s,1.616,.25,.133),(1.373*s,1.44,.377,.098),(1.401*s,1.33,.442,0)],22,4)
    stripe(a,muscle,(.665*s,2.225,.237),(1.116*s,1.931,.072),.156)
    stripe(b,muscle,(1.09*s,2.024,.086),(1.381*s,1.434,.449),.129)
    for j in range(4):
        spur(a,((.49+j*.1)*s,2.396-j*.025,.165),(.087*s,.243-j*.038,-.097),.081)
        spur(b,((1.195+j*.059)*s,1.94-j*.101,.026+j*.073),(.066*s,.194-j*.018,-.176),.058)
    stripe(f,skin,(1.348*s,1.54,.303),(1.42*s,1.204,.534),.168,.69)
    for j in range(-2,3):
        x=s*(1.41+j*.073);y=1.287+.046*abs(j)
        finger=bone('digit_'+name+str(j+2),f,x,y,.474)
        end=(x+j*.047*s,y-.206,.569+.047*j*j)
        loft(finger,skin,[(x,y+.107,.412,0),(x,y,.486,.048),(x+j*.03*s,y-.124,.549+.026*j*j,.046),(*end,.04),(end[0],end[1]-.036,end[2],0)],10,2)
        spur(finger,end,(-.034*s,-.12,.112),.039,tusk,bend=(0,.288,.21))
    thigh=bone('b'+name+'_upper',hips,.215*s,1.198,0)
    shin=bone('b'+name+'_lower',thigh,.58*s,.67,.365)
    foot=bone('b'+name+'_foot',shin,.653*s,.346,-.093)
    loft([thigh,thigh,shin,shin,foot,foot],skin,[(s*.134,1.32,-.133,0),(s*.29,1.119,.038,.245),(s*.458,.857,.218,.22),(s*.576,.687,.36,.163),(s*.621,.546,.161,.152),(s*.651,.359,-.088,.098),(s*.696,.141,.106,.114),(s*.72,.096,.237,0)],22,4)
    stripe(thigh,muscle,(s*.218,1.217,.129),(s*.581,.689,.451),.181)
    stripe(shin,muscle,(s*.608,.722,.292),(s*.659,.338,-.152),.144)
    stripe(foot,muscle,(s*.681,.174,-.064),(s*.723,.081,.359),.167,.53)
    for j in range(-1,2):
        x=(.72+j*.109)*s;z=.364-.042*abs(j)
        stripe(foot,skin,(x,.105,.136),(x,.082,z+.032),.077)
        spur(foot,(x,.101,z-.044),(j*.035*s,-.098,.164),.042,tusk,bend=(0,-.231,0))


if enhanced:
    from augment import alpha
    alpha(bones,loft,stripe,spur,r,cos,sin,low)
kin=next((k for k in ('Hart','Griever','Vesper','Shroud','Blackthorn') if k in sys.argv),None)
if kin:
    from revenants import necropolis
    parts.clear()
    necropolis(kin,bones,bone,loft,stripe,spur,r,cos,sin,low)
    if kin=='Blackthorn':
        from armor import harness
        harness(loft,stripe,spur)
    model='SK_'+kin
animal=next((k for k in ('Brood','Whelp','Carrion') if k in sys.argv),None)
if animal:
    from pack import pack
    parts.clear()
    pack(animal,bones,bone,loft,stripe,spur,r,low)
    model='SK_'+animal
if winter:
    if kin or animal: raise ValueError('Rime is an independent wolf form')
    import rime
    model='SK_DiremawRime'
    rime.winter(parts,bones,loft,stripe,r,low)
if defiant:
    from defiance import anatomy,snarl
    model='SK_DiremawDefiant'
    anatomy(parts,bones,loft,stripe,spur,r,low)
wild='--wild' in sys.argv
if wild:
    sys.path.insert(0,str(Path(__file__).resolve().parent/'Wild'))
    from pelt import sculpt
    model=sculpt(parts,bones,loft,stripe,spur,'Wolf',low)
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
    node=dict(name=name,translation=(p-bones[parent][1] if parent else p).tolist())
    if parent:nodes[list(bones).index(parent)].setdefault('children',[]).append(len(nodes))
    nodes.append(node)
    M=np.eye(4);M[3,:3]=-p;ibm.append(M.flatten())
N=1024 if (kin or animal) and not low else 512 if low else (4096 if "--4k" in sys.argv else 2048)
rng=np.random.default_rng(241)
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
if enhanced:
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
albedo=texture(np.repeat((209+field*51)[:,:,None],3,2),'Hide')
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
    prims.append(dict(attributes=attr,indices=write(indices,'I'),material=len(mats)))
    pbr=dict(metallicFactor=.88 if m=="steel" else 0,roughnessFactor=dict(hide=.75,hair=1,steel=.44,wet=.26,bone=.59,glow=.14)[m])
    mat=dict(name='M_'+model[3:]+'_'+m,pbrMetallicRoughness=pbr)
    if m=='glow':mat.update(emissiveFactor=[1,.65,.22])
    else:
        pbr.update(baseColorTexture=albedo,metallicRoughnessTexture=orm)
        if m=="steel":pbr.pop("metallicRoughnessTexture")
        mat.update(normalTexture=dict(**norm,scale=.59),occlusionTexture=orm)
    if winter and m=="hair":
        pbr.update(baseColorTexture=coat)
        mat.update(normalTexture=dict(**fibres,scale=.85))
    if wild:
        if m=='glow':
            mat.pop('emissiveFactor',None)
            pbr.update(roughnessFactor=.27)
        if m=='wet':pbr.update(roughnessFactor=.47)
        if m=='bone':pbr.update(roughnessFactor=.89)
    mats.append(mat)
    print(m,len(indices)//3)
nodes.append(dict(mesh=0,name=model,skin=0))
doc=dict(asset=dict(version='2.0'),scene=0,scenes=[dict(nodes=[0,len(bones)])],nodes=nodes,meshes=[dict(name=model,primitives=prims)],skins=[dict(skeleton=0,joints=list(range(len(bones))),inverseBindMatrices=write(ibm))],materials=mats,textures=textures,images=images,accessors=acc,bufferViews=views,buffers=[dict(byteLength=len(buf))])
if enhanced or kin:
    from wolf_motion import motion
    doc['animations']=([snarl(bones,write)] if defiant else [])+motion(bones,write)
    doc['buffers'][0]['byteLength']=len(buf)
if animal:
    from pack import gait
    doc['animations']=gait(animal,bones,write)
    doc['buffers'][0]['byteLength']=len(buf)
js=json.dumps(doc).encode();js+=b' '*(-len(js)%4)
path=Path(__file__).with_name(model+('_Low' if low else '')+'.glb')
if wild:path=Path(__file__).resolve().parent/'Wild'/path.name
path.write_bytes(struct.pack('<4sIII4s',b'glTF',2,len(js)+len(buf)+28,len(js),b'JSON')+js+struct.pack('<I4s',len(buf),b'BIN\0')+buf)
