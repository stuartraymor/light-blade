"""Builds the hero and townsfolk GLBs from CC0 MakeHuman data and the CC0
Universal Animation Library. Usage: build_humans.py <mpfb data> <ual gltf dir> <out dir>"""
import sys, os, json, gzip, struct, math
import numpy as np
from scipy.spatial.transform import Rotation as R, Slerp
from scipy.spatial import cKDTree
D, UAL, OUT = sys.argv[1:4]
rng = np.random.default_rng(7)

# ---------- base mesh ----------
V=[];VT=[];F=[];FT=[]
for l in open(f'{D}/3dobjs/base.obj'):
    p=l.split()
    if not p: continue
    if p[0]=='v': V.append([float(x) for x in p[1:4]])
    elif p[0]=='vt': VT.append([float(x) for x in p[1:3]])
    elif p[0]=='f':
        q=[x.split('/') for x in p[1:]]
        F.append([int(x[0])-1 for x in q]); FT.append([int(x[1])-1 for x in q])
V=np.array(V); VT=np.array(VT)
GR=json.load(open(f'{D}/mesh_metadata/basemesh_vertex_groups.json'))
def grp(n): return np.concatenate([np.arange(a,b+1) for a,b in GR[n]])
RIG=json.load(open(f'{D}/rigs/standard/rig.game_engine.json')); RIG=RIG.get('bones',RIG)
W=json.load(open(f'{D}/rigs/standard/weights.game_engine.json'))['weights']
BN=[];
def order(n):
    BN.append(n)
    for k,v in RIG.items():
        if v['parent']==n: order(k)
order('Root'); BI={n:i for i,n in enumerate(BN)}; PAR=[BI.get(RIG[n]['parent'],-1) for n in BN]
WM=np.zeros((len(V),len(BN)))
for b,l in W.items():
    if b in BI:
        for i,w in l: WM[i,BI[b]]=w

def target(path):
    d=np.zeros_like(V)
    for l in gzip.open(path,'rt'):
        if l[0]=='#' or not l.strip(): continue
        a=l.split(); d[int(a[0])]=[float(x) for x in a[1:4]]
    return d
M=f'{D}/targets/macrodetails/'
def body(sex,mix,extra=()):
    v=V+target(M+f'caucasian-{sex}-young.target.gz')
    for n,w in mix.items(): v=v+w*target(M+f'universal-{sex}-young-{n}.target.gz')
    for n,w in extra: v=v+w*target(f'{D}/targets/{n}.target.gz')
    return v*0.1

def joints(v):
    P=np.zeros((len(BN),3))
    for i,n in enumerate(BN):
        h=RIG[n]['head']
        if n=='Root': continue
        P[i]=v[grp(h['cube_name'])].mean(0) if h['strategy']=='CUBE' else v[h.get('vertex_index',0)]
    return P
def tails(v):
    P=np.zeros((len(BN),3))
    for i,n in enumerate(BN):
        h=RIG[n]['tail']
        if h['strategy']=='CUBE': P[i]=v[grp(h['cube_name'])].mean(0)
    return P

# ---------- mesh helpers ----------
def vnormals(v,faces):
    n=np.zeros_like(v)
    for f in faces:
        a=np.cross(v[f[1]]-v[f[0]],v[f[2]]-v[f[0]])
        if len(f)==4: a=a+np.cross(v[f[2]]-v[f[0]],v[f[3]]-v[f[0]])
        for i in f: n[i]+=a
    return n/(np.linalg.norm(n,axis=1,keepdims=True)+1e-12)
def noise3(p,f,seed):
    r=np.random.default_rng(seed); out=0
    for k in range(5):
        d=r.normal(size=3); d/=np.linalg.norm(d); out=out+np.sin(p@d*f*(1+k*.45)+r.uniform(0,6.28))/(1+k*.45)
    return out/2.6
class Part:
    def __init__(s,name): s.name=name; s.v=[];s.n=[];s.uv=[];s.w=[];s.i=[];s.c=[]
    def add(s,v,n,uv,w,i,c=None):
        o=sum(len(a) for a in s.v); s.v.append(v);s.n.append(n);s.uv.append(uv);s.w.append(w);s.i.append(np.array(i).reshape(-1)+o)
        s.c.append(np.ones((len(v),4)) if c is None else c)
def tri(f): return [[f[0],f[i],f[i+1]] for i in range(1,len(f)-1)]

def shell(name,v,src,sel,inflate,uvs=2.2,wrinkle=0.0,wf=60,seed=1,rim=.012,wm=None):
    """Garment shell from the faces of vertex group src where sel(vertex) is true."""
    wm=WM if wm is None else wm
    idx=set(grp(src).tolist()); fs=[f for f in F if all(i in idx for i in f)]
    vn=vnormals(v,fs)
    fs=[f for f in fs if np.mean([sel[i] for i in f])>=.5]
    used=sorted({i for f in fs for i in f}); 
    off=inflate(used) if callable(inflate) else inflate
    p=v.copy(); 
    u=np.array(used); d=np.zeros(len(v)); d[u]=off
    if wrinkle: d[u]+=wrinkle*noise3(v[u]*np.array([1,1.9,1]),wf,seed)
    p=v+vn*d[:,None]
    # smooth outline a little
    nb={i:set() for i in used}
    for f in fs:
        for a,b in zip(f,f[1:]+f[:1]): nb[a].add(b); nb[b].add(a)
    for _ in range(2):
        q=p.copy()
        for i in used: q[i]=.6*p[i]+.4*np.mean([p[j] for j in nb[i]],0)
        p=q
    n=vnormals(p,fs)
    ed={}
    for f in fs:
        for a,b in zip(f,f[1:]+f[:1]): ed[(a,b)]=ed.get((a,b),0)+1
    bd=[(a,b) for (a,b) in ed if (b,a) not in ed]
    out=Part(name); key={}; vv=[];nn=[];uu=[];ww=[];ii=[]
    def corner(i,ax):
        k=(i,ax)
        if k not in key:
            key[k]=len(vv); vv.append(p[i]);nn.append(n[i]);ww.append(wm[i])
            a=[(2,1),(0,2),(0,1)][ax]; uu.append([p[i][a[0]]*uvs,-p[i][a[1]]*uvs])
        return key[k]
    for f in fs:
        fn=np.abs(np.cross(p[f[1]]-p[f[0]],p[f[2]]-p[f[0]])); fn[1]*=.6; ax=int(np.argmax(fn))
        for t in tri([corner(i,ax) for i in f]): ii+=t
    for a,b in bd:   # turned-in hem gives the cloth visible thickness
        o=len(vv)
        for i,s in ((a,0),(b,0),(b,1),(a,1)):
            vv.append(p[i]-n[i]*rim*s); nn.append(n[i]*(1-s)*.6+np.array([0,.4*(1 if p[a][1]>1.2 else -1),0])); ww.append(wm[i]); uu.append([p[i][0]*uvs+p[i][2]*uvs,s*.02*uvs])
        ii+=[o,o+3,o+2,o,o+2,o+1]
    out.add(np.array(vv),np.array(nn),np.array(uu),np.array(ww),ii); return out

def skin(v,cover=None):
    idx=set(grp('body').tolist()); fs=[(f,t) for f,t in zip(F,FT) if all(i in idx for i in f)]
    n=vnormals(v,[f for f,_ in fs]); 
    if cover is not None: fs=[(f,t) for f,t in fs if not all(cover[i] for i in f)]
    key={};vv=[];nn=[];uu=[];ww=[];ii=[]
    for f,t in fs:
        c=[]
        for i,j in zip(f,t):
            if (i,j) not in key: key[(i,j)]=len(vv);vv.append(v[i]);nn.append(n[i]);uu.append([VT[j][0],1-VT[j][1]]);ww.append(WM[i])
            c.append(key[(i,j)])
        for q in tri(c): ii+=q
    p=Part('skin'); p.add(np.array(vv),np.array(nn),np.array(uu),np.array(ww),ii); return p

def headw(k):
    w=np.zeros((k,len(BN))); w[:,BI['head']]=1; return w
def eyes(v):
    p=Part('eyes')
    for s in 'lr':
        g=v[grp(f'helper-{s}-eye')]; c=(g.max(0)+g.min(0))/2; r=(g[:,1].max()-g[:,1].min())/2
        vv=[];uu=[];ii=[];A,B=20,28
        for a in range(A+1):
            t=math.pi*a/A
            for b in range(B+1):
                ph=2*math.pi*b/B; d=np.array([math.sin(t)*math.cos(ph),math.sin(t)*math.sin(ph),math.cos(t)])
                vv.append(d); rr=t/math.pi; uu.append([.5+rr*math.cos(ph),.5+rr*math.sin(ph)])
        for a in range(A):
            for b in range(B):
                q=a*(B+1)+b; ii+=[q,q+B+1,q+1,q+1,q+B+1,q+B+2]
        vv=np.array(vv); p.add(c+vv*r*.985,vv,np.array(uu),headw(len(vv)),ii)
    return p

def hair(v,style,name):
    b=grp('body'); n=vnormals(v,[f for f in F if max(f)<=13379]); eye=v[grp('joint-l-eye')].mean(0)
    top=v[b][:,1].max(); hb=[i for i in b if WM[i,BI['head']]>.6 and v[i][1]>eye[1]-.09]
    c=np.array([0,eye[1]+.035,np.mean([v[i][2] for i in hb])-.005])
    P=v[hb]; N=n[hb]; d=P-c
    front=d[:,2]>.035; 
    line=np.where(front, eye[1]+.062+.012*np.abs(P[:,0])/.05, np.where(d[:,2]>-.012, eye[1]+.012, eye[1]-.052))
    ears=(np.abs(P[:,0])>.066)&(np.abs(d[:,2])<.03)&(P[:,1]<eye[1]+.012)
    ok=(P[:,1]>line)&~ears; S=np.array(hb)[ok]
    part=Part(name)
    # scalp cap so skin never shows between strands
    sel=np.zeros(len(v),bool); sel[S]=True; idx=set(b.tolist())
    fs=[f for f in F if all(i in idx for i in f) and all(sel[i] for i in f)]
    mp={};vv=[];nn=[];ii=[]
    for f in fs:
        q=[]
        for i in f:
            if i not in mp: mp[i]=len(vv); vv.append(v[i]+n[i]*style['cap']); nn.append(n[i])
            q.append(mp[i])
        for t in tri(q): ii+=t
    vv=np.array(vv); part.add(vv,np.array(nn),np.tile([.5,.93],(len(vv),1))+rng.uniform(-.03,.03,(len(vv),2)),headw(len(vv)),ii,np.tile([.6,.6,.6,1],(len(vv),1)))
    T=np.array([t for f in fs for t in tri(f)]); ar=np.linalg.norm(np.cross(v[T[:,1]]-v[T[:,0]],v[T[:,2]]-v[T[:,0]]),axis=1); 
    for _ in range(style['count']):
        t=T[rng.choice(len(T),p=ar/ar.sum())]; bc=rng.dirichlet([1,1,1]); p=bc@v[t]; nr=bc@n[t]; nr/=np.linalg.norm(nr)
        rel=p-c; L=style['len']*rng.uniform(.7,1.25)
        fr=max(0,rel[2])/.09; back=max(0,-rel[2])/.09; crown=np.clip(rel[1]/.09,0,1)
        flow=np.array([np.sign(rel[0]+rng.normal(0,.02))*.55, -.75, 0.])
        flow=flow+np.array([rng.normal(style['part'],.35), 0, style['fwd']*fr - style['back']*back])
        flow=flow+rng.normal(0,style['mess'],3)
        if style.get('tie'): flow=np.array([-rel[0]*4,-.25,-1.])+rng.normal(0,.15,3)
        L*=1+style.get('backlen',0)*back
        if fr>.45: L*=style.get('fringe',1)
        seg=5; w=style['w']*rng.uniform(.7,1.2); q=p+nr*(style['cap']-.002); dirv=nr*style['lift']+flow*.6; dirv/=np.linalg.norm(dirv)
        pts=[q];
        for k in range(seg):
            f2=flow+np.array([0,-style['grav']*(k/seg),0]); f2/=np.linalg.norm(f2)
            dirv=dirv*.62+f2*.38; q=q+dirv/np.linalg.norm(dirv)*L/seg
            e=q-c; rad=.094+.006*crown+style['cap']; m=np.linalg.norm(e*np.array([1.12,1,.92]))
            if m<rad and q[1]>eye[1]-.02: q=c+e*rad/m
            pts.append(q)
        pts=np.array(pts); tan=pts[-1]-pts[0]; side=np.cross(tan,nr); side/=np.linalg.norm(side)+1e-9
        side=side*math.cos(a:=rng.normal(0,.5))+nr*math.sin(a); vv=[];uu=[];ii=[];nn=[]
        u0=rng.integers(0,4)/4
        shade=rng.uniform(.65,1.15)
        for k,q in enumerate(pts):
            ww=w*(1-.75*(k/seg)**2)
            nm=(q-c); nm/=np.linalg.norm(nm); nm=nm*.8+nr*.3
            for s in (-1,1): vv.append(q+side*ww*s*.5+nr*.0015*(1-abs(s))); uu.append([u0+.02+.21*(s+1)/2,k/seg*.86]); nn.append(nm/np.linalg.norm(nm))
        for k in range(seg): a=k*2; ii+=[a,a+2,a+1,a+1,a+2,a+3]
        cl=np.array([[shade*(.55+.45*(k//2)/seg)]*3+[1] for k in range(len(vv))])
        part.add(np.array(vv),np.array(nn),np.array(uu),headw(len(vv)),ii,cl)
    if style.get('tie'):   # tail behind the head
        for _ in range(150):
            q=c+np.array([rng.normal(0,.012),.01+rng.normal(0,.012),-.1]); L=.3*rng.uniform(.7,1.1); dv=np.array([rng.normal(0,.25),.15,-.8]); vv=[];uu=[];nn=[];ii=[];u0=rng.integers(0,4)/4
            for k in range(8):
                for s in (-1,1): vv.append(q+np.array([s*.009*(1-.7*(k/7)**2),0,0])); uu.append([u0+.02+.21*(s+1)/2,k/7*.86]); nn.append([s*.4+dv[0],.2,-.9])
                dv=dv*.7+np.array([rng.normal(0,.05),-1,.0])*.3; q=q+dv/np.linalg.norm(dv)*L/7
            for k in range(7): a=k*2; ii+=[a,a+2,a+1,a+1,a+2,a+3]
            part.add(np.array(vv),np.array(nn),np.array(uu),headw(len(vv)),ii,np.tile([.8,.8,.8,1],(len(vv),1)))
    return part
def brows(v):
    b=grp('body'); n=vnormals(v,[f for f in F if max(f)<=13379]); fr=[i for i in b if WM[i,BI['head']]>.5 and n[i][2]>.15]; T=cKDTree(v[fr][:,:2]); part=Part('brows')
    for s,e in (('l',1),('r',-1)):
        c=v[grp(f'joint-{s}-eye')].mean(0)
        for k in range(46):
            t=rng.uniform(-1,1); x=c[0]+e*t*.0205; y=c[1]+.0205+.004*(1-t*t)-.003*max(0,t)+rng.normal(0,.0011)*(1.2-abs(t))
            _,j=T.query([x,y],k=4); z=v[fr][j][:,2].mean()+.0035; L=.0075; d=np.array([e*.9,.35-.5*max(t,0),0]); d/=np.linalg.norm(d); o=np.array([-d[1],d[0],0])*.0009
            q=np.array([x,y,z]); vv=np.array([q-o,q+o,q+d*L+o*.3+[0,0,-.0008],q+d*L-o*.3+[0,0,-.0008]])
            part.add(vv,np.tile([0,0,1.],(4,1)),np.tile([.5,.93],(4,1)),headw(4),[0,1,2,0,2,3,0,2,1,0,3,2],np.tile([.7,.7,.7,1],(4,1)))
    return part

# ---------- animation retarget ----------
SRC={'pelvis':'DEF-hips','spine_01':'DEF-spine.001','spine_02':'DEF-spine.002','spine_03':'DEF-spine.003','neck_01':'DEF-neck','head':'DEF-head'}
for s,S in (('l','L'),('r','R')):
    SRC.update({f'clavicle_{s}':f'DEF-shoulder.{S}',f'upperarm_{s}':f'DEF-upper_arm.{S}',f'lowerarm_{s}':f'DEF-forearm.{S}',f'hand_{s}':f'DEF-hand.{S}',f'thigh_{s}':f'DEF-thigh.{S}',f'calf_{s}':f'DEF-shin.{S}',f'foot_{s}':f'DEF-foot.{S}',f'ball_{s}':f'DEF-toe.{S}'})
    for a in ('thumb','index','middle','ring','pinky'):
        for k in '123': SRC[f'{a}_0{k}_{s}']=f"DEF-{'thumb' if a=='thumb' else 'f_'+a}.0{k}.{S}"
CHILD={'clavicle':'upperarm','upperarm':'lowerarm','lowerarm':'hand','hand':'middle_01','thigh':'calf','calf':'foot','foot':'ball'}
def child(n):
    if n[-2:] in('_l','_r'):
        b,s=n[:-2],n[-2:]
        if b in CHILD: return CHILD[b]+s
        if b[-2:] in('01','02'): return b[:-1]+str(int(b[-1])+1)+s
        return None
    return {'spine_01':'spine_02','spine_02':'spine_03','spine_03':'neck_01','neck_01':'head'}.get(n)
class Gltf:
    def __init__(s,d):
        s.g=json.load(open(f'{d}/AnimationLibrary_Godot_Standard.gltf')); s.b=open(f'{d}/'+s.g['buffers'][0]['uri'],'rb').read()
        s.nodes=s.g['nodes']; s.par=[-1]*len(s.nodes)
        for i,n in enumerate(s.nodes):
            for c in n.get('children',[]): s.par[c]=i
        s.ix={n['name']:i for i,n in enumerate(s.nodes)}
        s.ord=[];st=[i for i,p in enumerate(s.par) if p<0]
        while st: i=st.pop(); s.ord.append(i); st+=s.nodes[i].get('children',[])
    def acc(s,i):
        a=s.g['accessors'][i]; bv=s.g['bufferViews'][a['bufferView']]; k={'SCALAR':1,'VEC3':3,'VEC4':4}[a['type']]
        o=bv.get('byteOffset',0)+a.get('byteOffset',0); return np.frombuffer(s.b,'<f4',a['count']*k,o).reshape(a['count'],k).astype(float)
    def sample(s,name,fps):
        an=next(a for a in s.g['animations'] if a['name']==name); ch={}
        T=0
        for c in an['channels']:
            sm=an['samplers'][c['sampler']]; t=s.acc(sm['input'])[:,0]; ch[(c['target']['node'],c['target']['path'])]=(t,s.acc(sm['output']),sm.get('interpolation','LINEAR')); T=max(T,t[-1])
        nF=max(1,int(round(T*fps)))+1; ts=np.linspace(0,T,nF); G={};X={}
        for i in s.ord:
            n=s.nodes[i]; q=np.tile(n.get('rotation',[0,0,0,1]),(nF,1)).astype(float); p=np.tile(n.get('translation',[0,0,0]),(nF,1)).astype(float)
            if (i,'rotation') in ch:
                t,o,m=ch[(i,'rotation')]; o=o[1::3] if m=='CUBICSPLINE' else o
                q=Slerp(t,R.from_quat(o))(np.clip(ts,t[0],t[-1])).as_quat() if len(t)>1 else np.tile(o[0],(nF,1))
            if (i,'translation') in ch:
                t,o,m=ch[(i,'translation')]; o=o[1::3] if m=='CUBICSPLINE' else o
                p=np.stack([np.interp(ts,t,o[:,k]) for k in range(3)],1)
            r=R.from_quat(q)
            if s.par[i]>=0: G[i]=G[s.par[i]]*r; X[i]=X[s.par[i]]+G[s.par[i]].apply(p)
            else: G[i]=r; X[i]=p
        return ts,G,X
def swing(a,b):
    a=a/np.linalg.norm(a);b=b/np.linalg.norm(b);c=np.cross(a,b);s=np.linalg.norm(c)
    return R.identity() if s<1e-8 else R.from_rotvec(c/s*math.atan2(s,a@b))
class Retarget:
    def __init__(s,J):
        s.J=J; s.g=Gltf(UAL); _,G,X=s.g.sample('A_TPose',30); s.ref={n:G[s.g.ix[SRC[n]]][0] for n in SRC}; s.X0={n:X[s.g.ix[SRC[n]]][0] for n in SRC}
        s.al={}
        for n in SRC:
            c=child(n); s.al[n]=R.identity()
            if c and c in SRC and n not in('pelvis','spine_01','spine_02','spine_03','neck_01'):
                s.al[n]=swing(J[BI[c]]-J[BI[n]],s.X0[c]-s.X0[n])
            elif n[:-2][-2:]=='03': s.al[n]=s.al[n.replace('03','02')]
            elif n.startswith('ball'): s.al[n]=R.identity()
        s.scale=(J[BI['pelvis']][1]-J[BI['foot_l']][1])/(s.X0['pelvis'][1]-s.X0['foot_l'][1])
        print('hip scale',s.scale,'src hip',s.X0['pelvis'],'src L hand',s.X0['hand_l'],'tgt L hand',J[BI['hand_l']])
    def run(s,name,fps=30):
        ts,G,X=s.g.sample(name,fps); glob={'Root':R.identity(len(ts)) if False else R.from_quat(np.tile([0,0,0,1.],(len(ts),1)))}
        for n in BN[1:]: glob[n]=G[s.g.ix[SRC[n]]]*s.ref[n].inv()*s.al[n] if n in SRC else glob[RIG[n]['parent']]
        hip=s.J[BI['pelvis']]+(X[s.g.ix['DEF-hips']]-s.X0['pelvis'])*s.scale
        return ts,s.local(glob),hip
    def local(s,glob):
        return {n:(glob[RIG[n]['parent']].inv()*glob[n]).as_quat() for n in BN[1:]}

# ---------- authored combat poses with IK ----------
def nrm(a): return np.asarray(a,float)/np.linalg.norm(a)
def frame(x,y):   # orthonormal basis with first axis x, second near y
    x=nrm(x); y=np.asarray(y,float); y=nrm(y-x*(x@y)); return np.stack([x,y,np.cross(x,y)],1)
class Author:
    def __init__(s,rt,grip): s.rt=rt; s.J=rt.J; s.grip=grip
    def rest(s,a,b): return s.J[BI[b]]-s.J[BI[a]]
    def limb(s,a,b,c,A,tgt,pole):
        l1=np.linalg.norm(s.rest(a,b)); l2=np.linalg.norm(s.rest(b,c)); d=tgt-A; L=np.linalg.norm(d); L2=min(L,(l1+l2)*.995); d=d/L; x=(l1*l1-l2*l2+L2*L2)/(2*L2); h=math.sqrt(max(l1*l1-x*x,0)); pl=nrm(np.asarray(pole)-d*(np.asarray(pole)@d)); B=A+d*x+pl*h; C=A+d*L2
        r0=s.rest(a,b); r1=s.rest(b,c); ax=np.cross(r0,r1); 
        hinge=nrm(np.cross(B-A,C-B)) if h>1e-4 else nrm(np.cross(d,pl))*-1
        r_ax=s.hinge(a,r0,r1)
        Ra=R.from_matrix(frame(B-A,hinge)@frame(r0,r_ax).T); Rb=R.from_matrix(frame(C-B,hinge)@frame(r1,r_ax).T); return Ra,Rb,C
    def hinge(s,a,r0,r1):
        ax=np.cross(r0,r1); n=np.linalg.norm(ax)/np.linalg.norm(r0)/np.linalg.norm(r1)
        side=1 if a.endswith('_l') else -1
        if a.startswith('thigh'): return np.array([1.,0,0])          # knees bend back
        return nrm(ax) if n>.12 else np.array([0,-side*1.,0])
    def pose(s,p):
        J=s.J; g={'Root':R.identity()}
        hip=J[BI['pelvis']]+np.array(p['hip']); Rp=R.from_euler('YXZ',p['pel'],degrees=True); Rc=R.from_euler('YXZ',p['chest'],degrees=True); g['pelvis']=Rp
        sl=Slerp([0,1],R.concatenate([Rp,Rc])); pos={'pelvis':hip}
        for n,t in (('spine_01',.33),('spine_02',.66),('spine_03',1.)): g[n]=sl(t)
        Rh=R.from_euler('YXZ',p.get('head',[0,0,0]),degrees=True); g['neck_01']=Slerp([0,1],R.concatenate([Rc,Rh]))(.5); g['head']=Rh
        for n in ('spine_01','spine_02','spine_03','neck_01'):
            q=RIG[n]['parent']; pos[n]=pos[q]+g[q].apply(s.rest(q,n))
        for sd in 'lr':
            sg=1 if sd=='l' else -1; h=np.array(p['h'+sd],float)
            sh0=pos['spine_03']+Rc.apply(s.rest('spine_03',f'clavicle_{sd}')); sh=sh0+Rc.apply(s.rest(f'clavicle_{sd}',f'upperarm_{sd}'))
            lift=np.clip((h-sh)[1]*.6,-.1,.5); Rcl=R.from_euler('ZY',[sg*math.degrees(lift)*.8,-sg*np.clip((h-sh)[2],-.3,.5)*22],degrees=True)*Rc; g[f'clavicle_{sd}']=Rcl
            sh=sh0+Rcl.apply(s.rest(f'clavicle_{sd}',f'upperarm_{sd}'))
            pole=p.get('e'+sd,[sg*.6,-.8,-.4]); a,b,c=s.limb(f'upperarm_{sd}',f'lowerarm_{sd}',f'hand_{sd}',sh,h,pole); g[f'upperarm_{sd}']=a; g[f'lowerarm_{sd}']=b
            f0=nrm(s.rest(f'hand_{sd}',f'middle_01_{sd}')); t0=nrm(s.rest(f'pinky_01_{sd}',f'index_01_{sd}'))
            fore=b.apply(nrm(s.rest(f'lowerarm_{sd}',f'hand_{sd}')))
            if 'b'+sd in p:  # blade direction along thumb side
                bl=nrm(p['b'+sd]); g[f'hand_{sd}']=R.from_matrix(frame(bl,fore+1e-3)@frame(t0,f0).T)
            elif 'f'+sd in p: # open hand: finger dir, thumb dir
                g[f'hand_{sd}']=R.from_matrix(frame(nrm(p['f'+sd]),p['t'+sd])@frame(f0,t0).T)
            else: g[f'hand_{sd}']=b
            curl=s.grip if ('b'+sd in p or p.get('fist'+sd)) else None
            for a_ in ('thumb','index','middle','ring','pinky'):
                for k in '123':
                    n=f'{a_}_0{k}_{sd}'; q=RIG[n]['parent']
                    lr=R.from_quat(curl[n]) if curl else R.from_rotvec([0,0,0]); g[n]=g[q]*lr
            hp=hip+Rp.apply(s.rest('pelvis',f'thigh_{sd}')); ft=np.array(p['k'+sd],float); ft[1]+=J[BI['foot_l']][1]
            yaw=p.get('y'+sd,0); fw=R.from_euler('Y',yaw,degrees=True).apply([0,0,1]); a,b,_=s.limb(f'thigh_{sd}',f'calf_{sd}',f'foot_{sd}',hp,ft,fw+np.array([sg*.25,.1,0]))
            g[f'thigh_{sd}']=a; g[f'calf_{sd}']=b; g[f'foot_{sd}']=R.from_euler('YX',[yaw,p.get('p'+sd,0)],degrees=True); g[f'ball_{sd}']=g[f'foot_{sd}']
        return g,hip
    def anim(s,keys,fps=60):
        """keys: list of (time_in_frames, ease, pose dict). Each pose inherits from the last."""
        cur={}; K=[]
        for t,e,p in keys: cur={**cur,**p}; K.append((t,e,dict(cur)))
        T=K[-1][0]; loc={n:[] for n in BN[1:]}; hips=[]
        for f in range(int(T)+1):
            i=0
            while i<len(K)-2 and f>K[i+1][0]: i+=1
            a,b=K[i],K[i+1]; u=np.clip((f-a[0])/(b[0]-a[0]),0,1); e=b[1]
            u={'l':u,'io':u*u*(3-2*u),'in':u*u,'out':1-(1-u)**2,'out3':1-(1-u)**3}[e]; p={}
            for k in b[2]:
                x,y=a[2].get(k,b[2][k]),b[2][k]
                if isinstance(y,(int,bool)) and k.startswith('fist'): p[k]=y; continue
                x=np.array(x,float);y=np.array(y,float)
                if k[0] in 'bft' and k[1:] in('l','r'):
                    x=nrm(x);y=nrm(y); r=swing(x,y); p[k]=R.from_rotvec(r.as_rotvec()*u).apply(x)
                elif k in('hr','hl') and b[2].get('arc',1):
                    # hands travel on arcs around the chest, not straight lines
                    c=np.array([0,1.25,0.]);rx,ry=np.linalg.norm(x-c),np.linalg.norm(y-c); r=swing(x-c,y-c); p[k]=c+nrm(R.from_rotvec(r.as_rotvec()*u).apply(x-c))*(rx+(ry-rx)*u)
                elif k=='arc': continue
                else: p[k]=x+(y-x)*u
            g,h=s.pose(p); hips.append(h)
            for n in BN[1:]: loc[n].append((g[RIG[n]['parent']].inv()*g[n]).as_quat())
        ts=np.arange(int(T)+1)/fps; return ts,{n:np.array(q) for n,q in loc.items()},np.array(hips)

# ---------- GLB ----------
def write(path,parts,J,anims):
    bufs=[];off=0;views=[];acc=[]
    def add(a,ct,ty,tgt=None,mm=False):
        nonlocal off
        a=np.ascontiguousarray(a); b=a.tobytes(); pad=(-len(b))%4; views.append({'buffer':0,'byteOffset':off,'byteLength':len(b),**({'target':tgt} if tgt else {})}); bufs.append(b+b'\0'*pad); off+=len(b)+pad
        d={'bufferView':len(views)-1,'componentType':ct,'count':len(a),'type':ty}
        if mm: d['min']=np.atleast_1d(a.min(0)).tolist(); d['max']=np.atleast_1d(a.max(0)).tolist()
        acc.append(d); return len(acc)-1
    nodes=[{'name':n,'translation':((J[i]-J[PAR[i]]) if PAR[i]>=0 else J[i]).tolist(),'children':[k for k,p in enumerate(PAR) if p==i]} for i,n in enumerate(BN)]
    for n in nodes:
        if not n['children']: del n['children']
    ibm=np.tile(np.eye(4,dtype='f4'),(len(BN),1,1)); ibm[:,3,:3]=-J
    skin_={'joints':list(range(len(BN))),'inverseBindMatrices':add(ibm.reshape(-1,16).astype('f4'),5126,'MAT4'),'skeleton':0}
    meshes=[];mats=[];sk=[]
    for p in parts:
        v=np.concatenate(p.v).astype('f4');n=np.concatenate(p.n);n=(n/(np.linalg.norm(n,axis=1,keepdims=True)+1e-9)).astype('f4');uv=np.concatenate(p.uv).astype('f4');w=np.concatenate(p.w);idx=np.concatenate(p.i).astype('<u4');c=np.concatenate(p.c).astype('f4')
        top=np.argsort(-w,1)[:,:4]; ww=np.take_along_axis(w,top,1); z=ww.sum(1)<1e-6; ww[z]=[1,0,0,0]; top[z,0]=BI['spine_03']; ww/=ww.sum(1,keepdims=True)
        at={'POSITION':add(v,5126,'VEC3',34962,True),'NORMAL':add(n,5126,'VEC3',34962),'TEXCOORD_0':add(uv,5126,'VEC2',34962),'COLOR_0':add(c,5126,'VEC4',34962),'JOINTS_0':add(top.astype('<u2'),5123,'VEC4',34962),'WEIGHTS_0':add(ww.astype('f4'),5126,'VEC4',34962)}
        mats.append({'name':p.name,'doubleSided':p.name.startswith('hair')})
        meshes.append({'name':p.name,'primitives':[{'attributes':at,'indices':add(idx,5125,'SCALAR',34963),'material':len(mats)-1}]}); nodes.append({'name':p.name,'mesh':len(meshes)-1,'skin':0}); sk.append(len(nodes)-1)
        print('  ',p.name,len(v),'verts',len(idx)//3,'tris')
    A=[]
    for name,(ts,loc,hip) in anims.items():
        t=add(ts.astype('f4'),5126,'SCALAR',None,True); S=[];C=[]
        for n in BN[1:]:
            q=loc[n].copy(); 
            for k in range(1,len(q)):
                if q[k]@q[k-1]<0: q[k]*=-1
            if np.abs(q-q[0]).max()<1e-4 and n not in('pelvis',): tt=add(np.array([0],'f4'),5126,'SCALAR',None,True); q=q[:1]
            else: tt=t
            S.append({'input':tt,'output':add(q.astype('f4'),5126,'VEC4')}); C.append({'sampler':len(S)-1,'target':{'node':BI[n],'path':'rotation'}})
        S.append({'input':t,'output':add(hip.astype('f4'),5126,'VEC3')}); C.append({'sampler':len(S)-1,'target':{'node':BI['pelvis'],'path':'translation'}})
        A.append({'name':name,'samplers':S,'channels':C})
    nodes.append({'name':'Body','children':[0]+sk})
    g={'asset':{'version':'2.0'},'scene':0,'scenes':[{'nodes':[len(nodes)-1]}],'nodes':nodes,'meshes':meshes,'materials':mats,'skins':[skin_],'accessors':acc,'bufferViews':views,'buffers':[{'byteLength':off}]}
    if A: g['animations']=A
    j=json.dumps(g,separators=(',',':')).encode(); j+=b' '*((-len(j))%4); b=b''.join(bufs)
    open(path,'wb').write(struct.pack('<4sII',b'glTF',2,28+len(j)+len(b))+struct.pack('<I4s',len(j),b'JSON')+j+struct.pack('<I4s',len(b),b'BIN\0')+b); print(path,os.path.getsize(path)//1024,'KB')

# ---------- dress a body ----------
def dress(v,kind):
    J=joints(v); dom=WM.argmax(1); bn=np.array(BN)[dom]; has=WM.sum(1)>0
    def of(*k): return has&np.array([any(b.startswith(x) for x in k) for b in bn])
    y=v[:,1]; kn=J[BI['calf_l']][1]; an=J[BI['foot_l']][1]; nk=J[BI['neck_01']][1]; wa=J[BI['spine_01']][1]; hp=J[BI['thigh_l']][1]
    tor=of('spine','pelvis','clavicle'); arm=of('upperarm'); fa=of('lowerarm'); leg=of('thigh','calf','pelvis'); foot=of('foot','ball')
    T='helper-tights'; P=[]
    el=J[BI['lowerarm_l']]; wr=J[BI['hand_l']]; tt=np.clip(((np.abs(v)*[1,0,0]+v*[0,1,1]-el)@(wr-el))/((wr-el)@(wr-el)),0,1)
    neck=(y<nk+.035)|~of('neck','head')
    shirt=(tor|arm|(fa&(tt<.97))|(of('neck')&(y<nk+.035)))&(y>hp-.06)
    if kind in('hero','man','guard'):
        P.append(shell('shirt',v,T,shirt,.013,wrinkle=.0045,wf=75,seed=3))
        P.append(shell('trousers',v,T,(leg)&(y>an+.05)&(y<wa+.06),lambda u:.013+.012*np.clip((y[u]-kn)/(hp-kn),0,1)*(y[u]<hp),wrinkle=.005,wf=65,seed=5))
        bt=(of('calf')&(y<kn-.05))|foot
        P.append(shell('boots',v,T,bt,lambda u:np.where(y[u]<an-.02,.012,.02)+.006*(y[u]>kn-.09),wrinkle=.003,wf=80,seed=8))
        for i in P[-1:]:
            i.v[0][:,1]=np.maximum(i.v[0][:,1],0.0)
        P.append(shell('bracers',v,T,fa&(tt>.28)&(tt<.93),.021,wrinkle=.0015,seed=4))
        ves=tor&(y>wa-.12)&(np.abs(v[:,0])<J[BI['upperarm_l']][0]+.012)&(y<nk+.0)
        P.append(shell('jerkin',v,T,ves,.026,wrinkle=.0035,wf=50,seed=9))
        sk=np.zeros(len(v),bool); g=grp('helper-skirt'); sy=v[g][:,1]; sk[g]=(sy>kn+.13)
        wm=WM.copy(); 
        P.append(shell('skirt',v,'helper-skirt',sk,.012,wrinkle=.007,wf=45,seed=12))
        bl=tor&(np.abs(y-(wa+.015))<.032); P.append(shell('belt',v,T,bl,.036,uvs=3,seed=2))
        if kind=='guard':
            P.append(shell('plate',v,T,tor&(y>wa+.05)&(y<nk+.01),.042,uvs=1.6,seed=5))
            P.append(shell('pauldrons',v,T,(arm|of('clavicle'))&(np.abs(v[:,0])>J[BI['upperarm_l']][0]-.03)&(y>el[1]+.11),.045,uvs=1.6,seed=6))
            P.append(shell('greaves',v,T,of('calf')&(y>an+.06)&(y<kn-.02),.032,uvs=1.6,seed=7))
    else:
        P.append(shell('shirt',v,T,shirt,.011,wrinkle=.004,wf=75,seed=3))
        P.append(shell('jerkin',v,T,tor&(y>wa-.04)&(y<nk-.07)&(np.abs(v[:,0])<J[BI['upperarm_l']][0]-.01),.02,wrinkle=.003,seed=9))
        sk=np.zeros(len(v),bool); g=grp('helper-skirt'); sk[g]=True; P.append(shell('skirt',v,'helper-skirt',sk,.012,wrinkle=.01,wf=40,seed=12))
        P.append(shell('boots',v,T,foot|(of('calf')&(y<an+.15)),.014,seed=8)); P[-1].v[0][:,1]=np.maximum(P[-1].v[0][:,1],0)
    cover=(tor|leg|foot|arm|(fa&(tt<.88)))&~of('hand')&(y<nk-.03)
    P=[skin(v,cover),eyes(v),brows(v)]+P
    return J,P
def ground(v):
    b=np.concatenate([grp('body')]); v=v.copy(); v[:,1]-=v[grp('helper-tights')][:,1].min()-.012; return v

HAIR={'hair_short':dict(count=1500,len=.085,w=.016,mess=.33,part=.1,fwd=.9,back=.35,lift=.75,grav=.7,cap=.007,fringe=.95),
 'hair_swept':dict(count=1300,len=.1,w=.017,mess=.16,part=.0,fwd=-1.6,back=.9,lift=.9,grav=.2,cap=.007),
 'hair_long':dict(count=1700,len=.2,w=.019,mess=.14,part=.0,fwd=.25,back=.4,lift=.45,grav=1.6,cap=.007,fringe=.5),
 'hair_tied':dict(count=1100,len=.11,w=.018,mess=.1,part=0,fwd=0,back=1,lift=.15,grav=.1,cap=.006,tie=True)}
if __name__=='__main__':
    os.makedirs(OUT,exist_ok=True)
    v=ground(body('male',{'averagemuscle-averageweight':.45,'maxmuscle-minweight':.2,'averagemuscle-minweight':.35}))
    print('height',v[grp('body')][:,1].max()); J,P=dress(v,'hero'); 
    for n,s in HAIR.items(): P.append(hair(v,s,n))
    rt=Retarget(J); AN={}
    for n,m in {'idle':'Idle_Loop','talk':'Idle_Talking_Loop','walk':'Walk_Loop','jog':'Jog_Fwd_Loop','sprint':'Sprint_Loop','roll':'Roll','hit':'Hit_Chest','death':'Death01','ready':'Sword_Idle','ual_slash':'Sword_Attack','jab':'Punch_Jab','sit':'Sitting_Idle_Loop','interact':'Interact','fix':'Fixing_Kneeling','cast_loop':'Spell_Simple_Idle_Loop','jump':'Jump_Loop','stroll':'Walk_Formal_Loop','torch':'Idle_Torch_Loop'}.items(): AN[n]=rt.run(m)
    grip={k:q[0] for k,q in AN['ready'][1].items() if k[:-5] in('thumb','index','middle','ring','pinky')}
    for k in list(grip):
        if k.endswith('_l'):   # mirror right grip to the left hand
            q=grip[k[:-1]+'r'].copy(); q[1]*=-1; q[2]*=-1; grip[k]=q
    A=Author(rt,grip); H=A.anim
    G=dict(hip=[0,-.09,0],pel=[-25,4,0],chest=[-20,8,0],head=[0,2,0],kl=[.12,0,.24],kr=[-.16,0,-.22],yl=5,yr=-50,pl=0,pr=0,hr=[-.25,1.02,.3],br=[.12,.75,.65],hl=[.24,1.08,.24],fistl=True,er=[-.5,-.8,-.3])
    AN['guard']=H([(0,'io',G),(40,'io',{'hip':[0,-.1,0],'hr':[-.25,1.01,.3],'chest':[-20,9.5,0]}),(80,'io',G)])
    # Light 1: high right to low left, 9/4/16
    AN['light1']=H([(0,'io',G),(8,'out',dict(hip=[0,-.08,-.04],pel=[-45,2,0],chest=[-62,-4,0],hr=[-.42,1.62,-.12],br=[-.35,.6,-.72],hl=[.2,1.25,.38],kl=[.12,0,.34])),(13,'l',dict(hip=[0,-.18,.12],pel=[20,8,0],chest=[48,16,0],hr=[.34,.92,.42],br=[.72,-.45,.5],hl=[.34,1.1,-.12],kl=[.13,0,.46],kr=[-.16,0,-.28])),(18,'out',dict(chest=[56,18,0],hr=[.44,.86,.2],br=[.9,-.35,-.25])),(32,'io',G)])
    # Light 2: backhand left to right
    AN['light2']=H([(0,'io',dict(G,hip=[0,-.15,.1],pel=[18,8,0],chest=[48,12,0],hr=[.36,1.0,.26],br=[.95,-.1,-.2],hl=[.3,1.15,-.08],kl=[.13,0,.42],kr=[-.16,0,-.28])),(7,'out',dict(chest=[62,6,0],hr=[.38,1.22,.1],br=[.75,.25,-.6])),(12,'l',dict(hip=[0,-.17,.16],pel=[-22,8,0],chest=[-42,8,0],hr=[-.52,1.18,.34],br=[-.85,.1,.45],hl=[.42,1.15,-.1])),(17,'out',dict(chest=[-56,6,0],hr=[-.62,1.12,.02],br=[-.8,.1,-.6])),(31,'io',G)])
    # Light 3: overhead, lunging, down the centre
    AN['light3']=H([(0,'io',G),(10,'out',dict(hip=[0,-.02,-.02],pel=[-20,-6,0],chest=[-30,-16,0],hr=[-.12,1.92,-.08],br=[.05,.35,-.95],hl=[.02,1.86,-.02],bl=[.05,.35,-.95],el=[.8,.1,.4],er=[-.8,.1,.4],kl=[.12,.12,.4],pl=-15)),(16,'l',dict(hip=[0,-.32,.26],pel=[5,18,0],chest=[8,34,0],hr=[-.03,.74,.72],br=[.02,-.45,.9],hl=[.05,.7,.62],bl=[.02,-.45,.9],el=[.6,-.7,-.2],er=[-.6,-.7,-.2],kl=[.14,0,.66],pl=0,kr=[-.17,0,-.42],pr=28)),(24,'out',dict(hip=[0,-.34,.27],chest=[8,38,0])),(39,'io',{k:x for k,x in G.items()}|dict(hl=[.24,1.08,.24],bl=[.2,.8,.5]))])
    # Heavy: full turning cut
    AN['heavy']=H([(0,'io',G),(16,'io',dict(hip=[0,-.24,-.1],pel=[-70,10,0],chest=[-105,14,0],head=[-30,4,0],hr=[-.5,.88,-.36],br=[-.35,-.1,-.93],hl=[-.12,1.02,.3],kl=[.1,0,.26],kr=[-.2,0,-.36])),(20,'in',dict(hip=[0,-.24,.05],pel=[0,10,0],chest=[-30,10,0],head=[0,4,0],hr=[-.45,1.05,.45],br=[-.6,.05,.8],hl=[.4,1.1,.1],kl=[.14,0,.45])),(24,'l',dict(pel=[45,8,0],chest=[72,6,0],head=[30,0,0],hr=[.5,1.32,.32],br=[.95,.25,-.1],hl=[.4,1.1,-.3])),(32,'out',dict(pel=[52,6,0],chest=[92,2,0],hr=[.42,1.5,-.12],br=[.5,.45,-.75])),(52,'io',G)])
    # Rising crescent
    AN['crescent']=H([(0,'io',G),(11,'io',dict(hip=[0,-.34,-.06],pel=[25,16,0],chest=[62,30,0],head=[10,-6,0],hr=[.42,.66,-.02],br=[.75,-.3,-.6],hl=[.3,.9,-.15],kl=[.13,0,.38],kr=[-.17,0,-.36])),(17,'l',dict(hip=[0,-.02,.14],pel=[-28,-2,0],chest=[-52,-10,0],hr=[-.46,1.72,.34],br=[-.45,.85,.3],hl=[.52,1.2,.05],kl=[.13,0,.42])),(26,'out',dict(chest=[-66,-14,0],hr=[-.56,1.8,.05],br=[-.5,.7,-.5])),(42,'io',G)])
    AN['kick']=H([(0,'io',G),(7,'out',dict(hip=[0,-.03,-.02],pel=[-10,-8,0],chest=[-15,-12,0],kr=[-.08,.55,.18],pr=20,hr=[-.42,1.0,.05],hl=[.36,1.15,.2])),(11,'l',dict(pel=[14,-14,0],chest=[-10,-18,0],kr=[-.04,.82,.86],pr=-45,yr=0)),(15,'out',dict(kr=[-.05,.8,.8])),(26,'io',G)])
    AN['palm']=H([(0,'io',G),(5,'out',dict(chest=[30,4,0],hl=[.26,1.12,.02],fl=[0,.6,.8],tl=[1,0,0],fistl=False)),(9,'l',dict(hip=[0,-.14,.16],pel=[-35,8,0],chest=[-52,10,0],hl=[.0,1.32,.66],fl=[0,.95,.3],tl=[-1,0,0],kl=[.13,0,.44],hr=[-.45,.98,-.06])),(21,'io',{k:x for k,x in G.items()})])
    WD=dict(hip=[0,-.2,-.04],pel=[-18,6,0],chest=[-30,8,0],hl=[.08,1.36,.52],fl=[0,.9,.4],tl=[-1,0,0],fistl=False,hr=[-.4,1.02,.1],br=[-.2,.5,.84],kl=[.16,0,.3],kr=[-.2,0,-.32])
    AN['ward']=H([(0,'io',dict(G,fistl=False,fl=[0,.6,.8],tl=[-1,0,0])),(5,'out',WD),(30,'io',dict(hip=[0,-.21,-.04])),(56,'io',WD)])
    AN['cast']=H([(0,'io',dict(G,fistl=False,fl=[0,.6,.8],tl=[-.6,.6,0])),(14,'io',dict(hip=[0,-.16,-.1],pel=[-50,4,0],chest=[-78,2,0],hl=[-.05,1.25,.12],hr=[-.42,1.12,-.22],br=[-.2,.75,-.6],kr=[-.18,0,-.34])),(20,'in',dict(hip=[0,-.24,.14],pel=[10,10,0],chest=[22,12,0],hl=[.16,1.36,.62],fl=[0,.75,.65],hr=[-.26,1.3,.52],br=[0,.35,.94],kl=[.14,0,.5])),(50,'l',dict(hip=[0,-.25,.15],hl=[.16,1.37,.64])),(74,'io',{k:x for k,x in G.items()})])
    AN['surge']=H([(0,'io',dict(G,fistl=False,fl=[0,.6,.8],tl=[1,0,0])),(26,'io',dict(hip=[0,-.14,0],pel=[0,8,0],chest=[0,24,0],head=[0,26,0],hl=[.16,1.0,.3],hr=[-.16,1.0,.3],br=[.1,-.8,.5],kl=[.12,0,.06],kr=[-.12,0,-.04],yl=12,yr=-12)),(42,'io',dict(hip=[0,.03,0],pel=[0,-3,0],chest=[0,-12,0],head=[0,-28,0],hl=[.52,1.34,.2],fl=[.6,.75,.25],tl=[.7,-.6,-.2],hr=[-.52,1.34,.2],br=[-.35,-.85,.3],pl=16,pr=16,kl=[.1,.05,.04],kr=[-.1,.05,-.04])),(72,'io',dict(hl=[.55,1.42,.16],hr=[-.55,1.42,.16],hip=[0,.045,0])),(102,'io',dict(hl=[.52,1.34,.2],hr=[-.52,1.34,.2])),(122,'io',{k:x for k,x in G.items()})])
    t0=nrm(J[BI['index_01_r']]-J[BI['pinky_01_r']]); f0=nrm(J[BI['middle_01_r']]-J[BI['hand_r']]); y=nrm(t0+f0*.12); z=nrm(f0-y*(f0@y)); x=np.cross(y,z)
    palm=(J[BI['index_01_r']]+J[BI['pinky_01_r']])/2-J[BI['hand_r']]
    nrmP=np.cross(f0,t0); 
    side=np.sign((J[BI['middle_02_r']]-J[BI['middle_01_r']])@nrmP) or 1
    json.dump({'grip_origin':(palm*.86+nrmP*side*.028).tolist(),'x':x.tolist(),'y':y.tolist(),'z':z.tolist()},open(f'{OUT}/grip.json','w'))
    write(f'{OUT}/hero.glb',P,J,AN)
    v=ground(body('male',{'averagemuscle-maxweight':.35,'averagemuscle-averageweight':.65})); J,P=dress(v,'guard'); P.append(hair(v,dict(HAIR['hair_swept'],count=700),'hair_swept')); P.append(hair(v,dict(HAIR['hair_short'],count=700),'hair_short')); write(f'{OUT}/folk_m.glb',P,J,{})
    v=ground(body('female',{'averagemuscle-averageweight':1.})); J,P=dress(v,'woman'); P.append(hair(v,dict(HAIR['hair_tied'],count=700),'hair_tied')); P.append(hair(v,dict(HAIR['hair_long'],count=900,len=.24),'hair_long')); write(f'{OUT}/folk_f.glb',P,J,{})
