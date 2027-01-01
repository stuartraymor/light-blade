"""Builds trees, monsters, weapons and generated textures. Usage: build_nature.py <cc0 dir> <assets dir>"""
import sys, os, json, struct, math
import numpy as np
from PIL import Image, ImageFilter, ImageDraw
CC,OUT=sys.argv[1:3]; TX=f'{OUT}/tex'; MD=f'{OUT}/models'
rng=np.random.default_rng(11)
def nrm(a): return a/(np.linalg.norm(a,axis=-1,keepdims=True)+1e-9)
class Mesh:
    def __init__(s): s.S={}
    def add(s,mat,v,uv,idx,n=None,c=None):
        v=np.asarray(v,float); idx=np.asarray(idx).reshape(-1,3)
        if n is None:
            n=np.zeros_like(v); f=np.cross(v[idx[:,1]]-v[idx[:,0]],v[idx[:,2]]-v[idx[:,0]])
            for k in range(3): np.add.at(n,idx[:,k],f)
        S=s.S.setdefault(mat,dict(v=[],n=[],u=[],i=[],c=[],o=0)); S['v'].append(v);S['n'].append(nrm(n));S['u'].append(np.asarray(uv,float));S['i'].append(idx+S['o']);S['o']+=len(v)
        S['c'].append(np.ones((len(v),4)) if c is None else np.asarray(c,float))
def write(path,items):
    """items: {node name: Mesh}"""
    bufs=[];off=0;views=[];acc=[];mats=[];mi={};meshes=[];nodes=[]
    def add(a,ct,ty,mm=False):
        nonlocal off
        b=np.ascontiguousarray(a).tobytes(); b+=b'\0'*((-len(b))%4); views.append(dict(buffer=0,byteOffset=off,byteLength=len(b))); bufs.append(b); off+=len(b)
        d=dict(bufferView=len(views)-1,componentType=ct,count=len(a),type=ty)
        if mm: d['min']=a.min(0).tolist(); d['max']=a.max(0).tolist()
        acc.append(d); return len(acc)-1
    tot=0
    for name,m in items.items():
        pr=[]
        for mat,S in m.S.items():
            if mat not in mi: mi[mat]=len(mats); mats.append(dict(name=mat))
            v=np.concatenate(S['v']).astype('f4'); idx=np.concatenate(S['i']); tot+=len(idx)
            pr.append(dict(attributes=dict(POSITION=add(v,5126,'VEC3',True),NORMAL=add(np.concatenate(S['n']).astype('f4'),5126,'VEC3'),TEXCOORD_0=add(np.concatenate(S['u']).astype('f4'),5126,'VEC2'),COLOR_0=add(np.concatenate(S['c']).astype('f4'),5126,'VEC4')),indices=add(idx.reshape(-1).astype('<u4'),5125,'SCALAR'),material=mi[mat]))
        meshes.append(dict(name=name,primitives=pr)); nodes.append(dict(name=name,mesh=len(meshes)-1))
    g=dict(asset=dict(version='2.0'),scene=0,scenes=[dict(nodes=list(range(len(nodes))))],nodes=nodes,meshes=meshes,materials=mats,accessors=acc,bufferViews=views,buffers=[dict(byteLength=off)])
    j=json.dumps(g,separators=(',',':')).encode(); j+=b' '*((-len(j))%4); b=b''.join(bufs)
    open(path,'wb').write(struct.pack('<4sII',b'glTF',2,28+len(j)+len(b))+struct.pack('<I4s',len(j),b'JSON')+j+struct.pack('<I4s',len(b),b'BIN\0')+b); print(os.path.basename(path),tot,'tris',os.path.getsize(path)//1024,'KB')

def frames(P):
    T=nrm(np.gradient(P,axis=0)); u=np.array([1.,0,0]) if abs(T[0][0])<.8 else np.array([0,0,1.]); U=[]
    for t in T: u=u-t*(u@t); u=u/np.linalg.norm(u); U.append(u.copy())
    U=np.array(U); return T,U,np.cross(T,U)
def tube(m,mat,P,rad,sides=12,uvs=(1,1),bump=None,cap=False,col=None):
    """rad: array per ring, or function(ring, angles)->radii"""
    P=np.asarray(P,float); T,U,B=frames(P); a=np.linspace(0,2*math.pi,sides+1); L=np.concatenate([[0],np.cumsum(np.linalg.norm(np.diff(P,axis=0),axis=1))]); V=[];UV=[];C=[]
    for k in range(len(P)):
        r=rad(k,a) if callable(rad) else np.full(sides+1,rad[k])
        if bump: r=r+bump(P[k],a)
        V.append(P[k]+(U[k]*np.cos(a)[:,None]+B[k]*np.sin(a)[:,None])*r[:,None]); UV.append(np.stack([a/(2*math.pi)*uvs[0],np.full(sides+1,-L[k]*uvs[1])],1))
        if col is not None: C.append(np.tile(col(k),(sides+1,1)))
    V=np.concatenate(V);UV=np.concatenate(UV); I=[]
    for k in range(len(P)-1):
        o=k*(sides+1)
        for j in range(sides): I+=[[o+j,o+j+1,o+j+sides+1],[o+j+1,o+j+sides+2,o+j+sides+1]]
    n=np.zeros_like(V); I=np.array(I); f=np.cross(V[I[:,1]]-V[I[:,0]],V[I[:,2]]-V[I[:,0]])
    for k in range(3): np.add.at(n,I[:,k],f)
    for k in range(len(P)): o=k*(sides+1); s=n[o]+n[o+sides]; n[o]=s;n[o+sides]=s
    if (n[0]@(V[0]-P[0]))<0: I=I[:,[0,2,1]]; n=-n
    m.add(mat,V,UV,I,n,np.concatenate(C) if col is not None else None)
def ell(m,mat,c,r,seg=24,rings=16,bump=None,uvs=3,squash=None):
    V=[];UV=[];I=[]
    for i in range(rings+1):
        t=math.pi*i/rings
        for j in range(seg+1):
            p=2*math.pi*j/seg; d=np.array([math.sin(t)*math.cos(p),math.cos(t),math.sin(t)*math.sin(p)]); k=1+(bump(d) if bump else 0); q=d*k*np.array(r)
            if squash: q=squash(q)
            V.append(np.array(c)+q); UV.append([j/seg*uvs,i/rings*uvs])
    for i in range(rings):
        for j in range(seg): o=i*(seg+1)+j; I+=[[o,o+1,o+seg+1],[o+1,o+seg+2,o+seg+1]]
    m.add(mat,V,UV,I)
def snoise(seed,f,n=6):
    r=np.random.default_rng(seed); D=nrm(r.normal(size=(n,3))); A=r.uniform(0,6.28,n); K=f*r.uniform(.6,1.8,n)
    return lambda p: float(np.sum(np.sin((D@p)*K+A)))/n*1.6

# ---------- foliage cards ----------
def cut(path,box,lo=22,hi=48):
    im=np.asarray(Image.open(path).convert('RGB')).astype(float); h,w=im.shape[:2]; x0,y0,x1,y1=[int(round(b*w)) for b in box]; im=im[y0:y1,x0:x1]; a=np.clip((im.max(2)-lo)/(hi-lo),0,1)
    ys,xs=np.where(a>.5); im=im[ys.min():ys.max()+1,xs.min():xs.max()+1]; a=a[ys.min():ys.max()+1,xs.min():xs.max()+1]
    return Image.fromarray(np.dstack([im,a*255]).astype('u1'),'RGBA')
def paste(dst,src,x,y,ang,scale,shade=1.,anchor=(.5,1.)):
    s=src.resize((max(2,int(src.width*scale)),max(2,int(src.height*scale))),Image.LANCZOS); d=int(2*math.hypot(*s.size))+2; c=Image.new('RGBA',(d,d)); c.paste(s,(int(d/2-s.width*anchor[0]),int(d/2-s.height*anchor[1]))); c=c.rotate(ang,Image.BICUBIC)
    if shade!=1: a=np.asarray(c).astype(float); a[...,:3]*=shade; c=Image.fromarray(np.clip(a,0,255).astype('u1'),'RGBA')
    x,y=int(x-d/2),int(y-d/2); t=Image.new('RGBA',dst.size); t.paste(c,(x,y)); dst.alpha_composite(t)
def save_card(im,name):
    a=np.asarray(im).astype(float); al=a[...,3:]/255; rgb=a[...,:3]; f=Image.fromarray((rgb*al).astype('u1')); w=Image.fromarray((al[...,0]*255).astype('u1')); acc=rgb*al; aw=al.copy()
    for r in (4,16,64):
        b=np.asarray(f.filter(ImageFilter.GaussianBlur(r))).astype(float); bw=np.asarray(w.filter(ImageFilter.GaussianBlur(r))).astype(float)[...,None]/255; k=np.clip(1-aw,0,1); acc+=b*k; aw+=bw*k
    rgb=acc/np.maximum(aw,1e-3); Image.fromarray(np.dstack([np.clip(rgb,0,255),a[...,3]]).astype('u1'),'RGBA').save(f'{TX}/{name}.png')
FS=f'{CC}/polyhaven-models-nature/fir_sapling_medium/1k/textures/fir_sapling_medium_twigs_diff_1k.jpg'
IS=f'{CC}/polyhaven-models-nature-2/island_tree_01/1k/textures/island_tree_01_leaves_diff_1k.jpg'
GR=f'{CC}/polyhaven-models-nature-2/grass_medium_02/1k/textures/grass_medium_02_diff_1k.jpg'
def cards():
    tw=[cut(FS,b) for b in ((.32,.4,.64,.79),(.64,.44,.95,.84),(.64,.03,.95,.39),(.18,.03,.43,.33))]
    im=Image.new('RGBA',(512,512)); d=ImageDraw.Draw(im); d.line([(256,511),(256,40)],fill=(58,44,32,255),width=7)
    for t in np.linspace(0,1,26):
        y=490-t*430; s=(1-t)**.8*.95+.28
        for e in (-1,1): paste(im,tw[rng.integers(4)],256,y,-e*rng.uniform(48,72)*(1-.35*t),s*rng.uniform(.62,.85),rng.uniform(.7,1.1))
    paste(im,tw[0],256,90,0,.35); save_card(im,'card_fir')
    lv=[cut(IS,b,30,60) for b in ((.0,.02,.15,.40),(.155,.02,.345,.39),(.35,.02,.48,.37),(.5,.02,.65,.37),(.67,.02,.82,.41),(.0,.62,.19,.98),(.2,.57,.37,1.),(.4,.6,.57,.98))]
    im=Image.new('RGBA',(512,512)); d=ImageDraw.Draw(im)
    ends=[]
    for a in np.linspace(-75,75,9):
        L=rng.uniform(300,450)*(1-.25*abs(a)/75); x=256+math.sin(math.radians(a))*L*.62; y=505-math.cos(math.radians(a))*L; d.line([(256,511),((256+x)/2+rng.normal(0,14),(505+y)/2),(x,y)],fill=(50,40,28,255),width=4); ends.append((x,y,a))
    for k in range(230):
        x,y,a=ends[rng.integers(len(ends))]; t=rng.uniform(.28,1.02); px=256+(x-256)*t+rng.normal(0,13); py=505+(y-505)*t+rng.normal(0,13)
        q=np.asarray(lv[rng.integers(len(lv))]).copy(); paste(im,Image.fromarray(q),px,py,-a+rng.normal(0,55),rng.uniform(.12,.2),.45+.6*k/230)
    a=np.asarray(im).astype(float); a[...,0]*=.62; a[...,1]*=.74; a[...,2]*=.6; save_card(Image.fromarray(a.astype('u1'),'RGBA'),'card_leaf')
    bl=[cut(GR,b,26,50) for b in ((.02,.02,.17,.95),(.17,.17,.29,.97),(.35,.22,.42,.75),(.66,.16,.79,.9),(.85,.02,.99,.98))]
    for nm,tint,num in (('card_grass',(.62,.72,.5),46),('card_wheat',(1.02,.93,.68),54)):
        im=Image.new('RGBA',(512,512))
        for k in range(num):
            b=bl[rng.integers(len(bl))]; H=rng.uniform(190,430)*(1 if nm=='card_grass' else 1.05); paste(im,b,rng.uniform(70,442),512,rng.normal(0,15),H/b.height,.5+.6*k/num)
            if nm=='card_wheat' and k%2==0:
                x=rng.uniform(80,430); top=512-rng.uniform(330,440); lean=rng.normal(0,25); d=ImageDraw.Draw(im); d.line([(x,512),(x+lean*.5,(512+top)/2),(x+lean,top)],fill=(176,140,80,255),width=3)
                for q in range(16):
                    yy=top+q*4.6; c=int(rng.uniform(170,220)); 
                    for e in(-1,1): d.ellipse([x+lean+e*4-4,yy-6,x+lean+e*4+4,yy+5],fill=(c,int(c*.8),int(c*.55),255)); d.line([(x+lean+e*4,yy-3),(x+lean+e*13,yy-26)],fill=(196,160,96,190),width=1)
        a=np.asarray(im).astype(float); a[...,:3]*=np.array(tint); save_card(Image.fromarray(np.clip(a,0,255).astype('u1'),'RGBA'),nm)
def card(m,mat,p,d,up,w,h,c0,bend=.18,cent=None,shade=1.):
    """Three-segment bent quad, both-sided material, normals blown outward from the crown centre."""
    d=nrm(d); s=nrm(np.cross(d,up)); V=[];UV=[]; q=p.copy(); nn=np.cross(s,d)
    for k in range(4):
        t=k/3
        for e in(-1,1): V.append(p+d*h*t+s*w*.5*e-np.array([0,1.,0])*bend*h*t*t); UV.append([.5+.5*e,1-t])
    V=np.array(V); N=nrm(V-c0)*.75+np.sign(nn[1]+1e-6)*nn*.35; I=[]
    for k in range(3): o=k*2; I+=[[o,o+1,o+2],[o+1,o+3,o+2]]
    m.add(mat,V,UV,I,N,np.tile([shade,shade,shade,1],(8,1))*np.repeat(np.array([[.0,0,0,0]]),8,0)+np.array([[shade,shade,shade,k//2/3] for k in range(8)]))
def buttress(seed,R,lobes,flare,twist=0):
    r=np.random.default_rng(seed); A=np.sort(r.uniform(0,2*math.pi,lobes)); S=r.uniform(.6,1.3,lobes); W=r.uniform(4,9,lobes)
    def f(h,a):
        out=np.ones_like(a)
        for A_,S_,W_ in zip(A,S,W): out=out+S_*flare*np.exp(-h/1.15)*np.exp(W_*(np.cos(a-A_-twist*h)-1))
        out=out+.09*np.sin(a*3+h*.7+seed)+.05*np.sin(a*7-h*1.1)+.03*np.sin(a*13+h*2.3)
        return R*out
    return f,A,S
def oak(seed):
    r=np.random.default_rng(seed); m=Mesh(); H=r.uniform(8,11); R=r.uniform(.6,.95); f,A,S=buttress(seed,R,7,1.5,.12)
    hs=np.concatenate([np.linspace(-.4,2.5,11),np.linspace(3,H,12)]); lean=r.normal(0,.5,2); P=np.stack([lean[0]*(hs/H)**2+.18*np.sin(hs*.9+seed),hs,lean[1]*(hs/H)**2+.18*np.cos(hs*.7+seed)],1)
    tube(m,'bark_oak',P,lambda k,a:f(max(hs[k],0),a)*(1-.45*max(hs[k],0)/H),40,(4,.45))
    for A_,S_ in zip(A,S):      # surface roots
        n=9; L=r.uniform(2,4.2)*S_; q=[];ang=A_; p=np.array([math.cos(ang),0,math.sin(ang)])*R*1.4
        for k in range(n): t=k/(n-1); q.append([p[0],.24*(1-t)**1.2-.12*t+.06*math.sin(k*1.7),p[2]]); ang+=r.normal(0,.28); p=p+np.array([math.cos(ang),0,math.sin(ang)])*L/n
        tube(m,'bark_oak',q,np.linspace(.27,.03,n)*S_,9,(1,.45))
    tips=[]
    def branch(p,d,L,R0,lv):
        n=7 if lv<2 else 5; q=[p]; dd=nrm(d)
        for k in range(n-1): dd=nrm(dd+r.normal(0,.2,3)+np.array([0,.06 if lv else .1,0])); p=p+dd*L/(n-1); q.append(p)
        q=np.array(q); tube(m,'bark_oak',q,np.linspace(R0,R0*.4,n),max(5,12-lv*3),(max(1,3-lv),.45))
        if lv<2:
            for j in range(3 if lv==0 else 3): i=r.integers(2,n); branch(q[i],nrm(q[i]-q[i-1])+r.normal(0,.75,3)+np.array([0,.15,0]),L*r.uniform(.5,.7),R0*.45,lv+1)
        else: tips.append((q[-1],dd)); tips.append((q[2],dd))
        if lv==1: tips.append((q[-1],dd))
    top=P[-1]
    for j in range(6): i=r.integers(14,23); a=j*1.05+r.uniform(-.3,.3); branch(P[i],np.array([math.cos(a),r.uniform(.25,.9),math.sin(a)]),r.uniform(5,7.5),R*.38,0)
    c0=np.mean([t[0] for t in tips],0)-np.array([0,2.,0])
    for p,d in tips:
        for k in range(3): dd=nrm(nrm(p-c0)*.8+r.normal(0,.6,3)+np.array([0,-.1,0])); s=r.uniform(1.7,2.9); card(m,'leaf',p-dd*.3,dd,nrm(r.normal(size=3)+[0,1.5,0]),s,s,c0,.2,shade=r.uniform(.65,1.1))
    # hanging moss
    for k in range(26): p,_=tips[r.integers(len(tips))]; card(m,'moss',p+r.normal(0,.6,3),np.array([0,-1.,0]),nrm(r.normal(size=3)*[1,0,1]),.7,r.uniform(1,2.4),c0,0,shade=.6)
    return m
def fir(seed):
    r=np.random.default_rng(seed); m=Mesh(); H=r.uniform(21,28); R=r.uniform(.42,.72); f,A,S=buttress(seed+50,R,6,.75)
    hs=np.concatenate([np.linspace(-.4,2.2,8),np.linspace(3.2,H,12)]); P=np.stack([.12*np.sin(hs*.3+seed),hs,.12*np.cos(hs*.25)],1); tube(m,'bark_fir',P,lambda k,a:f(max(hs[k],0),a)*(1-.93*max(hs[k],0)/H),24,(3,.4)); 
    for k in range(16):     # dead lower sticks
        h=r.uniform(2.4,9); a=r.uniform(0,6.28); d=np.array([math.cos(a),r.uniform(-.25,.2),math.sin(a)]); p=np.array([0,h,0])+d*R*.6; tube(m,'bark_fir',[p,p+d*.5,p+d*1.1+[0,-.12,0],p+d*r.uniform(1.4,2.2)+r.normal(0,.15,3)],[.045,.03,.018,.004],5,(1,.5))
    h=r.uniform(6,8.5)
    while h<H-.4:
        t=(h-6)/(H-6); L=(1-t)**.75*4.4+.45; nb=max(5,int(8-3*t))
        for j in range(nb):
            a=j*6.283/nb+r.uniform(-.35,.35)+h; d=np.array([math.cos(a),-.18+.5*t,math.sin(a)]); l=L*r.uniform(.75,1.15); c0=np.array([0,h-1.5,0]); card(m,'fir',np.array([0,h,0]),d,np.array([0,1.,0]),l*.85,l,c0,.22,shade=r.uniform(.7,1.05)*(.75+.35*t))
            if t<.75: card(m,'fir',np.array([0,h,0])+d*l*.18,d+np.array([0,-.12,0]),nrm(np.array([-d[2],.8,d[0]])),l*.7,l*.85,c0,.25,shade=r.uniform(.6,.95))
        h+=.42+.42*(1-t)
    return m
def patch(mat,n,w,h,spread,seed):
    r=np.random.default_rng(seed); m=Mesh()
    for k in range(n):
        a=r.uniform(0,3.14); s=np.array([math.cos(a),0,math.sin(a)]); p=np.array([r.uniform(-1,1)*spread,-.03,r.uniform(-1,1)*spread]); ww=w*r.uniform(.8,1.2); hh=h*r.uniform(.75,1.25); lean=r.normal(0,.12,3)*[1,0,1]; V=[];UV=[];C=[]
        for t in (0,.5,1):
            for e in(-1,1): V.append(p+s*ww*.5*e+np.array([0,hh*t,0])+lean*t*t*hh); UV.append([.5+.5*e,1-t]); C.append([1,1,1,t])
        m.add(mat,V,UV,[[0,1,2],[1,3,2],[2,3,4],[3,5,4]],np.tile([0,1.,0],(6,1))+np.cross(s,[0,1,0])*.25,C)
    return m
# ---------- monsters ----------
def spider():
    I={}; nz=snoise(3,9); n2=snoise(5,23)
    m=Mesh(); ell(m,'chitin',[0,0,0],[.46,.3,.58],36,24,lambda d:.10*nz(d*1.3)+.05*n2(d)+.12*max(0,d[1])*abs(math.sin(d[2]*7)),4)
    for k in range(16):  # carapace thorns
        a=rng.uniform(-1.1,1.1); z=rng.uniform(-.8,.6); b=np.array([math.sin(a)*.42*math.sqrt(1-z*z*.8),math.cos(a)*.28,z*.52]); d=nrm(b*[1,1.8,.5]+[0,.12,-.1]); L=rng.uniform(.1,.24); tube(m,'chitin',[b-d*.03,b+d*L*.5,b+d*L+[0,0,-.04]],[.045,.024,.002],7,(1,2))
    for x,y,z,r_ in ((.075,.13,.55,.052),(.16,.17,.49,.04),(.05,.21,.5,.036),(.22,.12,.43,.034)):
        for e in(-1,1): ell(m,'eye',[x*e,y,z],[r_]*3,12,8)
    for e in(-1,1):
        tube(m,'chitin',[[.1*e,-.02,.5],[.13*e,-.09,.66],[.12*e,-.2,.72]],[.095,.1,.06],12,(1,2)); tube(m,'fang',[[.12*e,-.17,.71],[.12*e,-.33,.75],[.07*e,-.47,.66]],[.05,.032,.002],9,(1,2))
        tube(m,'chitin',[[.24*e,-.05,.45],[.34*e,.02,.7],[.3*e,-.16,.92],[.24*e,-.3,.95]],[.05,.045,.035,.01],8,(1,2))
    I['body']=m
    m=Mesh(); ell(m,'chitin',[0,.12,-.62],[.62,.56,.82],44,30,lambda d:.09*nz(d*1.1)+.045*n2(d*1.4)+.05*abs(math.sin(d[2]*9))*(d[1]>-.2),5)
    for k in range(60):
        d=nrm(rng.normal(size=3)*[1,1,1.]+[0,.7,-.3]); b=np.array([0,.12,-.62])+d*[.62,.56,.82]*1.0; L=rng.uniform(.08,.26); tube(m,'chitin',[b,b+nrm(d+[0,.2,-.5])*L],[.026,.002],5,(1,2))
    I['abdomen']=m
    for nm,L,r0,r1 in (('coxa',.32,.1,.085),('femur',1.0,.095,.06),('tibia',.95,.075,.04),('tarsus',1.15,.05,.004)):
        m=Mesh(); k=9; z=np.linspace(0,L,k); P=np.stack([0*z,.035*np.sin(z/L*math.pi)*(L>.5),z],1); q=np.linspace(0,1,k); rr=r0+(r1-r0)*q+.018*np.exp(-((q-.02)/.09)**2)+(.022*np.exp(-((q-.97)/.07)**2) if nm!='tarsus' else 0); tube(m,'chitin',P,lambda i,a:rr[i]*(1+.12*np.sin(a*3+i)),11,(1,2.2))
        for j in range(int(L*17)): t=rng.uniform(.1,.95); a=rng.uniform(0,6.28); rt=np.interp(t,q,rr); d=np.array([math.cos(a),math.sin(a),.8]); b=np.array([0,.035*math.sin(t*math.pi)*(L>.5),t*L])+np.array([math.cos(a),math.sin(a),0])*rt*.8; tube(m,'chitin',[b,b+nrm(d)*rng.uniform(.05,.14)],[.011,.001],4,(1,2))
        I[nm]=m
    return I
def snake():
    I={}; m=Mesh(); n=140; S=26; V=[];UV=[];IX=[];C=[]
    for k in range(n+1):   # z holds the 0..1 parameter along the spine; the shader bends it
        t=k/n; r=.235*min(1,.62+t*4.2)*(1-max(0,(t-.35)/.65)**1.5*.97)
        for j in range(S+1):
            a=2*math.pi*j/S; y=math.sin(a); x=math.cos(a); ridge=.12*max(0,y)**6; V.append([x*r*1.06,y*r*(.86+ridge)+(.0),t]); UV.append([j/S*4,t*34]); C.append([max(0,-y),0,0,1])
    for k in range(n):
        for j in range(S): o=k*(S+1)+j; IX+=[[o,o+S+1,o+1],[o+1,o+S+1,o+S+2]]
    V=np.array(V); N=nrm(V*[1,1.25,0]); m.add('snake',V,UV,IX,N,C); I['spine']=m
    nz=snoise(8,12); 
    def head(q): z=q[2]; w=1-.42*max(0,z/.42)+.18*math.exp(-((z+.12)/.12)**2); return np.array([q[0]*w,q[1]*(1-.45*max(0,z/.42)),z])
    m=Mesh(); ell(m,'snake',[0,.045,.2],[.27,.15,.42],36,24,lambda d:.05*nz(d)*(d[1]>0)+(-.0 if d[1]>0 else -.35*min(1,-d[1]*3)),4,head)
    for e in(-1,1):
        ell(m,'snake',[.165*e,.14,.27],[.075,.045,.13],14,10,None,1); ell(m,'eye',[.185*e,.105,.3],[.036,.04,.05],14,10)
        tube(m,'fang',[[.09*e,.02,.52],[.1*e,-.1,.55],[.09*e,-.22,.47]],[.026,.017,.001],9,(1,2)); tube(m,'fang',[[.13*e,.01,.4],[.135*e,-.05,.41],[.13*e,-.09,.39]],[.013,.008,.001],6,(1,2))
        for k in range(5): z=.05-.09*k; b=np.array([.17*e,.13,z+.05]); tube(m,'snake',[b,b+np.array([.05*e,.06,-.09])*1.2,b+np.array([.06*e,.085,-.2])*1.25],[.035,.02,.002],7,(1,2))
    ell(m,'mouth',[0,-.005,.2],[.2,.03,.36],20,10,None,1,head); I['head']=m
    m=Mesh(); ell(m,'snake',[0,-.035,.2],[.22,.06,.38],28,14,None,3,head); ell(m,'mouth',[0,-.005,.2],[.19,.035,.35],20,10,None,1,head)
    for e in(-1,1): tube(m,'fang',[[.07*e,0,.5],[.075*e,.09,.52],[.07*e,.13,.49]],[.016,.01,.001],7,(1,2))
    tube(m,'tongue',[[0,.03,.3],[0,.04,.55],[0,.02,.72]],[.014,.012,.008],6,(1,1))
    for e in(-1,1): tube(m,'tongue',[[0,.02,.72],[.02*e,.02,.78],[.05*e,.035,.84]],[.007,.005,.001],5,(1,1))
    I['jaw']=m; return I
# ---------- weapons ----------
def weapons():
    I={}; m=Mesh(); L=.96; V=[];UV=[];N=[];IX=[]
    prof=[(-1,0,-1,0),(-.42,1,-.5,.86),(-.16,.55,.35,.94),(.16,.55,-.35,.94),(.42,1,.5,.86),(1,0,1,0)]
    for side in(1,-1):
        for k in range(25):
            t=k/24; w=.029*(1-.28*t)*(1 if t<.88 else max(0,1-((t-.88)/.12)**1.6)); th=.0052*(1-.45*t); o=len(V)
            for x,z,nx,nzz in prof: fl=z if t<.62 or z==0 or z==1 else z+(1-z)*min(1,(t-.62)*8); V.append([x*w,.115+t*L,side*fl*th]); N.append([nx*.6,0,side*max(nzz,.35)]); UV.append([x*.5+.5,t*4])
            if k:
                for j in range(5): a=o-6+j; q=[[a,a+1,a+6],[a+1,a+7,a+6]]; IX+=q if side>0 else [[z[0],z[2],z[1]] for z in q]
    m.add('steel',V,UV,IX,N)
    g=[[x,.105+.018*(abs(x)/.115)**2,0] for x in np.linspace(-.115,.115,9)]; tube(m,'iron',g,[.012,.0115,.010,.0125,.017,.0125,.010,.0115,.012],10,(1,4)); 
    for e in(-1,1): ell(m,'iron',[.118*e,.124,0],[.016]*3,12,8)
    tube(m,'grip',[[0,y,0] for y in np.linspace(-.105,.098,18)],[.0148+.0014*(k%2) for k in range(18)],12,(1,8)); ell(m,'iron',[0,-.128,0],[.027,.027,.016],18,12); I['sword']=m
    m=Mesh(); ys=np.linspace(-.75,.78,26); P=np.stack([.014*np.sin(ys*7),ys,.014*np.cos(ys*6)],1); tube(m,'staff',P,.019+.006*np.abs(np.sin(ys*8)),12,(1,2))
    for j in range(4):
        a=j*math.pi/2; q=[]; 
        for t in np.linspace(0,1,12): R=.02+.075*math.sin(t*math.pi*.86); b=a+t*2.4; q.append([math.cos(b)*R,.76+t*.3,math.sin(b)*R])
        tube(m,'staff',q,np.linspace(.016,.006,12),8,(1,2))
    V=[[0,1.02,0],[0,.8,0]]+[[.042*math.cos(a),.92,.042*math.sin(a)] for a in np.arange(6)*math.pi/3]; vv=[];ix=[]
    for k in range(6):
        for tip in(0,1): o=len(vv); vv+=[V[tip],V[2+k],V[2+(k+1)%6]]; ix.append([o,o+2,o+1] if tip==0 else [o,o+1,o+2])
    m.add('crystal',vv,[[0,0]]*len(vv),ix); I['staff']=m
    m=Mesh(); tube(m,'staff',[[0,y,0] for y in np.linspace(-.12,1.5,10)],[.02]*10,10,(1,2)); I['pole']=m; return I
# ---------- generated textures ----------
def fbm(n,octs,seed,tile=True):
    r=np.random.default_rng(seed); out=np.zeros((n,n)); amp=1;tot=0
    for f in octs:
        g=r.random((f,f)); x=np.arange(n)*f/n; i=x.astype(int); u=x-i; u=u*u*(3-2*u); j=(i+1)%f; a=g[np.ix_(i,i)]*(1-u)[None]+g[np.ix_(i,j)]*u[None]; b=g[np.ix_(j,i)]*(1-u)[None]+g[np.ix_(j,j)]*u[None]; out+=amp*(a*(1-u)[:,None]+b*u[:,None]); tot+=amp; amp*=.55
    return out/tot
def nrmmap(h,k): gx=(np.roll(h,-1,1)-np.roll(h,1,1))*k; gy=(np.roll(h,-1,0)-np.roll(h,1,0))*k; n=nrm(np.dstack([-gx,gy,np.ones_like(h)])); return ((n*.5+.5)*255).astype('u1')
def S(a,name,q=92): Image.fromarray(np.clip(a,0,255).astype('u1')).save(f'{TX}/{name}'+('' if '.' in name else '.jpg'),quality=q)
def textures():
    n=512; ma=lambda f:np.asarray(Image.open(f'{CC}/mpfb2/src/mpfb/data/textures/mpfb_{f}.jpg').convert('L').resize((1024,1024),Image.LANCZOS)).astype(float)/255
    b=np.array([196,142,112.]); N=fbm(1024,(8,16,32,64,128,256),1)[...,None]; im=b*(.86+.28*N)*(1+np.array([.05,-.04,-.05])*(fbm(1024,(6,12,24),2)[...,None]-.5)*2)
    for f,c,k in (('lips',(164,88,78),.75),('ears',(204,122,98),.35),('eyelids',(150,96,78),.4),('fingernails',(214,164,142),.6),('inside-mouth',(90,34,32),.9)): a=ma(f)[...,None]*k; im=im*(1-a)+np.array(c)*a
    S(im,'skin_diff'); S(nrmmap(fbm(1024,(64,128,256,512),4),2.2),'skin_nor_gl')
    im=np.zeros((512,512,4)); im[...,:3]=np.array([120,120,120])
    for c in range(4):
        for k in range(75):
            x0=(c+.5)*128+rng.normal(0,21); x1=(c+.5)*128+(x0-(c+.5)*128)*rng.uniform(.1,.6); L=rng.uniform(.6,1)*440; g=rng.uniform(95,235); w=rng.uniform(1.2,2.6)
            for y in range(int(L)): t=y/L; x=x0+(x1-x0)*t*t; a=int(max(0,x-w)); e=int(min(511,x+w)); im[y,a:e+1,:3]=g; im[y,a:e+1,3]=255*(1 if t<.8 else (1-t)*5)
    im[440:,:,3]=255; im[440:,:,:3]=(120+70*fbm(512,(64,128,256),6)[440:]*1)[...,None]; Image.fromarray(np.clip(im,0,255).astype('u1'),'RGBA').save(f'{TX}/hair.png')
    y,x=np.mgrid[0:256,0:256]/255.-.5; r_=np.hypot(x,y); th=np.arctan2(y,x); w=np.array([226,218,210.])*(1-.35*np.clip(r_*2-.3,0,1))[...,None]; ir=np.array([92,62,38.])*(.65+.6*np.abs(np.sin(th*23+np.sin(th*7)*3)))[...,None]*(1.25-r_*2.2)[...,None]; a=np.clip((.115-r_)/.012,0,1)[...,None]; im=w*(1-a)+ir*a; a=np.clip((r_-.095)/.02,0,1)[...,None]*a; im=im*(1-a*.8); a=np.clip((.045-r_)/.008,0,1)[...,None]; im=im*(1-a)+6*a; S(im,'eye')
    # chitin
    h=fbm(n,(6,12,24,48,96),7); c=np.abs(fbm(n,(10,20,40),8)-.5)*2; H=h*.6+np.clip(c*3,0,1)*.5; S(np.array([46,34,32.])*(.45+1.1*h)[...,None]*(.5+.5*np.clip(c*3,0,1))[...,None]+np.array([38,10,8.])*np.clip(h-.55,0,1)[...,None]*3,'chitin_diff'); S(nrmmap(H,9),'chitin_nor_gl'); S(np.dstack([np.full((n,n),255.),70+110*(1-np.clip(c*3,0,1))+60*h,np.zeros((n,n))]),'chitin_arm')
    # snake scales, tiling diamond lattice
    y,x=np.mgrid[0:n,0:n]/n; k=8; best=np.zeros((n,n)); idn=np.zeros((n,n))
    for oy in range(-1,3*0+2*k+2):
        for ox in range(-1,k+1):
            cx=(ox+.5*(oy%2))/k; cy=oy/(2*k); dx=(x-cx)*k; dy=(y-cy)*k; d=1-(np.abs(dx)**1.6*2.6+np.abs(dy)**1.6*1.15); hgt=d+.25*dy; m=d>0; u=np.where(m,hgt+.2,0); q=u>best; best=np.where(q,u,best); idn=np.where(q,((ox%k)*37+(oy%(2*k))*91)%17/17.,idn)
    keel=0; f=fbm(n,(3,6,12),9); base=np.array([112,98,66.])*(.55+.5*idn)[...,None]; dark=np.array([44,40,28.]); a=np.clip((f-.47)*9,0,1)[...,None]; col=base*(1-a)+dark*a; S(col*(.3+.8*np.clip(best,0,1))[...,None],'snake_diff'); S(nrmmap(best,7),'snake_nor_gl'); S(np.dstack([200+55*np.clip(best,0,1),np.full((n,n),88.)+60*idn,np.zeros((n,n))]),'snake_arm')
    # effects
    S(np.repeat((fbm(n,(4,8,16,32,64,128),12)*255)[...,None],3,2),'noise.png'); 
    g=np.exp(-(np.hypot(x-.5,y-.5)*5.2)**2); Image.fromarray(np.dstack([np.full((n,n,3),255),(np.clip(g-.02,0,1)*255)[...,None]]).astype('u1'),'RGBA').resize((128,128),Image.LANCZOS).save(f'{TX}/dot.png')
    q=np.clip(1.15-np.hypot(x-.5,y-.5)*2.4,0,1)**1.3*np.clip((fbm(n,(4,8,16,32,64),13)-.3)*2.2,0,1); Image.fromarray(np.dstack([np.full((n,n,3),255),(q*255)[...,None]]).astype('u1'),'RGBA').resize((256,256),Image.LANCZOS).save(f'{TX}/smoke.png')
    im=Image.new('L',(1024,1024)); d=ImageDraw.Draw(im); c=512
    for r0,w in ((490,5),(470,2),(392,4),(378,2),(236,4),(120,3)): d.ellipse([c-r0,c-r0,c+r0,c+r0],outline=255,width=w)
    p=[(c+378*math.cos(i*6*math.pi/7-math.pi/2),c+378*math.sin(i*6*math.pi/7-math.pi/2)) for i in range(8)]; d.line(p,fill=200,width=4)   # seven-pointed figure
    for i in range(12): a=i*math.pi/6; d.line([(c+236*math.cos(a),c+236*math.sin(a)),(c+120*math.cos(a+.26),c+120*math.sin(a+.26))],fill=170,width=3)
    for i in range(21):    # invented marks: arcs, rings and dots, not a real script
        a=i*2*math.pi/21; X,Y=c+431*math.cos(a),c+431*math.sin(a); r1=int(rng.integers(9,24)); t=float(rng.uniform(0,360)); d.arc([X-r1,Y-r1,X+r1,Y+r1],t,t+float(rng.uniform(140,300)),fill=255,width=5); k=int(rng.integers(3,8)); d.ellipse([X-k,Y-k,X+k,Y+k],fill=255)
        if i%3==0: d.arc([X-30,Y-30,X+30,Y+30],t+180,t+260,fill=230,width=4)
    im.resize((512,512),Image.LANCZOS).save(f'{TX}/glyph.png')
    q=cut(IS,(.2,.57,.37,1.),30,60)
    im=Image.new('RGBA',(256,512)); d=ImageDraw.Draw(im)
    for k in range(130):
        x=128+rng.normal(0,44); L=rng.uniform(.3,1)*500*(1-abs(x-128)/190); 
        for y in range(0,int(L),3): xx=x+7*math.sin(y*.05+k)+rng.normal(0,1.2); s=1.8*(1-y/L)+.5; g=rng.uniform(.6,1.1); d.ellipse([xx-s,511-y-s,xx+s,511-y+s],fill=(int(92*g),int(98*g),int(66*g),255))
    save_card(im,'card_moss')
os.makedirs(MD,exist_ok=True); textures(); cards()
write(f'{MD}/trees.glb',{**{f'oak{i}':oak(20+i) for i in range(3)},**{f'fir{i}':fir(40+i) for i in range(3)}})
write(f'{MD}/patches.glb',{'grass0':patch('grass',9,.62,.5,.42,1),'grass1':patch('grass',7,.55,.34,.4,2),'wheat':patch('wheat',12,.7,.95,.42,3)})
write(f'{MD}/spider.glb',spider()); write(f'{MD}/snake.glb',snake()); write(f'{MD}/weapons.glb',weapons())
