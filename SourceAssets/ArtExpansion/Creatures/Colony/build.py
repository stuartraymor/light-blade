"""Colony series. Adapted from Pack/build.py. See README for usage."""
import numpy as np, json, struct, io, sys, random
from pathlib import Path
from PIL import Image
from math import pi, sin, cos
A=np.array
random.seed(719)
r=random.uniform
low='--low' in sys.argv
parts={}
bones={}
def bone(name,parent,x,y,z):
    bones[name]=(parent,A([x,y,z],float))
    return name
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
    R[[0,-1]]=0
    offs=(np.cos(ang)[:,:,None]*A(U)[:,None]*R[:,None,0:1]+np.sin(ang)[:,:,None]*V[:,None]*R[:,None,1:2])*rip[:,:,None]
    pos=P[:,None,:3]+offs
    normal=unit(np.cross(np.roll(offs[:,:-1],-1,1)-np.roll(offs[:,:-1],1,1),np.gradient(pos[:,:-1],axis=0)))
    normal=np.concatenate([normal,normal[:,0:1]],1)
    normal[0]=-d[0];normal[-1]=d[-1]
    length=np.linalg.norm(np.diff(P[:,:3],axis=0),axis=1).sum()
    u,v=np.broadcast_arrays(ang/(2*pi)+r(0,1),s*max(.26,length*1.7)+r(0,1))
    tint=(.86+.1*np.sin(ang*3+s*8)+.04*np.cos(ang*7-s*5))
    if m in ('bone','hair'):tint*=.52+.67*s**.6
    col=np.clip((A(c)/255)**2.2*tint[:,:,None],0,1)
    joints=np.zeros((*pos.shape[:2],4),np.uint16);weights=np.zeros_like(joints,dtype='f')
    if isinstance(b,str):b=[b]
    for j,z in enumerate(b):
        w=np.maximum(0,1-abs(s*(len(b)-1)-j)); w[w<1e-7]=0
        joints[:,:,j%2]+=np.uint16(w>0)*list(bones).index(z)
        weights[:,:,j%2]+=w
    I=np.arange(pos.shape[0]*(n+1)).reshape(-1,n+1)[:-1,:-1].reshape(-1,1)
    F=(I+A([[0,1,n+1,1,n+2,n+1]])).reshape(-1,3)
    # Collapse the degenerate cap triangles while keeping longitudinal UV splits.
    F=F.reshape(-1,n,2,3)
    F=np.concatenate([F[0,:,1],F[1:-1].reshape(-1,3),F[-1,:,0]])
    parts.setdefault(m,[]).append(([z.reshape(-1,z.shape[-1]) for z in [pos,normal,np.stack([u,v],2),col,joints,weights]],F))
def stripe(b,c,p,q,w,f=1,m='hide',n=12):
    p,q=A(p),A(q)
    loft(b,c,[(*(p+(q-p)*x),w*y,w*f*y) for x,y in [(0,0),(.16,.73),(.45,1),(.79,.75),(1,0)]],n,2,m)
def spur(b,p,v,w,c=tusk,n=12,m='bone',bend=(0,0,-.22)):
    p,v=A(p),A(v)
    loft(b,c,[(*(p+v*t+A(bend)*(np.linalg.norm(v)*t*(1-t)*-2)),w*a) for t,a in [(0,0),(.15,1),(.33,.81),(.68,.44),(1,0)]],n,2,m,.04)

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
roster='GiantCentipede PearlbackLarva FungalProwler SporeCrawler RootSpriggan TimberGolem CrownSpider OrbSpider StalkingSpider MossSpiderling MireWidow LanternSpider MoonlitSpider SpikedSpider'.split()
animal=sys.argv[1]
seed=9621+roster.index(animal)*975
random.seed(seed)
fourth='--fourth' in sys.argv
third='--third' in sys.argv or fourth
second='--second' in sys.argv or third
model='SK_'+animal+'Colony'+('IV' if fourth else 'III' if third else 'II' if second else '')
tree=animal in roster[4:6]
nodes=[];views=[];acc=[];buf=bytearray();mats=[];prims=[];images=[];textures=[]
root=bone('root',None,0,0,0)
motion={}
def joint(name,parent,p,kind='static',idx=0,s=1):
    motion[name]=(kind,idx,s)
    return bone(name,parent,*p)
def gait(name,bones,write):
    clips=[]
    for clip,duration in [('Watch',2.6),('Stride',1.33 if tree else 1.),('Slam' if tree else 'Strike',.94),('Recoil',.7)]:
        t=np.linspace(0,1,round(duration*30)+1)
        time=write((duration*t)[:,None],'f',True)
        a=2*pi*t
        move=clip=='Stride'
        strike=clip in ('Strike','Slam')
        idle=clip=='Watch'
        wind=np.sin(t*pi)**2*(-np.sin(a)*1.85)
        bite=np.sin(pi*t)**4
        channels=[];sam=[]
        def add(b,v,path):
            sam.append(dict(input=time,output=write(v),interpolation='LINEAR'))
            channels.append(dict(sampler=len(sam)-1,target=dict(node=list(bones).index(b),path=path)))
        for b,(kind,i,s) in motion.items():
            if kind=='static':continue
            phase=a+pi*(s<0)+i*(1.22 if animal in roster[:2] else pi)
            walk=move*np.sin(phase)
            lift=move*np.maximum(0,np.cos(phase))
            u=np.sin(a+.43*i);w=wind if strike else -bite if clip=='Recoil' else 0*u
            x=y=z=0*u
            if kind=='trunk':
                x=(.75*u if idle else 1.5*np.sin(2*a) if move else 6*w)
            elif kind=='head': x=4*u+13*w;y=5*np.cos(a)*(idle or move)
            elif kind=='mandible': y=s*(7*u-21*w)
            elif kind=='wave':y=3*np.sin(a-1.1*i);x=1.4*u+1.8*w
            elif kind=='arm':x=21*walk-4*u-(43 if s<0 else 17)*w;z=s*(3*u+9*w)
            elif kind=='elbow':x=-9*walk-4*u+23*w
            elif kind=='hip':x=16*walk-10*lift
            elif kind=='knee':x=24*lift
            elif kind=='claw':z=s*(8*u-15*bite*strike)
            elif kind=='leg':x=11*walk;z=s*(10*lift+3*w)
            elif kind=='shin':x=-4*walk;z=-s*6*lift
            elif kind=='tail':y=12*u;x=4*np.cos(a+i)+6*w
            elif kind=='feel':x=11*u+7*w;y=s*9*np.cos(a+i)
            def quat(ax,ang):
                q=np.zeros((len(t),4));q[:,ax]=np.sin(ang*pi/360);q[:,3]=np.cos(ang*pi/360);return q
            def mul(q,p):
                return np.column_stack((q[:,:3]*p[:,3:]+p[:,:3]*q[:,3:]+np.cross(q[:,:3],p[:,:3]),q[:,3]*p[:,3]-(q[:,:3]*p[:,:3]).sum(axis=1)))
            v=mul(mul(quat(0,x),quat(1,y)),quat(2,z))
            if np.ptp(v,axis=0).max()>1e-6:add(b,v,'rotation')
        clips.append(dict(name='A_'+name+'_'+clip,samplers=sam,channels=channels))
    return clips
def vec(p):return A(p,dtype=float)
def mix(p,q,t):return vec(p)*(1-t)+vec(q)*t
def tone(c,g):return np.clip(vec(c)*g,0,255)
def pod(b,c,p,size,m='hide',n=15):
    x,y,z=p;w,h,l=size
    loft(b,c,[(x,y,z+l*sin(t),w*cos(t),h*cos(t)) for t in np.linspace(-pi/2,pi/2,9)],n,1,m,.017 if m=='wet' else .033)
def tend(b,c,ps,w,m='hide',n=10,k=2):
    loft(b,c,[(*p,v) for p,v in zip(ps,w)],n,k,m)
def eye(b,p,radius):
    x,y,z=p;w=radius
    pod(b,dark,p,(1.48*w,1.4*w,1.3*w),'wet',14)
    pod(b,glow,(x,y,z+w*.7),(w,w,w),'glow',14)
    pod(b,ivory,(x-w*.28,y+w*.32,z+w*1.58),(.21*w,)*3,'wet',8)
def leg(parent,key,s,i,p,q,t,w):
    a=joint(key+'Hip',parent,p,'leg',i,s)
    k=joint(key+'Knee',a,q,'shin',i,s)
    for b,u,v,f in [(a,p,q,w),(k,q,t,w*.82)]:
        pod(b,raw,u,(f*1.13,)*3,'hide',12)
        tend(b,raw,[u,mix(u,v,.14),mix(u,v,.44),mix(u,v,.82),v],[0,f,f*.87,f*(.66 if b==a else .4),0],'hide',14,3)
        tend(b,shell,[mix(u,v,.06),mix(u,v,.23),mix(u,v,.41),mix(u,v,.72)],[0,1.04*f,f*.99,0],'bone',12)
        for j in range(4):
            pos=mix(u,v,.24+.16*j)
            spur(b,pos,(s*f*r(.85,1.78),f*1.57,-f*.7),f*.28,edge,7)
    spur(k,mix(q,t,.66),vec(t)-mix(q,t,.66),w*.41,edge,10,bend=(-.14*s,.02,.04))
def side(s):return 'L' if s<0 else 'R'
dark=(32,23,18)
if second:
    exec(Path(__file__).with_name('refine.py').read_text())
    eye=iris
if fourth:exec(Path(__file__).with_name("sculpt.py").read_text())
def swarm(larva):
    count=7 if larva else 17
    prev=root
    for i in range(count):
        j=i/(count-1)
        y=.22+.095*sin(pi*j) if larva else .43+.32*cos(j*pi*2)+.065*sin(i*1.1)
        if not larva:y+=.24
        z=(.76 if larva else 2.31)-i*(.247 if larva else .298)
        w=(.21+.136*sin(pi*j)**.6) if larva else .306-.135*j**2
        x=0 if larva else .16*sin(i*.64)
        p=vec((x,y,z))
        b=joint('Segment%02d'%i,prev,p,'wave' if i else 'static',i);prev=b
        pod(b,raw,p,(w,w*.87,.254),'hide',20)
        pod(b,shell,p+[0,.19*w,0],(1.088*w,.943*w,.225),'bone',22)
        for s in (-1,1):
            key=side(s)+str(i)
            if larva:
                u=p+[s*.77*w,-.04,0];v=vec((x+s*1.17*w,y*.64,z+.021));t=vec((x+s*1.41*w,.003,z+.146))
                a=joint(key+'Hip',b,u,'leg',i,s)
                pod(a,raw,u,(.104,.097,.088),'hide')
                tend(a,shell,[u,v,mix(v,t,.41),t],[0,.065,.046,0],'bone',14,4)
                spur(a,v,t-v,.055,edge)
                pod(b,(79,107+i*3,57) if fourth else (124,151+i*3,82),p+[s*w*.43,.81*w,0],(w*.57,w*.63,.185),'wet',22)
                for k in range(4):pod(b,(182,215,107),p+[s*w*(.29+.1*k),1.26*w,.057*sin(k*2)],(.036,)*3,'wet',9)
            else:
                u=p+[s*.7*w,0,0];q=vec((x+s*w*1.8,y*.78,z-.091));t=vec((x+s*(.57+w),.003,z-.29))
                leg(b,key,s,i,u,q,t,.071*(1-.24*j))
                spur(b,p+[s*.71*w,.49*w,0],(s*.15,.12,-.255),.074,edge)
            stripe(b,edge,p+[s*.95*w,-.07,.02],p+[s*.24*w,w,.024],.035,1,'bone',10)
        spur(b,p+[0,w*.81,0],(0,.08 if larva else .194,-.17),.062,edge)
        if second:chitin(larva,i,x,y,z,w,b)
    p=bones['Segment00'][1]+[0,.102 if third and larva else 0,.159]
    h=joint('head','Segment00',p,'head')
    pod(h,shell,p,((.236,.188,.242) if larva else (.348,.23,.35)) if fourth else ((.236,.222,.245) if larva else (.348,.25,.35)),'bone',24)
    if second:crest(h,p,.23 if larva else .314)
    for s in (-1,1):
        for i in range(2 if larva else 4):
            eye(h,p+[s*(.11+i*.04),.036+i*.019,(.201 if larva else .319)-i*.031],(.016 if larva else .024) if fourth else (.025 if larva else .039))
        u=p+[s*.153,-.044,.131]
        jaw=joint(side(s)+'Pincer',h,u,'mandible',0,s)
        f=.36 if larva else 1
        tend(jaw,(99,68,39) if fourth else edge,[u+vec([x*s,y,z])*f for x,y,z in [(0,0,0),(.106,-.033,.123),(.17,-.131,.383),(.095,-.23,.564),(-.071,-.264,.667)]],[0,.133*f,.086*f,.047*f,0],'bone',20,4)
        for k in range(5):
            spur(jaw,u+vec([s*(.115+.044*sin(k)), -.072-.032*k,.217+.076*k])*f,vec((-.121*s,-.02,.09))*f,.026*f,(125,128,48) if fourth else glow,8)
        if not larva:
            for k in (0,1):
                u=p+[s*.14,.119-k*.17,.14]
                b=joint(side(s)+'Antenna'+str(k),h,u,'feel',k,s)
                tend(b,raw,[u+[s*t*.51,.36*sin(t*pi)-.221*t-k*t*.41,1.13*t] for t in np.linspace(0,1,10)],[0,.034,.03,.023,.021,.019,.015,.012,.009,0],'bone',10,2)
            u=bones[prev][1]
            tend(prev,shell,[u,u+[s*.165,.049,-.17],u+[s*.307,.235,-.38],u+[s*.275,.479,-.382]],[0,.087,.053,0],'bone',13,4)
if animal in roster[:2]:
    raw=(108,69,52);shell=(114,86,67);edge=(191,164,117);glow=(166,237,36)
    if fourth:
        raw=(86,56,42);shell=(106,83,62);edge=(146,123,88);glow=(162,200,43)
    swarm(animal==roster[1])
    if fourth:segment_detail(animal==roster[1])
else:
    exec(Path(__file__).with_name('forms.py').read_text())
if second:finish()
if fourth:final_sculpt()
if third and tree:
    # Set the lowest root tips in the neutral stance two millimetres above ground.
    dy=.002-min(attrs[0][:,1].min() for section in parts.values() for attrs,faces in section)
    for b,(parent,pt) in bones.items():
        if parent:pt[1]+=dy
    for section in parts.values():
        for attrs,faces in section:attrs[0][:,1]+=dy
exec(Path(__file__).with_name('write.py').read_text())
if third:
    from contact import correct
    path.write_bytes(correct(path.read_bytes(),path))
