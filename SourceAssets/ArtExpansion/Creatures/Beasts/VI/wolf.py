"""Hero Wolf Demon. Uses the Beasts loft system and Groom GLB utility functions."""
import numpy as np, json, struct, io, sys, random
from pathlib import Path
sys.path.append(str(Path(__file__).resolve().parents[1]/'IV'))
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


SOURCE=Path(__file__).resolve().parent.parent/'SK_WolfDemonBeastII.glb'
OUT=SOURCE.with_name('SK_WolfDemonBeastVI.glb')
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

from surface import union,rod,ell,nets,grid,mapped
h='head';j='jaw'
def sculpt():
    # Collide mandibular skin with the exposed base of each tooth socket.
    g=grid((-.245,1.69,.691),(.245,2.25,1.27),.0055)
    X,y,z=g;x=abs(X)
    d=rod(x,y,z,(.119,2.023,.874),(.089,1.845,1.142),.091,.053)
    d=union(d,ell(x,y,z,(0,1.82,1.142),(.125,.064,.074)),.033)
    d=union(d,rod(x,y,z,(.124,1.962,.97),(.076,1.859,1.16),.038,.036),.02)
    d=union(d,rod(x,y,z,(.137,1.967,.921),(.139,1.923,1.048),.059,.032),.022)
    d+=.0019*np.sin(z*131+x*23)*np.cos(y*93)
    p,n,f=nets(g,d)
    x,y,z=p.T
    lip=np.clip((y-1.848-.462*(1.135-z))*21,0,1)
    tint=.791+.13*np.sin(z*117+31*y)*np.cos(x*61+13*y)
    c=(np.array([.057,.043,.045])+np.array([.029,-.019,-.017])*lip[:,None])*tint[:,None]
    mapped(parts,'hide',p,n,f,c,np.stack([x*2+z,z+y],1),6)
    # Seat the legacy cylinders under the new surface.
    for m in prims:
        if m['material']!=idx('wet'):continue
        P,N,U,C,J,W,F=geo(m)
        q=(J[:,0]==6)&(P[:,2]>.904)&(abs(P[:,0])>.067)
        P[q,0]*=.875
        C[q]*=[.664,.541,.621]
        C[J[:,0]==5]*=[.826,.842,.951]
    for s in [-1,1]:
        # Recess the warm inner lid and carry tension toward the outer canthus.
        for k in range(3):
            loft(h,[(39,25,27),(68,48,49),(79,66,64)][k],[(.122*s,2.247+.005*k,1.068,0),(.151*s,2.256+.005*k,1.067-k*.004,.005),(.175*s,2.279+.009*k,1.05,.008),(.209*s,2.293+.011*k,1.018,.012),(.26*s,2.31,.939,0)],10,4)
        # Rebuild the pointed outer ear curve; these share the head pivot.
        loft(h,(50,45,49),[(s*.18,2.331,.691,0),(s*.251,2.399,.659,.116,.059),(s*.341,2.496,.615,.089,.047),(s*.413,2.576,.561,.061,.034),(s*.486,2.683,.49,0)],17,4)
        loft(h,(63,36,39),[(s*.205,2.341,.704,0),(s*.299,2.434,.686,.071,.031),(s*.371,2.523,.628,.056,.024),(s*.467,2.638,.543,0)],14,4)
        for v in [-1,1]:
            loft(h,(52,47,50),[(s*.173,2.323,.685,0),(s*(.246+.064*v),2.384-.051*v,.692,.023),(s*(.341+.055*v),2.489-.047*v,.647,.024),(s*(.415+.041*v),2.581-.028*v,.581,.017),(s*.488,2.691,.481,0)],12,4)
        # Swept keratin ridges, heavier at the temple and tapering above the ear.
        for k in range(3):
            steps=[]
            for t in np.linspace(0.,1.,33):
                width=(.060-.009*k)*(1-t)**.84*(1+.091*cos(48*t+.6*s))
                steps.append((s*(.114+.058*k+.102*t),2.277+.065*k+(.283-.034*k)*t,.996-.088*k-.183*t-.151*t*t,width))
            loft(h,(139-8*k,121-7*k,98-4*k),steps,16,2,'bone')
        for k in range(13):
            f=k/12
            loft(h,(128,117,111),[(s*.089,2.131+.026*f,1.157,0),(s*.141,2.107+.038*f,1.151,.00145),(s*.233,2.061+.092*f,1.121,.00112),(s*(.291+.072*sin(k*18)),1.992+.174*f,1.048,0)],6,3,'hair')
        # Shoulder and wrist spines with controlled sweep and unequal breakage.
        for k in range(5):
            side='fl_upper' if s<0 else 'fr_upper'
            q=A([s*(.521+.113*k),2.383-.047*k,.217-.037*k])
            spur(side,q,(s*.114,.207+.089*sin(k*2+s),-.187),.061,(142,120,92),13,bend=(0,-.28,.147))
        for k in range(3):
            side='fl_lower' if s<0 else 'fr_lower'
            q=A([s*(1.205+.051*k),1.761-.094*k,.137+.036*k])
            spur(side,q,(s*.159,.205-.022*k,-.117),.045,(146,128,101),12)
def comb():
    P,N,U,C,J,W,F=mesh('hair')
    rng=np.random.default_rng(692)
    cuts=np.r_[0,np.where(F[1:].min(1)>np.maximum.accumulate(F.max(1))[:-1])[0]+1,len(F)]
    for size,depth,rings in [(50,6,6),(96,9,7)]:
        starts=F[cuts[:-1][np.diff(cuts)==size],0]
        if not len(starts):continue
        ix=starts[:,None,None]+np.arange(depth*rings).reshape(1,depth,rings)
        src=P[ix]
        line=src[:,:,:-1].mean(2)
        delta=src-line[:,:,None,:]
        coef=np.linspace(.991,.396,depth)
        ax,ay,az=line[:,0].T
        bare=np.clip((2.12-ay)*7,0,1)*np.clip((az+.11)*4+abs(ax)*1.41,0,1)
        length=(1-.662*bare)[:,None,None,None]
        P[ix]=line[:,:1,None,:]+(line[:,:,None,:]-line[:,:1,None,:])*length+delta*coef[None,:,None,None]*(.48+.52*length)
        C[ix]*=.737
    # Sweep rooted ribbons from the hide across bare ridges and the lip of the mantle.
    P,N,U,C,J,W,F=mesh('hide')
    a,b,c=P[F].transpose(1,0,2)
    area=np.linalg.norm(np.cross(b-a,c-a),axis=1)
    x,y,z=a.T
    area*=(y>1.63)&(z<1.153)&(abs(x)<.933)&((z<.906)|(y>2.31))
    x,y,z=P.T
    marks=(np.exp(-((x+.36+.23*(y-1.8)+np.sin(52*y)*.009)/.016)**2)+np.exp(-((x+.296+.28*(y-1.8))/.012)**2))*np.clip((z-.19)*6,0,1)*np.clip((y-1.49)*6,0,1)*np.clip((2.11-y)*5,0,1)
    C[:]=np.clip(C*(1+.38*np.clip((2.19-y)*4,0,1)[:,None])+marks[:,None]*[.091,.016,.012],0,1)
    x,y,z=a.T
    area*=.085+.915*np.clip((y-1.926)*5,0,1)
    area*=1+2*np.clip((y-2.12)*4,0,1)
    M=23200
    idx0=F[rng.choice(len(F),M,p=area/area.sum())]
    weights=rng.dirichlet([1.,1.,1.],M)
    root=idx0[np.arange(M),weights.argmax(1)]
    p=(P[idx0]*weights[...,None]).sum(1)
    n=unit((N[idx0]*weights[...,None]).sum(1))
    x,y,z=p.T
    tangent=unit(np.stack([x*1.55,.52*np.tanh((y-2.287)*9)-.074,-np.clip(z+.413,.348,1)],1)+rng.normal(0,.149,p.shape))
    u=unit(np.cross(n,tangent))
    v=unit(np.cross(u,n))
    length=rng.uniform(.041,.123,(M,1))*(.81+.65*np.clip(1-z[:,None],0,1))
    length*=.28+.72*np.clip((y[:,None]-1.84)*4,0,1)
    width=rng.uniform(.0006,.0025,(M,1))
    tint=rng.uniform(.41,1.236,(M,1))*np.array([.044,.043,.053])
    # Torn bands of pale guard hair on the deltoids, shorter around the face.
    frost=np.clip((y-2.047)*4.3,0,1)*np.clip((abs(x)-.327)*3.31,0,1)
    tint*=1+frost[:,None]*rng.uniform(.19,1.25,(M,1))
    length*=1-.352*np.clip((z[:,None]-.689)*4,0,1)
    uv=rng.random((M,2))
    verts=[];uvs=[];norm=[];colors=[];tri=[]
    for i,(t,rad) in enumerate([(0,.55),(.31,1),(.673,.67),(1,.02)]):
        for side in [-1,1]:
            verts.append(p+length*(v*t+n*(.382*t+.09*t*t-.061))+side*u*width*rad)
            norm.append(unit(n+side*.24*u-.135*t*v))
            colors.append(tint*(.624+t*.97))
            uvs.append(uv+[.039*side,.432*t])
        if i:
            q=(i-1)*2
            tri.extend([(q,q+2,q+1),(q+1,q+2,q+3)])
    fi=(np.array(tri)[None,:,:]+8*np.arange(M)[:,None,None]).reshape(-1,3)
    data=[np.stack(z,1).reshape(-1,z[0].shape[1]) for z in [verts,norm,uvs,colors]]
    data.extend([np.repeat(z[root],8,0) for z in [J,W]])
    parts.setdefault('hair',[]).append((data,fi))
sculpt()
comb()
for p in prims:
    i=p['attributes']['POSITION']
    D['accessors'][i].update(min=read(i).min(0).tolist(),max=read(i).max(0).tolist())
for mat in D['materials']+D['images']:mat['name']=mat['name'].replace('WolfDemonBeastII','WolfDemonBeastVI')
for key,arr in parts.items():extend(idx(key),arr)
save()
