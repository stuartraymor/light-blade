"""Build game-ready outfits on the supplied MakeHuman animation rigs. Run with Python + numpy."""
from pathlib import Path
import struct,json,random
from math import *
import numpy as np

out=Path(__file__).resolve().parent
src=out.parents[1]
A=np.asarray
rng=random.Random(882)
def load(base):
    global g,raw,b,groups,tex,bones
    data=(src/'models'/f'{base}.glb').read_bytes()
    n=struct.unpack_from('<I',data,12)[0]
    g=json.loads(data[20:20+n])
    raw=data[n+28:]
    b=bytearray()
    groups,tex={},{}
    bones=[g['nodes'][j]['name'] for j in g['skins'][0]['joints']]
    g.pop('animations',None)
    g.update(images=[],textures=[])
    g['nodes']=[g['nodes'][j] for j in g['skins'][0]['joints']]+[dict(name='Body',children=[0,len(bones)+1]),dict(name=label,skin=0,mesh=0)]
    g['scenes']=[dict(nodes=[len(bones)])]

def read(i):
    a=g['accessors'][i]
    v=g['bufferViews'][a['bufferView']]
    return np.frombuffer(raw,{5126:'f',5125:'I',5123:'H'}[a['componentType']],offset=v['byteOffset'],count=v['byteLength']//(2 if a['componentType']==5123 else 4)).reshape(a['count'],-1).copy()

def view(data):
    views.append(dict(buffer=0,byteOffset=len(b),byteLength=len(data)))
    b.extend(data)
    b.extend(bytes(-len(b)%4))
    return len(views)-1

def attribute(a,kind=5126,position=False):
    a=A(a,dtype={5126:'<f4',5125:'<u4',5123:'<u2'}[kind])
    assert np.isfinite(a).all()
    acc.append(dict(componentType=kind,count=len(a),type={1:'SCALAR',2:'VEC2',3:'VEC3',4:'VEC4',16:'MAT4'}[a.shape[1]],bufferView=view(a.tobytes())))
    if position:acc[-1].update(min=a.min(0).tolist(),max=a.max(0).tolist())
    return len(acc)-1

def sampler(t):
    if t not in tex:
        data=(src/'tex'/f'{t}.jpg').read_bytes()
        tex[t]=len(tex)
        g['images'].append(dict(name=t,mimeType='image/jpeg',bufferView=view(data)))
        g['textures'].append(dict(source=tex[t]))
    return dict(index=tex[t])

def material(name):
    tint,kind=palette[name]
    p=dict(baseColorFactor=[*tint,1],metallicFactor=.88 if kind=='metal' else 0,roughnessFactor=dict(metal=.38,eye=.22,skin=.56,hair=.72).get(kind,.96))
    m=dict(name=name,doubleSided=True,pbrMetallicRoughness=p)
    if kind in ('wool','hide'):
        t='rough_linen' if kind=='wool' else 'fabric_leather_02'
        p.update(baseColorTexture=sampler(t+'_diff'),metallicRoughnessTexture=sampler(t+'_arm'))
        m.update(occlusionTexture=sampler(t+'_arm'),normalTexture=dict(**sampler(t+'_nor_gl'),scale=.51))
    if kind=='skin':
        p.update(baseColorTexture=sampler('skin_diff'))
        m.update(normalTexture=dict(**sampler('skin_nor_gl'),scale=.5))
    if kind=='eye':p.update(baseColorTexture=sampler('eye'))
    return m

def piece(name,P,N,U,C,J,W,I):
    group=groups.setdefault(name,[])
    group.append(tuple(map(A,(P,N,U,C,J,W,I))))

def inherit(hair=None):
    for mesh in g['meshes']:
        name=mesh['name']
        if name.startswith('hair') and name!=hair:continue
        if name.startswith('hair'):name='brows'
        f=mesh['primitives'][0]
        p,n,u,c,j,w=[read(f['attributes'][s]) for s in ('POSITION','NORMAL','TEXCOORD_0','COLOR_0','JOINTS_0','WEIGHTS_0')]
        i=read(f['indices']).reshape(-1,3)
        if name=='skin' and label=='Kaelen':
            glove=(np.abs(p[:,0])>.4)
            for material,mask in [('skin',~glove[i].any(1)),('boots',glove[i].any(1))]:
                piece(material,p,n,u if material=='skin' else p[:,:2]*5,c,j,w,i[mask])
            continue
        piece(name,p,n,u,c,j,w,i)

def save(static=False,animate=None):
    global acc,views
    acc,views=[],[]
    g['skins'][0]['inverseBindMatrices']=attribute(read(g['skins'][0]['inverseBindMatrices']))
    prim=[]
    for k,(name,l) in enumerate(groups.items()):
        offsets=np.cumsum([0]+[len(t[0]) for t in l])
        p,n,u,c,j,w=[np.concatenate(x) for x in list(zip(*l))[:6]]
        i=np.concatenate([t[-1]+offsets[q] for q,t in enumerate(l)])
        assert i.min()>=0 and i.max()<len(p) and j.max()<len(bones) and np.allclose(w.sum(1),1,atol=1e-5)
        # Discard collapsed triangles at poles, and unused vertices after subsetting.
        tri=p[i]
        keep=np.linalg.norm(np.cross(tri[:,1]-tri[:,0],tri[:,2]-tri[:,0]),axis=1)>1e-11
        used,remap=np.unique(i[keep].ravel(),return_inverse=True)
        i=remap.reshape(-1,3)
        p,n,u,c,j,w=(x[used] for x in (p,n,u,c,j,w))
        n[np.linalg.norm(n,axis=1)<1e-6]=[0,1,0]
        n=n/np.linalg.norm(n,axis=1)[:,None]
        att=dict(POSITION=attribute(p,position=True),NORMAL=attribute(n),TEXCOORD_0=attribute(u),COLOR_0=attribute(c.clip(0,1)),JOINTS_0=attribute(j,5123),WEIGHTS_0=attribute(w))
        prim.append(dict(material=k,indices=attribute(i.reshape(-1,1),5125),attributes=att))
    mats=[material(name) for name in groups]
    g.update(meshes=[dict(name=label,primitives=prim)],materials=mats,accessors=acc,bufferViews=views,buffers=[dict(byteLength=len(b))])
    if static:
        g.pop('skins')
        g['nodes']=[dict(name=label,mesh=0)]
        g['scenes']=[dict(nodes=[0])]
        for f in prim:
            f['attributes'].pop('WEIGHTS_0')
            f['attributes'].pop('JOINTS_0')
    if animate is not None:
        animate()
        g['buffers'][0]['byteLength']=len(b)
    j=json.dumps(g,separators=(',',':')).encode()
    j+=b' '*(-len(j)%4)
    (out/(label+'.glb')).write_bytes(struct.pack('<4sII I4s',b'glTF',2,28+len(j)+len(b),len(j),b'JSON')+j+struct.pack('<I4s',len(b),b'BIN\0')+b)
    print(label,len(b),sum(acc[f['indices']]['count']//3 for f in prim),'tris',len(mats),'slots')

sp='spine_03'
def patch(name,bone,fun,m=24,n=12,reps=(1,1),rev=False):
    pts=[];uv=[];cols=[];j=[];w=[];ii=[]
    for r in range(n+1):
        t=r/n
        for a in range(m+1):
            s=a/m
            x,y,z,d=fun(s,t)
            pts.append((x,y,z));uv.append((s*reps[0],t*reps[1]));cols.append((d,d,d,1))
            h=bone(s,t) if callable(bone) else (bone,bone,0.)
            j.append((bones.index(h[0]),bones.index(h[1]),0,0));w.append((1-h[2],h[2],0,0))
            if a and r:
                i=r*(m+1)+a
                ii.extend(((i-m-2,i-m-1,i),(i,i-1,i-m-2)))
    p=A(pts);i=A(ii)
    if rev:i=i[:,::-1]
    fn=np.cross(p[i[:,1]]-p[i[:,0]],p[i[:,2]]-p[i[:,0]])
    norm=np.zeros_like(p)
    for q in range(3): np.add.at(norm,i[:,q],fn)
    norm/=np.maximum(1e-14,np.linalg.norm(norm,axis=1,keepdims=True))
    piece(name,p,norm,uv,cols,j,w,i)

def unit(a):return a/np.linalg.norm(a)
def tube(name,bone,line,radius,sides=8,width=1,d=.9):
    L=A(line);T=np.gradient(L,axis=0)
    Y=A([0.,1.,0.] if abs(unit(T[0])[1])<.95 else [0.,0.,1.])
    frames=[]
    for t in T:
        X=unit(np.cross(Y,t));Y=unit(np.cross(t,X))
        frames.append((X,Y))
    def fun(s,v):
        k=round(v*(len(L)-1))
        x,y=frames[k]
        radius_k=radius[k] if isinstance(radius,list) else radius
        p=L[k]+radius_k*(x*width*cos(tau*s)+y*sin(tau*s))
        return (*p,d)
    patch(name,bone,fun,sides,len(L)-1,(radius[1]*18 if isinstance(radius,list) else radius*18,np.linalg.norm(np.diff(L,axis=0),axis=1).sum()*3))

def soft(name,bone,o,r,h=.52,d=.9):
    def pw(v):return copysign(abs(v)**h,v)
    def fun(s,t):
        a=tau*s;l=pi*(t-.5);q=pw(cos(l))
        return (*(A(o)+A(r)*[pw(sin(a))*q,pw(sin(l)),pw(cos(a))*q]),d*(.83+.16*t+.03*sin(9*a+6*t)))
    patch(name,bone,fun,10 if max(r)<.01 else 24,6 if max(r)<.01 else 12,(14*max(r[0],r[2]),r[1]*7))

def buckle(x,y,z,bone=sp,s=.017):
    tube('latten',bone,[(x+a*s,y+b*s,z) for a,b in [(-1,-.6),(-.86,-.83),(.86,-.83),(1,-.6),(1,.6),(.86,.83),(-.86,.83),(-1,.6),(-1,-.6)]],.0025)
    tube('latten',bone,[(x,y-s,z),(x,y+s,z-.003)],.0017)


palette=dict(skin=((.86,.8,.74),'skin'),eyes=((.88,.88,.85),'eye'),brows=((.065,.032,.015),'hair'),boots=((.29,.34,.54),'hide'),shirt=((.18,.115,.068),'wool'),trousers=((.13,.079,.049),'wool'),bracers=((.31,.34,.68),'hide'),jerkin=((.42,.57,.81),'hide'),skirt=((.13,.104,.062),'wool'),belt=((.27,.3,.5),'hide'),pine=((.055,.12,.044),'wool'),latten=((.56,.312,.106),'metal'),plate=((.22,.20,.17),'metal'),pack=((.75,.75,.93),'hide'),thread=((.55,.35,.16),'wool'))

def traveller():
    def cape(u,v):
        t=2*u-1
        h=sin(28*t+3*v)+.47*sin(45*t-4*v)+.34*sin(80*t+v)
        hem=v**9*(.026*sin(16*t)+.011*sin(51*t)+.006*sin(134*t)+.004*sin(303*t))
        return (t*(.227+.136*v)+.165*v**2+.018*v*sin(7*v),1.495-1.118*v+.121*t*t*v-.074*t*t*(1-v)+hem,
              -.145-.16*v*v+.138*t*t*(1-v)+(.013+.019*v)*h-.07*v*(1-t),.74-.111*h-.19*v**7)
    def drape(u,v):return (sp,'pelvis',min(1,v*2.3))
    patch('pine',drape,cape,168,65,(2,3.6))
    for i in range(160):
        u=i/160
        start=A(cape(u,1)[:3])
        tube('pine','pelvis',[start,start+[.002,-rng.uniform(.003,.021),-.003]],[.002,.00015],4)
    # The cowl is patterned around a forward-facing aperture.
    def hood(u,v):
        a=(u-.5)*pi*1.4;f=sin(pi*v*.5)
        k=.13+.129*(1-v)**3-.136*f**9+.006*sin(v*28+3*a)
        return (sin(a)*k,1.446+.344*f+.044*cos(a)*(1-v)+.033*f*cos(a),.02+.047*f-k*cos(a)+.023*sin(5*a)*(1-v)+.061*f**4,.73+.11*sin(8*a+v*6))
    patch('pine','head',hood,80,42,(2,1.3),True)
    for sign in [1,-1]:
        u=0 if sign<0 else 1
        line=[hood(u,t/48)[:3] for t in range(49)]
        tube('pine','head',line,.009)
        for i in range(1,47,2):tube('thread','head',[A(a)+[0,0,.0085] for a in line[i:i+2]],.0013,4)
        for k in range(3):
            bone='upperarm_l' if sign>0 else 'upperarm_r'
            def lame(u,v):
                a=(u-.5)*3.84
                t=.12+k*.39+v*.56
                return (sign*(.193+.118*sin(t)*cos(a)+.028*t),1.412+.101*cos(t)-.041*t-.026*v*cos(a),.015+.126*sin(a)*sin(t),.95-.20*v)
            patch('plate',bone,lame,34,7,rev=sign==-1)
            tube('latten',bone,[lame(i/38,1)[:3] for i in range(39)],.003)
            for u in [.15,.3,.5,.7,.85]:
                soft('latten',bone,lame(u,.85)[:3],(.005,.005,.005),1)
    for k in range(4):
        tube('pine',sp,[(.204*cos(a),1.425+.026*k+.037*cos(a*2)+.019*sin(4*a+k),.02+.172*sin(a)) for a in np.linspace(0,tau,55)],.031-.003*k,d=.65+.06*k)
    soft('latten',sp,(.109,1.439,.18),(.025,.025,.007),1)
    soft('pack',sp,(0,1.248,-.226),(.165,.194,.088),.38)
    soft('boots',sp,(0,1.175,-.304),(.143,.084,.042),.4)
    soft('pack',sp,(0,1.317,-.314),(.169,.098,.033),.4)
    for sign in [-1,1]:
        x=.094*sign
        soft('jerkin',sp,(sign*.17,1.175,-.226),(.048,.088,.072),.45)
        soft('pack',sp,(sign*.17,1.22,-.238),(.052,.054,.074),.5)
        tube('boots',sp,[(x,1.084,-.29),(x,1.118,-.345),(x,1.19,-.353),(x,1.33,-.352),(x,1.401,-.328),(x,1.442,-.242),(x*1.42,1.46,-.098),(x*1.42,1.48,.057),(x,1.335,.184),(x*1.56,1.15,.12)],.005,width=3.3)
        buckle(x,1.223,-.361)
        for k in range(8):soft('latten',sp,(x,1.247+.018*k,-.357),(.0025,.0025,.0018),.95)
        for i in range(20):
            y=1.11+i*.013
            tube('thread',sp,[(x-.012,y,-.359),(x-.012,y+.006,-.359)],.001,4)
        for k in range(2):
            tube('boots','calf_l' if sign>0 else 'calf_r',[(sign*.173+.071*cos(a),.335+k*.09+.018*cos(a),.012+.069*sin(a)) for a in np.linspace(0,tau,32)],.009)
    # Rolled blanket has a continuous spiral at each cut end.
    tube('thread',sp,[(x,1.457,-.259) for x in np.linspace(-.224,.224,49)],[.067+.002*sin(i*1.57)-.009*exp(-((abs(i-24)-13)/1.6)**2) for i in range(49)],38)
    for sign in [-1,1]:
        soft('thread',sp,(sign*.222,1.457,-.259),(.003,.067,.067),1)
        tube('jerkin',sp,[(sign*.226,1.457+.0027*a*cos(a),-.259+.0027*a*sin(a)) for a in np.linspace(.25,24,100)],.002)
        tube('boots',sp,[(sign*.12,1.457+.064*cos(a),-.259+.064*sin(a)) for a in np.linspace(0,tau,36)],.005,width=2.6)
        buckle(sign*.12,1.459,-.327)
    # Scatter tapered hairs over selected jaw and upper lip triangles.
    p,n=groups['skin'][0][:2]
    for anchor,normal in zip(p,n):
        x,y,z=anchor
        if not (1.525<y<1.615 and z>.064 and normal[1]<.48):continue
        if abs(x)<.034 and 1.578<y<1.601:continue
        if abs(x)<.038 and y>1.604:continue
        if abs(x)>.032 and y>1.578+abs(x)*.5:continue
        for _ in range(2):
            L=rng.uniform(.003,.008) if y>1.6 else rng.uniform(.009,.025)
            v=anchor+np.array([rng.uniform(-.002,.002),0.,0])
            tube('brows','head',[v-.001*normal,v+.003*normal-[0,.004,0],v+.005*normal-[x*.11,L,.003]],[.002,.0023,.0001],4,d=rng.uniform(.49,1))
    for sign in [-1,1]:
        for i in range(20):
            x=.064*sign
            y=1.68+rng.random()*.046
            z=.086+rng.random()*.032
            tube('brows','head',[(x,y,z),(x*1.12,y-.026,z+.011),(x*1.06,y-.074-rng.random()*.038,z-.009)],[.003,.004,.0001],5)
    # Raised waist flanges and a rolled leather edge conceal the tunic joins.
    for k in range(3):
        def flange(u,v):
            a=tau*u
            return ((.199+.011*k)*sin(a),1.026-.044*k-.059*v+.013*sin(a*3),.028+(.159+.003*k)*cos(a),.87-.27*v)
        patch('jerkin','pelvis',flange,56,5,rev=True)
        tube('boots','pelvis',[flange(i/56,1)[:3] for i in range(57)],.004)
    buckle(0,1.056,.177,'pelvis',.031)
    # Scabbard rigged to the belt. Socket stays clear.
    tube('boots','pelvis',[(.199,1.08,.046),(.226,.96,-.043),(.338,.355,-.124),(.344,.324,-.131)],[.029,.03,.024,.002],12)
    tube('latten','pelvis',[(.199,1.08,.046),(.205,1.061,.035)],.033,16)

if __name__=='__main__':
    label='Kaelen'
    load('hero')
    inherit()
    traveller()
    save()





def equipment():
    global label
    label='WardSword'
    load('hero')
    # Forged diamond section with central groove, separate chamfer and edge.
    stations=[(.103,.028,.005),(.165,.028,.005),(.178,.025,.0045),(.574,.018,.0035),(.794,.011,.002),(.86,.0002,.0001)]
    profile=[(-1,0),(-.7,.8),(-.32,1),(-.19,.72),(.19,.72),(.32,1),(.7,.8),(1,0)]
    for side in [-1,1]:
        def steel(u,v):
            y,w,h=stations[round(v*5)]
            x,z=profile[round(u*7)]
            return (x*w,y,side*z*h,.54 if z==.72 else 1)
        patch('plate',sp,steel,7,5,rev=side<0)
        tube('plate',sp,[(side*x,.105+.011*cos(28*x)-.023,0) for x in np.linspace(0,.119,17)],[.013-.007*i/16 for i in range(17)],12)
        soft('latten',sp,(side*.12,.072,0),(.009,.016,.009))
    soft('latten',sp,(0,.101,0),(.032,.018,.014))
    tube('boots',sp,[(0,-.105,0),(0,.086,0)],.016,18)
    tube('jerkin',sp,[(.016*cos(t),-.098+t*.002,.016*sin(t)) for t in np.linspace(0,91,345)],.002,5)
    for y in [-.098,.075]:
        tube('latten',sp,[(0,y-.006,0),(0,y+.006,0)],.018,18)
    soft('plate',sp,(0,-.128,0),(.033,.029,.019),.88)
    soft('latten',sp,(0,-.128,0),(.022,.022,.022),1)
    save(static=True)
    label='Waystaff'
    load('hero')
    def wood(t):
        return (.015*sin(9*t)*t,t,.012*t*cos(t*14))
    path=np.linspace(-1.24,.34,125)
    tube('jerkin',sp,[wood(t) for t in path],[.017+.002*sin(t*18)+.009*exp(-((t-.308)/.041)**2) for t in path],18)
    soft('pack',sp,wood(.326),(.028,.045,.026),.74)
    for k in range(7):
        tube('pack',sp,[(x+.016*cos(k*.88+t*3),t,z+.016*sin(k*.88+t*3)) for x,t,z in map(wood,path)],.0025,5)
    tube('boots',sp,[(0,-.131,0),(0,.143,0)],.022,16)
    tube('bracers',sp,[(.022*cos(t),-.13+t*.003,.022*sin(t)) for t in np.linspace(0,90,349)],.0031,6)
    for y in [-1.225,-.13,.143,.263]:
        tube('latten',sp,[wood(y-.011),wood(y+.011)],.023,20)
    soft('plate',sp,wood(-1.241),(.022,.026,.022))
    save(static=True)

if __name__=='__main__':
    equipment()

# role, body, face width, torso, hair, dye, accent, right elbow arc, look, repetitions
cast=[
('Smith','m',1.12,1.13,(.04,.021,.011),(.23,.19,.13),(.29,.28,.24),.85,.09,4),
('Farmer','m',.94,.94,(.22,.113,.04),(.45,.29,.1),(.14,.12,.04),.33,.44,1),
('Merchant','f',.97,1.03,(.025,.014,.009),(.32,.035,.026),(.19,.14,.083),.67,.28,2),
('Guard','m',1.04,1.06,(.095,.055,.023),(.065,.13,.19),(.22,.24,.26),.18,.66,1),
('Hunter','f',1.08,.93,(.15,.042,.017),(.057,.12,.039),(.22,.15,.068),.41,.51,2),
('Innkeeper','f',1.01,1.13,(.08,.039,.019),(.6,.44,.28),(.25,.039,.022),.55,.36,3),
('Healer','f',.91,.96,(.33,.22,.097),(.12,.24,.21),(.49,.42,.29),.46,.2,1),
('Wayfarer','m',1.,.99,(.017,.01,.009),(.23,.052,.03),(.14,.11,.064),.45,.39,1),
('Stablehand','m',.89,.88,(.25,.102,.04),(.15,.12,.13),(.28,.17,.044),.72,.31,3),
('Elder','f',1.09,1.08,(.38,.36,.31),(.17,.075,.15),(.13,.052,.022),.27,.16,1)]
default_palette=palette.copy()

def motion(role,arc,look,reps):
    binary=(src/'models'/'hero.glb').read_bytes()
    end=20+struct.unpack_from('<I',binary,12)[0]
    hero=json.loads(binary[20:end]); idle=hero['animations'][0]
    def sample(i):
        a=hero['accessors'][i]
        off=hero['bufferViews'][a['bufferView']]['byteOffset']
        return np.frombuffer(binary,dtype='<f4',count=a['count']*dict(SCALAR=1,VEC3=3,VEC4=4)[a['type']],offset=off+end+8).reshape(a['count'],-1)
    t=np.linspace(0,6,145)
    time=attribute(t[:,None],position=True)
    wave=t*pi/3
    work=(.5-.5*np.cos(reps*wave))**2
    def rotate(q,axis,angle):
        a=np.zeros_like(q)
        a[:,axis]=np.sin(angle*.5)
        a[:,3]=np.cos(angle*.5)
        return np.column_stack([a[:,3:]*q[:,:3]+q[:,3:]*a[:,:3]+np.cross(a[:,:3],q[:,:3]),a[:,3]*q[:,3]-(a[:,:3]*q[:,:3]).sum(1)])
    samplers=[]
    for ch in idle['channels']:
        sm=idle['samplers'][ch['sampler']]
        times=sample(sm['input']).ravel()
        values=sample(sm['output'])
        target=ch['target']
        name=hero['nodes'][target['node']]['name']
        assert name==bones[target['node']]
        q=np.array([np.interp((t%3)*2.5/3,times,v) for v in values.T]).T
        if target['path']=='translation':
            rest=A(g['nodes'][1]['translation'])
            q=(q-hero['nodes'][1]['translation'])*(rest[1]/.95895)+rest
            q[:,0]+=.009*np.sin(wave)
        else:
            if name=='head':
                q=rotate(q,1,np.sin(wave)*look)
                q=rotate(q,0,.11*work)
            if name=='spine_03':
                q=rotate(q,0,.017*np.sin(2*wave)+(.13 if role=='Elder' else 0))
            if name=='lowerarm_r':
                q=rotate(q,0,-arc*work)
            if name=='upperarm_r':
                q=rotate(q,0,-arc*.32*work)
            if name=='hand_r':
                q=rotate(q,2,.16*np.sin(wave*reps))
            q/=np.linalg.norm(q,axis=1)[:,None]
        samplers.append(dict(input=time,output=attribute(q)))
    g['animations']=[dict(name=role+'Idle',samplers=samplers,channels=idle['channels'])]

def resident(index):
    global label,palette
    role,sex,face,size,hair,dye,accent,arc,look,reps=cast[index]
    label=role
    load('folk_'+sex)
    female=sex=='f'
    palette=default_palette.copy()
    palette.update(brows=(hair,'hair'),shirt=(dye,'wool'),skirt=(accent,'wool'),pauldrons=palette['plate'],greaves=palette['plate'])
    palette['skin']=((.96-index%4*.125,.88-index%4*.138,.84-index%4*.151),'skin')
    inherit(('hair_tied' if index in (4,5,9) else 'hair_long') if female else ('hair_short' if index in (0,3,8) else 'hair_swept'))
    if role!='Guard':
        for k in ['plate','greaves','pauldrons']:groups.pop(k,None)
    eye=1.516 if female else 1.659
    waist=.957 if female else 1.052
    for name,parts in groups.items():
        for p,*_ in parts:
            x,y,z=p.T
            if name=='brows' and len(p)>5000:
                # Contain stray inherited strands behind the jaw line.
                x[:]=np.clip(x,-.106,.106)
                z[:]=np.maximum(-.116,z)
                cut=y<eye+.05
                z[cut]=np.minimum(z[cut],.081)
                if role in ('Stablehand','Farmer'):
                    y[:]=np.minimum(y,eye+.095)
            head=np.clip((y-eye+.13)/.06,0,1)
            body=np.exp(-((y-waist-.1)/.31)**2-(x/.235)**4)
            cheek=np.exp(-((y-eye+.041)/.036)**2)
            x*=1+(size-1)*body+(face-1)*head*(.7+.3*cheek)
            z+=(size-1)*body*z+.009*sin(index*2)*cheek*np.exp(-(x/.026)**2)
    # Work apron, apron bindings and top pocket
    if role in ('Smith','Innkeeper','Stablehand','Healer'):
        mat='boots' if role=='Smith' else 'thread'
        def apron(u,v):
            s=2*u-1
            return ((.109+.059*v)*s,waist+.273-.673*v+.008*cos(9*s),.202*size-.028*s*s+.009*cos(v*6)+.007*sin(15*s+v),.9-.29*v+.078*sin(s*12+v))
        patch(mat,lambda u,v:(sp,'pelvis',min(1,v*2.2)),apron,38,42,rev=True)
        for sign in (-1,1):
            tube('belt',sp,[apron((sign+1)/2,0)[:3],(.11*sign,waist+.34,.102),(.115*sign,waist+.435,.016),(.12*sign,waist+.38,-.098),(.106*sign,waist,-.114)],.008,width=1.52)
        soft('jerkin',sp,(.035,waist+.227,.219*size),(.046,.041,.012))
    if role in ('Farmer','Stablehand'):
        soft('thread','head',(0,eye+.089,.042),(.18,.014,.19),.87)
        soft('thread','head',(0,eye+.124,.042),(.109,.057,.113),.54)
        tube('boots','head',[(.11*cos(a),eye+.11,.042+.112*sin(a)) for a in np.linspace(0,tau,38)],.009)
    if role in ('Hunter','Wayfarer','Elder','Merchant','Guard'):
        for j in range(4):
            tube('shirt',sp,[(.168*cos(a),eye-.265+.022*j+.046*cos(2*a),.022+.174*sin(a)) for a in np.linspace(0,tau,47)],.028,d=.68+.065*j)
        soft('latten',sp,(.06,eye-.268,.204),(.026,.029,.007),1)
    if role in ('Hunter','Wayfarer'):
        tube('pack',sp,[(-.165,.919,-.113),(.106,eye-.031,-.125)],.054,21)
        for x in np.linspace(.065,.152,7):
            tube('thread',sp,[(x,eye-.067,-.127),(x+.083,eye+.133,-.154)],.004)
            soft('boots',sp,(x+.073,eye+.109,-.148),(.008,.036,.01))
    tube('belt','pelvis',[(.186*size*cos(a),waist,.024+.159*size*sin(a)) for a in np.linspace(0,tau,53)],.019)
    buckle(0,waist,.044+.159*size,'pelvis',.026)
    side=(-1)**index
    soft('pack','pelvis',(side*.143,waist-.071,.149),(.068,.076,.038))
    soft('jerkin','pelvis',(side*.143,waist-.038,.179),(.07,.042,.014))
    buckle(side*.143,waist-.063,.196,'pelvis')
    if role in ('Healer','Merchant'):
        for i in range(3):
            x=-side*(.08+i*.046);z=.186-i*.019
            soft('plate','pelvis',(x,waist-.071,z),(.022,.034,.021),.92)
            tube('latten','pelvis',[(x,waist-.05,z),(x,waist-.02,z)],.012,12)
    save(animate=lambda:motion(role,arc,look,reps))

if __name__=='__main__':
    for i in range(len(cast)):
        resident(i)
