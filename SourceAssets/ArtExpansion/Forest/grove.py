"""Whisperfang. Author in right-handed Y-up metres. Requires NumPy and Pillow."""
import sys
FAR="--far" in sys.argv
import random,math,json,struct,io
from math import sin,cos,pi,tau
import numpy as np
from pathlib import Path
from PIL import Image, ImageDraw
HERE=Path(__file__).resolve().parent
TEX=HERE.parents[1]/'tex'
R=random.Random(722)
u=R.uniform
Y=np.array([0.,1.,0.])
def d(a):return np.array([cos(a),0,sin(a)])
def norm(v):return v/np.maximum(np.linalg.norm(v,axis=-1,keepdims=True),1e-10)

def spray(fir):
    # Branch and leaf atlas. Four alternate arrangements per species.
    size=2048
    im=Image.new('RGBA',(size,size),(64,78,32,0))
    draw=ImageDraw.Draw(im)
    for cell in range(4):
        p=np.array([512+1024*(cell%2),1000+1024*(cell//2)])
        v=np.array([u(-80,80),-817])
        draw.line([tuple(p),tuple(p+v)],(74,56,39),14)
        for i in range(19 if fir else 14):
            t=.05+i/(22 if fir else 16)
            sign=(-1)**i
            q=p+v*t
            b=np.array([sign*u(260,380)*(1-.8*t**2),-u(90,235)*(1-.42*t)])
            draw.line([tuple(q),tuple(q+b)],(76,63,43),7)
            for j in range(78 if fir else 21):
                s=j/(78 if fir else 21)
                o=q+b*s
                a=math.atan2(b[1],b[0])+(-1)**j*u(.42,1.47)
                axis=np.array([cos(a),sin(a)])
                across=np.array([-axis[1],axis[0]])
                L=u(45,97) if fir else u(77,155)
                w=u(2,5) if fir else L*u(.17,.33)
                lum=u(.56,1.3)*(.85+.2*s)
                rgb=np.array([69,92,62] if fir else [87,103,39])*lum
                if fir:draw.line([tuple(o),tuple(o+axis*L)],tuple(map(int,rgb)),int(w))
                else:
                    for side in [-1,1]:
                        outline=[tuple(o+axis*L*k/30+side*across*w*(sin(pi*k/30)**.65)*(.89+.15*sin(1.45*k+side))) for k in range(31)]
                        draw.polygon(outline,tuple(map(int,rgb*(1+.1*side))))
                        for k in range(5,24,4):
                            draw.line([tuple(o+axis*L*(k-4)/30),outline[k]],tuple(map(int,rgb*1.18)),1)
                    draw.line([tuple(o),tuple(o+axis*L*.9)],tuple(map(int,rgb*1.33)),2)
    return im

def scene():
    global g,binbuf
    g=dict(asset=dict(version='2.0'),scene=0,scenes=[dict(nodes=[])],nodes=[],meshes=[],materials=[],images=[],textures=[],accessors=[],bufferViews=[])
    binbuf=bytearray()
def add(key,v):
    g[key].append(v)
    return len(g[key])-1
def view(b):
    i=add('bufferViews',dict(buffer=0,byteOffset=len(binbuf),byteLength=len(b)))
    binbuf.extend(b);binbuf.extend(bytes(-len(b)%4))
    return i
def texture(name,source):
    if FAR:
        if isinstance(source,Path):source=Image.open(source)
        source=source.resize((512,512),Image.Resampling.LANCZOS)
    if isinstance(source,Path):b=source.read_bytes();fmt='jpeg'
    else:
        buf=io.BytesIO();source.save(buf,'PNG');b=buf.getvalue();fmt='png'
    return dict(index=add('textures',dict(source=add('images',dict(name=name,bufferView=view(b),mimeType='image/'+fmt)),name=name)))
def material(name,col=(1,1,1),bark=None,spr=None):
    p=dict(baseColorFactor=[*col,1],roughnessFactor=.83,metallicFactor=0)
    m=dict(name='WF_'+name,pbrMetallicRoughness=p)
    if bark:
        p['baseColorTexture'],m['normalTexture'],p['metallicRoughnessTexture']=[texture('WF_'+bark+'_'+k,TEX/(bark+'_'+k+'.jpg')) for k in ['diff','nor_gl','arm']]
        m.update(occlusionTexture=p['metallicRoughnessTexture'])
        p.update(roughnessFactor=1)
    if spr is not None:
        p.update(baseColorTexture=texture('WF_'+name,spr))
        m.update(alphaMode='MASK',alphaCutoff=.32,doubleSided=True)
    return add('materials',m)
def accessor(a,idx=False):
    a=np.ascontiguousarray(a,dtype='<u4' if idx else '<f4')
    assert np.isfinite(a).all()
    info=dict(bufferView=view(a.tobytes()),componentType=5125 if idx else 5126,count=len(a),type='SCALAR' if idx else 'VEC'+str(a.shape[1]))
    if not idx:info.update(min=a.min(0).tolist(),max=a.max(0).tolist())
    return add('accessors',info)
def save(name):
    g['buffers']=[dict(byteLength=len(binbuf))]
    j=json.dumps(g,separators=(',',':')).encode();j+=b' '*(-len(j)%4)
    out=HERE/'Distance' if FAR else HERE
    out.mkdir(exist_ok=True)
    (out/(name+'.glb')).write_bytes(struct.pack('<4sII',b'glTF',2,28+len(j)+len(binbuf))+struct.pack('<I4s',len(j),b'JSON')+j+struct.pack('<I4s',len(binbuf),b'BIN\0')+binbuf)
parts={}
def emit(mat,pos,uv,faces,color):
    p=parts.setdefault(mat,[0,[],[],[],[]])
    p[1].append(pos);p[2].append(uv);p[3].append(np.array(faces).reshape(-1,3)+p[0])
    p[4].append(np.broadcast_to(color,(len(pos),4)))
    p[0]+=len(pos)
def finish(name):
    pr=[];total=0
    for mat,(_,P,U,F,C) in parts.items():
        v,uv,f,c=map(np.concatenate,(P,U,F,C))
        n=np.zeros_like(v)
        a,b,h=v[f].transpose(1,0,2)
        face=np.cross(b-a,h-a)
        for i in range(3):np.add.at(n,f[:,i],face)
        n=norm(n);n[np.linalg.norm(n,axis=1)<.9]=Y
        attrs=dict(POSITION=accessor(v),NORMAL=accessor(n),TEXCOORD_0=accessor(uv),COLOR_0=accessor(c.clip(0,1)))
        pr.append(dict(material=mat,attributes=attrs,indices=accessor(f.flatten(),True)))
        total+=len(f)
    print(name,total,flush=True)
    g['scenes'][0]['nodes'].append(add('nodes',dict(name=name,mesh=add('meshes',dict(name=name,primitives=pr)))))
    parts.clear()

def tube(path,r,n=8,mat=None,tint=(1.,1.,1.),moss=0,split=0):
    path=np.asarray(path,float)
    if FAR:
        rings=np.linspace(0,len(path)-1,max(2,len(path)//3),dtype=int)
        path=path[rings]
        r=np.array(r)[rings]
        n=max(3,n//4)
    axis=norm(np.gradient(path,axis=0))
    U=d(0) if abs(axis[0,0])<.85 else d(pi/2)
    steps=np.linspace(0,tau,n+1)
    L=np.r_[0,np.cumsum(np.linalg.norm(np.diff(path,axis=0),axis=1))]
    P=[];C=[];UV=[]
    f=u(0,tau)
    for i,(q,t,rad) in enumerate(zip(path,axis,r)):
        U=norm(U-t*(t@U))
        B=np.cross(t,U)
        off=np.outer(np.cos(steps),U)+np.outer(np.sin(steps),B)
        width=rad*(1+.09*np.sin(steps*5+L[i]*.77+f)+.075*np.cos(steps*3-L[i])+.038*np.cos(steps*13+L[i]*3))
        ring=q+off*width[:,None]
        if split and i==len(path)-1:ring+=np.outer(split*(np.cos(steps*9)+np.sin(steps*17)),t)
        P.extend(ring)
        UV.extend(np.stack([steps/tau*max(1,round(max(r)*4)),np.full(n+1,-L[i]/1.6)],1))
        weight=(moss*(.62+.26*np.sin(steps*4+f+L[i])+off[:,1]*.6-.18*ring[:,1])).clip(0,1)
        C.extend(np.c_[np.array(tint)*(1-weight[:,None]*np.array([.58,-.14,.76])),np.ones(n+1)])
    a=(np.arange(len(path)-1)[:,None]*(n+1)+np.arange(n)).reshape(-1)
    faces=np.stack([a,a+1,a+n+1,a+1,a+n+2,a+n+1],1).reshape(-1,3)
    cap=len(P)-n-1
    faces=np.vstack([faces,[[cap,cap+i,cap+i+1] for i in range(1,n-1)],[[0,i+1,i] for i in range(1,n-1)]])
    emit(wood if mat is None else mat,P,UV,faces,C)

def frond(p,v,w,mat,roll,tint):
    a=norm(v)
    h=norm(np.cross(a,Y)) if abs(a[1])<.99 else d(0)
    h=(h*cos(roll)+np.cross(a,h)*sin(roll))*w*.5
    k=R.randrange(4)
    uv=[];P=[];C=[]
    for t in [0,.55,1]:
        for s in [-1,1]:
            P.append(p+v*t+h*s*(.73 if t==0 else 1)+Y*(.12*w*sin(pi*t)+s*w*.065*t))
            uv.append([(k%2+.5+.497*s)/2,(k//2+.997-.994*t)/2])
            C.append([*(np.array(tint)*(.63+.36*t)),.4+.6*t])
    if FAR:
        emit(mat,P[:2]+P[-2:],uv[:2]+uv[-2:],[0,1,2,1,3,2],C[:2]+C[-2:])
        return
    emit(mat,P,uv,[0,1,2,1,3,2,2,3,4,3,5,4],C)

def limb(p,a,len_,r,depth,rise):
    v=d(a)
    t=np.linspace(0,1,6)
    path=p+len_*(np.outer(t,v)+np.outer(t*rise+.25*t*t,Y)+np.outer(t*np.sin(t*5+a)*.15,d(a+pi/2))+np.array([d(u(0,tau))*x*.08+Y*u(-.07,.07)*x for x in t]))
    tube(path,r*(1-.91*t),[5,7,11,16][depth])
    if depth:
        for i in range(3 if depth<3 else 4):
            limb(path[5-i],a+(-1)**i*u(.2,1.32),len_*u(.46,.72),r*.46,depth-1,u(-.1,.78))
    elif R.random()<density:
        for j in range(4):
            b=a+j*1.8
            frond(path[3+j%3],(d(b)+Y*u(-.3,1.1))*len_*1.52,len_*1.72,leaf,u(-1.4,1.4),(u(.65,1),u(.73,1),u(.55,1)))
    if depth>=2 and R.random()<.65:
        for j in range(4):
            x=path[3]+(path[4]-path[3])*u(.0,1)
            length=u(.12,.42)*len_
            trail=np.array([x-Y*z*length+d(a+z*5)*.05*length*z for z in np.linspace(0,1,9)])
            tube(trail,np.linspace(.012,.002,9),4,tint=(.35,.65,.14))
            for k in range(1,8):
                frond(trail[k],(d(a+k*3)*.08-Y*.26)*length,.14*length,leaf,k,(.55,.63,.32))

def tree(name,H,r,lean,wobble,crown,arms,spread,full,conifer=False):
    global wood,density
    density=full
    wood=pine if conifer else oak
    t=np.linspace(0,1,42)
    a=u(0,tau)
    path=np.outer(t*H,Y)+np.outer(t*lean*H,d(a))+np.outer(np.sin(t*7)*wobble,d(a+2))+np.outer(np.sin(t*14)*wobble*.36,d(a))
    path[0]-=Y*.28
    radii=r*(1+.64*np.exp(-t*19)-.968*t**1.42)
    tube(path,radii,48,moss=1)
    for j in range(12):
        b=j*tau/12+u(-.18,.18)
        L=r*u(2.7,5.9)
        q=np.array([d(b+sin(x*8+b)*x*.47)*(.45*r+L*x)+Y*r*(2.1*math.exp(-7*x)+.14*sin(x*9+b)-.34*x) for x in np.linspace(0,1,15)])
        q[0]=path[min(3,int(50*r/H))]*.8+d(b)*r*.38
        tube(q,r*np.linspace(u(.36,.64),.01,15),15,moss=1)
        if r>.4:
            for k in [5,8]:
                tube([q[k]+d(b+(-1)**k*.9)*x*r+Y*r*(sin(x*4)*.11-x*.25) for x in np.linspace(0,1.45,8)],np.linspace(r*.15,.009,8),7,moss=1)
    for i in range(arms):
        t=crown+(1-crown)*(i+u(.1,.9))/arms
        b=i*2.4+u(-.28,.28)+a
        ix=int(t*41)
        p=path[ix]
        length=H*spread*u(.72,1.2)*max(.18,((1-t)/(1-crown))**(.69 if conifer else .37))
        if conifer:
            slope=u(-.52,-.1)+t*.27
            q=np.array([p+length*(d(b)*x+Y*(x*slope+.21*x**4)+d(b+pi/2)*sin(6*x)*.055) for x in np.linspace(0,1,9)])
            tube(q,np.linspace(radii[ix]*.26,.008,9),6)
            if R.random()<full:
                for j in range(1,9):
                    for sign in [-1,1]:
                        v=d(b+sign*u(.49,1.4))+Y*u(-.66,.25)
                        w=(1.1-.068*j)*length*.65
                        frond(q[j],v*w,w,needle,u(-.89,.89),(.73,.86,.74))
        else:
            limb(p,b,length,radii[ix]*.63,3 if H>10 and i<arms*.62 else 2,u(-.23,.3)+.5*t)
    finish(name)

if __name__=='__main__':
    scene()
    oak=material('Heartwood',bark='bark_brown_02')
    pine=material('Resin',bark='pine_bark')
    leaf=material('Sessile',spr=spray(False))
    needle=material('Needles',spr=spray(True))
    for args in [
     ('ArchOak',21,1.47,.19,.84,.19,11,.31,.92),
     ('WidowOak',17,1.26,-.27,1.07,.28,8,.34,.23),
     ('CrownOak',27,1.68,.04,1.13,.34,14,.29,1),
     ('StormOak',13,1.04,.42,.52,.22,7,.37,.07),
     ('HollowRoad',19,1.39,.14,1.25,.15,11,.28,.66),
     ('OldSnag',14,.84,.12,.63,.31,6,.22,0),
     ('Copse',9,.32,.08,.24,.36,9,.29,.84),
     ('Sapling',3.2,.068,.13,.083,.17,12,.23,.94),
     ('WindPine',26,.65,.13,.46,.52,51,.14,.78,True),
     ('BlackFir',29,.83,.02,.26,.21,87,.146,.97,True),
     ('WhiteFir',20,.47,-.04,.19,.12,62,.19,.98,True),
     ('LightningPine',24,.54,-.16,.28,.48,39,.154,.38,True),
     ('NeedleSpire',34,.67,.038,.36,.36,68,.12,.87,True),
     ('YoungFir',5,.12,.04,.056,.13,36,.24,1,True),
     ('RidgePine',18,.49,.19,.35,.63,41,.23,.84,True)]:
        tree(*args)
    save('Whisperfang')
