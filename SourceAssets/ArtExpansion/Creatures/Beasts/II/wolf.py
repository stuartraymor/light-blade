"""Hero Wolf Demon. Uses the Beasts loft system and Groom GLB utility functions."""
import numpy as np, json, struct, io, sys, random
from pathlib import Path
from PIL import Image
from math import pi, sin, cos
A=np.array
random.seed(719)
r=random.uniform
low='--low' in sys.argv
enhanced=True
parts={}
bones={}
def bone(name,parent,x,y,z):
    bones[name]=(parent,A([x,y,z],float))
    return name
skin=(89,85,91); muscle=(74,66,70); gum=(101,47,49); wet=(36,20,27); mane=(53,51,60)
ivory=(213,192,154); black=(26,21,25); tusk=(155,138,119)
def unit(v):return v/np.maximum(np.linalg.norm(v,axis=-1,keepdims=True),1e-10)
def loft(b,c,points,n=16,k=3,m='hide',noise=.025):
    # Hermite-interpolated cross sections and parallel-transport frames
    base=A([(*p,p[3]) if len(p)==4 else p for p in points])
    if low:n=max(4,n//2);k=max(1,k//2)
    a=np.linspace(0,len(points)-1,k*(len(points)-1)+1)
    i=np.minimum(a.astype(int),len(points)-2)
    t=(a-i)[:,None]
    a0,a1,a2,a3=base[np.maximum(0,i-1)],base[i],base[i+1],base[np.minimum(len(points)-1,i+2)]
    P=a1+.5*t*((a2-a0)+t*((2*a0-5*a1+4*a2-a3)+t*(3*(a1-a2)+a3-a0)))
    P[-k:,:3]=np.linspace(base[-2,:3],base[-1,:3],k+1)[1:]
    d=unit(np.gradient(P[:,:3],axis=0))
    x=A([1,0,0]) if abs(d[0,0])<.91 else A([0,0,1])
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


SOURCE=Path(__file__).resolve().parent.parent/'SK_WolfDemonBeast.glb'
OUT=SOURCE.with_name('SK_WolfDemonBeastII.glb')
def parse(path):
    with path.open('rb') as f:
        header=f.read(20)
        doc=json.loads(f.read(struct.unpack_from('<I',header,12)[0]))
        f.read(8)
        buf=bytearray(f.read())
    return doc,buf
D,B=parse(SOURCE)
def read(i,d=D,b=B):
    a=d['accessors'][i];v=d['bufferViews'][a['bufferView']]
    return np.frombuffer(b,dtype={5126:'f',5125:'I',5123:'H'}[a['componentType']],offset=v['byteOffset'],count=a['count']*dict(VEC2=2,VEC3=3,VEC4=4,SCALAR=1,MAT4=16)[a['type']]).reshape(a['count'],-1)
def geo(primitive):
    return [read(primitive['attributes'][k]) for k in ['POSITION','NORMAL','TEXCOORD_0','COLOR_0','JOINTS_0','WEIGHTS_0']]+[read(primitive['indices']).reshape(-1,3)]
def view(data):
    while len(B)%4:B.extend(b'\0')
    D['bufferViews'].append(dict(buffer=0,byteOffset=len(B),byteLength=len(data)))
    B.extend(data)
    return len(D['bufferViews'])-1
def add(a,component,shape):
    x=np.asarray(a,dtype={5123:'<u2',5125:'<u4',5126:'<f4'}[component])
    assert np.isfinite(x).all()
    d=dict(bufferView=view(x.tobytes()),count=len(x),type=shape,componentType=component)
    if shape=='VEC3':d.update(min=x.min(0).tolist(),max=x.max(0).tolist())
    D['accessors'].append(d)
    return len(D['accessors'])-1
def extend(material,items):
    attrs={}
    for i,(label,kind) in enumerate(zip(['POSITION','NORMAL','TEXCOORD_0','COLOR_0','JOINTS_0','WEIGHTS_0'],['VEC3','VEC3','VEC2','VEC3','VEC4','VEC4'])):
        v=np.concatenate([d[i] for d,f in items])
        if i==1:assert np.allclose(np.linalg.norm(v,axis=1),1,atol=.0001)
        if i==5:assert np.allclose(v.sum(1),1)
        attrs[label]=add(v,5123 if i==4 else 5126,kind)
    offsets=np.cumsum([0]+[len(d[0]) for d,f in items])
    f=np.concatenate([f+offsets[i] for i,(d,f) in enumerate(items)])
    assert f.max()<len(v)
    prims.append(dict(attributes=attrs,indices=add(f.ravel(),5125,'SCALAR'),material=material))

def save():
    while len(B)%4:B.extend(b'\0')
    D['buffers'][0]['byteLength']=len(B)
    D['nodes'][-1]['name']=OUT.stem
    D['meshes'][0]['name']=OUT.stem
    js=json.dumps(D).encode();js+=b' '*(-len(js)%4)
    with OUT.open('wb') as f:
        f.write(struct.pack('<4sIII4s',b'glTF',2,len(js)+len(B)+28,len(js),b'JSON'))
        f.write(js);f.write(struct.pack('<I4s',len(B),b'BIN\0'));f.write(B)
    print(OUT.name,len(B),sum(D['accessors'][p['indices']]['count']//3 for p in prims),'tris')

prims=D['meshes'][0]['primitives']
bones.update({D['nodes'][n]['name']:None for n in D['skins'][0]['joints']})
def idx(m):return next(i for i,d in enumerate(D['materials']) if d['name'].endswith('_'+m))
def mesh(m):return geo(next(p for p in prims if p['material']==idx(m)))
def islands(F):
    cuts=np.r_[0,np.where(F[1:].min(1)>np.maximum.accumulate(F.max(1))[:-1])[0]+1,len(F)]
    for a,b in zip(cuts,cuts[1:]):
        yield slice(F[a:b].min(),F[a:b].max()+1)
h='head';j='jaw'
def bite():
    # The connected tooth islands use a root-to-tip ordering in the Fen Howler source.
    P,N,U,C,J,W,F=mesh('bone')
    count=0
    for i in islands(F):
        v=P[i];x,y,z=v.mean(0)
        if J[i][0,0] not in [5,6] or y>2.16 or z<.903 or y<1.75:continue
        count+=1
        upper=J[i][0,0]==5
        b=h if upper else j
        sign=-1 if upper else 1
        root=v[0].copy()
        impact=v[-1]-root
        span=np.linalg.norm(impact)
        f=np.clip(((v-root)@impact)/(span**2),0,1)[:,None]
        thick=.035 if span>.089 else .018 if abs(x)>.084 else .014
        chipped=(upper and -.038<x<-.017 and z>1.18) or (not upper and x>.112 and z>1.077)
        shortened=.43 if chipped else r(.803,1.163)
        if not upper and span>.09:v[:,0]-=np.sign(x)*f[:,0]*.019
        v+=f*impact*(shortened-1)+f*f*[r(-.008,.01),0,r(-.007,.007)]
        if chipped:
            v[:]=root+(v-root)*(1+.44*f)
        if not upper and abs(x)>.098:
            v[:,1]+=.027
            root[1]+=.027
        C[i]*=np.array([1,.89,.78])*(.588+.56*f)
        direction=unit(impact)
        start=root-direction*(thick*.78)
        end=root+direction*(thick*1.07)
        stripe(b,(112,49,46),start,end,thick*1.29,1.073,'wet',14)
        # A torn scalloped rim around each tooth.
        border=[]
        for t in np.linspace(-.3,pi*2+.31,15):
            border.append((*(root+direction*thick*.576+[thick*1.054*cos(t),.002*sin(t*4),thick*sin(t)]),.0044))
        loft(b,(132,69,60),border,6,2,'wet')
    print(count,'individual sockets')
    P,N,U,C,J,W,F=mesh('wet')
    for i in islands(F):
        v=P[i];x,y,z=v.mean(0)
        if abs(x)<.017 and 2.02<y<2.07 and .932<z<.98:
            # Replace the forward-projecting throat highlight with a recessed cavity.
            v[:,2]=.873+(v[:,2]-.954)*.513
            C[i]*=.24
        if .145<abs(x)<.204 and 2.245<y<2.281 and z<1.01:
            v[:,2]-=.015;C[i]*=.47
    for s in [-1,1]:
        loft(h,(86,31,37),[(0,2.109,1.188,0),(.071*s,2.109,1.212,.022),(.117*s,2.11,1.179,.027),(.15*s,2.134,1.075,.024),(.173*s,2.108,.947,0)],16,5,'wet')
        loft(j,(107,42,43),[(0,1.896,1.156,0),(.069*s,1.896,1.162,.022),(.113*s,1.92,1.096,.03),(.154*s,1.959,.996,.027),(.163*s,2.01,.933,0)],16,5,'wet')
        # Skinning interpolates through the folded rear corner of the mouth.
        for i in range(10):
            z=.885+.014*i
            x=.137+.009*cos(i*.49)
            loft([h,h,j,j],(69+3*i,28+2*i,34),[(s*.143,2.183,z,0),(s*x,2.114,z,.026),(s*(x-.021),2.039,z-.037,.027),(s*(x-.017),1.967,z-.023,.019),(.102*s,1.925,z,0)],10,4,'wet')
        # Tongue lobes and marginal rugae
        loft(j,(119,51,53),[(0,2.034,.89,0),(.028*s,2.031,.984,.056,.032),(.031*s,1.969,1.078,.047,.022),(.021*s,1.939,1.134,.034,.022),(0,1.928,1.15,0)],18,5,'wet')
        for k in range(9):
            stripe(j,(151,69,71),(.007*s,1.99-.005*k,1.082+.006*k),(.06*s,1.973-.004*k,1.072+.006*k),.004,.871,'wet',8)
        for i in range(6):
            stripe(h,(78,34,35),(.012*s,2.106,1.037+.023*i),(.101*s,2.119,1.056+.023*i),.008,.656,'wet')
def pelt():
    P,N,U,C,J,W,F=mesh('hair')
    for i in islands(F):
        v=P[i];n=len(v)
        if n!=72:continue
        x,y,z=v[0]
        if y<2.034 or abs(x)>.52:continue
        ring=v.reshape(9,8,3)
        line=ring[:,:7].mean(1)
        delta=ring-line[:,None,:]
        ring[:]=line[:,None,:]+delta*np.linspace(.861,.316,9)[:,None,None]
        for k in range(4):
            t=r(.27,.81)
            start=ring[1,k].copy()
            end=ring[-1,k]+[r(-.043,.043),r(-.043,.043),r(-.051,.01)]
            stripe(list(bones)[J[i][0,0]],(r(32,57),r(28,42),r(35,49)),start,end,r(.002,.006),.491,'hair',5)
    for s in [-1,1]:
        for k in range(9):
            a=k/8
            loft(h,(75-k*2,62-k,62-k),[(.029*s,2.267+.041*a,1.143-.097*a,0),(.069*s,2.291+.028*a,1.163-.086*a,.009),(.111*s,2.257+.038*a,1.169-.085*a,.014),(.141*s,2.21+.023*a,1.142-.071*a,.011),(.115*s,2.176,1.119,0)],10,3)
        # Whisker rows and follicle beds.
        for k in range(34):
            z=r(1.104,1.211)
            x=s*(.148-.287*(z-1.121))
            y=r(2.144,2.212)
            shade=r(74,119)
            stripe(h,(32,25,26),(x*.89,y,z),(x*1.08,y+.003,z+.006),.005,.826,'hide',8)
            loft(h,(shade,shade*.93,shade*.83),[(x*.86,y,z,0),(x,y,z+.002,.0017),(x+s*.071,y+r(-.02,.02),z+.017,.001),(x+s*r(.099,.191),y+r(-.038,.041),z-r(.042,.124),0)],5,3,'hair')
        # Hock, chin and lower-jaw transition.
        for k in range(90):
            t=r(.001,.999);z=.94+.233*t
            x=s*(.158-.074*t);y=1.976-.127*t
            spur(j,(x*.82,y,z),(.058*s,r(-.091,-.032),r(-.127,-.039)),r(.003,.012),(r(36,64),r(34,51),r(39,52)),6,'hair')
def wounds():
    # Cast narrow tracks onto the original facial surface. Keep each scar under the same bone.
    P,N,U,C,J,W,F=mesh('hide')
    tri=P[F]
    sel=(J[F[:,0],0]==5)&(tri[:,:,1].min(1)>2.079)&(tri[:,:,2].min(1)>.713)
    p,q,u=tri[sel].transpose(1,0,2)
    a=q-p;b=u-p
    det=a[:,0]*b[:,1]-a[:,1]*b[:,0]
    det[abs(det)<1e-10]=np.nan
    for index,(start,end) in enumerate([((-.026,2.493),(-.138,2.277)),((-.051,2.468),(-.195,2.318)),((-.11,2.224),(-.209,2.151)),((.044,2.269),(.142,2.161))]):
        points=[]
        for t in np.linspace(0,1,45):
            x,y=A(start)*(1-t)+t*A(end)+[.0024*sin(t*27),.0017*cos(t*39)]
            k=((x-p[:,0])*b[:,1]-(y-p[:,1])*b[:,0])/det
            l=((y-p[:,1])*a[:,0]-(x-p[:,0])*a[:,1])/det
            ok=(k>=0)&(l>=0)&(k+l<=1)
            if not ok.any():continue
            z=(p[:,2]+a[:,2]*k+b[:,2]*l)[ok].max()
            points.append((x,y,z+.001,.0064*(sin(t*pi)**.67)*r(.76,1.26)))
        if len(points)<3:continue
        loft(h,(65,21,26),points,9,2,'hide')
        for sign in [-1,1]:
            loft(h,(131,71,63),[(x+sign*.92*w,y,z-.001,.44*w) for x,y,z,w in points],7,2,'hide')
def gesture():
    # Keep a two-sided shearing gap between the long upper canines and lower arch.
    for clip in D['animations']:
        for ch in clip['channels']:
            if ch['target']['node']==6 and ch['target']['path']=='rotation':
                a=read(clip['samplers'][ch['sampler']]['output'])
                x,y,z,w=a.copy().T
                c=cos(.066);s=sin(.066)
                a[:]=np.column_stack([c*x+s*w,c*y-s*z,c*z+s*y,c*w-s*x])
    for side in [-1,1]:
        # Chin profile and scarred lip margins.
        loft(j,(68,53,56),[(0,1.874,1.149,0),(.063*side,1.873,1.172,.039,.024),(.109*side,1.896,1.125,.027,.016),(.132*side,1.925,1.056,.022,.013),(.155*side,1.942,.99,0)],14,4)
        loft(h,(86,64,63),[(.173*side,2.207,1.023,0),(.152*side,2.184,1.099,.022),(.126*side,2.16,1.176,.023),(.086*side,2.143,1.208,.015),(.011*side,2.161,1.245,0)],16,5)
        # Dorsal finger scales and folded cuticle at each claw.
        for finger in range(5):
            link='digit_'+('l' if side<0 else 'r')+str(finger)
            v=mesh('bone')
            claw=v[0][v[4][:,0]==list(bones).index(link)]
            if not len(claw):continue
            a=claw[0];b=claw[-1]
            u=unit(b-a)
            q,v=unit(np.cross(u,[0,0,1.])),unit(np.cross(u,np.cross(u,[0,0,1.])))
            for k in range(3):
                pts=[]
                for t in np.linspace(-.22,2*pi+.33,18):
                    p=a-u*.014*k+(.036+.003*k)*(q*cos(t)+v*sin(t))
                    pts.append((*p,.009-.001*k))
                loft(link,[(59,41,40),(72,52,49),(68,60,58)][k],pts,8,2)
gesture()


bite();pelt();wounds()
for prim in prims:
    i=prim['attributes']['POSITION']
    D['accessors'][i].update(min=read(i).min(0).tolist(),max=read(i).max(0).tolist())
for mat in D['materials']+D['images']:mat['name']=mat['name'].replace('WolfDemonBeast','WolfDemonBeastII')
D['materials'][idx('wet')]['pbrMetallicRoughness']['roughnessFactor']=.642
for key,arr in parts.items():extend(idx(key),arr)
save()


