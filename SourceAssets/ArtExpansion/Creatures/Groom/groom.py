"""Fen Howler second winter pelt, sourced solely from the adjacent Wild GLB."""
from pathlib import Path
from math import sin
import numpy as np, json, struct, io
from PIL import Image,ImageDraw
HERE=Path(__file__).parent
SOURCE=HERE.parent/'Wild'/'SK_FenHowler.glb'
OUT=HERE/'SK_FrostHowler.glb'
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
prims=D['meshes'][0]['primitives']
hair=next(p for p in prims if D['materials'][p['material']]['name'].endswith('_hair'))
hide=next(p for p in prims if D['materials'][p['material']]['name'].endswith('_hide'))

def unit(a):
    return a/np.maximum(np.linalg.norm(a,axis=-1,keepdims=True),1.e-10)

def guard_atlas():
    # 32 separately combed tufts. Each tile contains a dense undercoat and a fine,
    # more translucent fringe. Carry strand colour through the transparent bleed area.
    rng=np.random.default_rng(7194)
    atlas=Image.new('RGBA',(2048,2048))
    for index in range(32):
        tile=Image.new('RGBA',(512,1024),(196,193,188,0))
        draw=ImageDraw.Draw(tile)
        phase=rng.uniform(-3,3)
        rake=rng.uniform(-.22,.22)
        wispy=index>=24
        for layer,count in [(0,104 if not wispy else 31),(1,48 if not wispy else 24),(2,18 if not wispy else 17)]:
            for strand in range(count):
                base=rng.uniform(-.94,.94)
                length=rng.uniform(.38,.85) if not layer else rng.uniform(.67,.99)
                length*=1-.122*abs(base)
                fan=rng.uniform(-.53,.53)
                phase2=rng.uniform(-3,3)
                pigment=rng.uniform(.49,.89) if layer==0 else rng.uniform(.64,1.12)
                width=rng.uniform(4,10) if layer==0 else rng.uniform(2.2,5.3)
                for j in range(19):
                    t=j/18;u=t*length
                    x=base*(1-.57*t)+fan*t+.152*sin(phase+5*u)*u+rake*u+.038*sin(phase2+8*u)
                    pt=(256+x*213,14+u*987)
                    if j:
                        intensity=pigment*(.73+.37*t)
                        color=tuple(min(255,int(intensity*c)) for c in [239,238,235])+(255 if layer<2 else 224,)
                        draw.line([prev,pt],color,max(1,int(width*(1-t**1.55))))
                    prev=pt
        # Straight-alpha box reduction, with edge dilation at transparent pixels.
        panel=tile.resize((256,512),Image.Resampling.LANCZOS)
        raw=np.array(panel)
        raw[raw[:,:,3]<9,:3]=[177,172,166]
        atlas.paste(Image.fromarray(raw),((index%8)*256,(index//8)*512))
    data=io.BytesIO()
    atlas.save(data,'PNG',compress_level=4)
    return data.getvalue()

def weights(ids,values):
    # Interpolate the actual skin palette at each barycentric root.
    allweights=np.zeros((len(ids),len(D['skins'][0]['joints'])))
    np.add.at(allweights,(np.arange(len(ids))[:,None],ids),values)
    I=np.argsort(-allweights,axis=1)[:,:4]
    W=np.take_along_axis(allweights,I,axis=1)
    return I,W/W.sum(1,keepdims=True)

rng=np.random.default_rng(32347)
cards=[]
def ribbon(paths,N,widths,albedo,J,W,twist,light=False):
    n,k,_=paths.shape
    tangents=unit(np.gradient(paths,axis=1))
    t=np.linspace(0,1,k)[None,:,None]
    rootdir=N[:,None,:]
    U=unit(np.cross(rootdir,tangents))
    R=unit(np.cross(tangents,U))
    angle=twist[:,None,None]+t*rng.uniform(-.49,.49,(n,1,1))
    side=U*np.cos(angle)+R*np.sin(angle)
    across=np.array([-1,0,1])[None,None,:,None]
    # Concave profile and a restricted geometric taper. Most edge detail is in the alpha.
    p=paths[:,:,None,:]+widths[:,None,None,None]*(
        (.76+.26*np.sin(t*np.pi))[:,:,None]*side[:,:,None,:]*across+
        .195*np.sin(t*np.pi)[:,:,None]*R[:,:,None,:]*(1-across**2))
    normals=unit(N[:,None,None,:]+.22*R[:,:,None,:]+.27*side[:,:,None,:]*across)
    color=albedo[:,None,None,:]*(.48+.83*t[:,:,None,:])*(1-.063*abs(across))
    tile=rng.integers(24 if light else 0,32 if light else 24,size=(n,1,1,1))
    u=(tile%8+.5+across*.477)/8
    v=(tile//8+.009+t[:,:,None,:]*.978)/4
    uv=np.concatenate(np.broadcast_arrays(u,v),axis=3)
    indices=np.arange(n*k*3).reshape(n,k,3)[:,:-1,:-1].reshape(-1,1)
    F=(indices+np.array([0,3,1,1,3,4])).reshape(-1,3)
    data=[a.reshape(-1,a.shape[-1]) for a in (p,normals,uv,color)]+[np.repeat(a,3*k,axis=0) for a in (J,W)]
    cards.append((data,F))

def reshape():
    P,N,U,C,J,W,F=geo(hair)
    # Six-ring swept clumps form 50-face islands. Preserve every other island,
    # including the eyes, fine whiskers, jaw fringe roots and existing limb coat.
    cuts=np.r_[0,np.where(F[1:].min(1)>np.maximum.accumulate(F.max(1))[:-1])[0]+1,len(F)]
    starts=F[cuts[:-1][np.diff(cuts)==50],0]
    assert len(starts)==1940
    idx=starts[:,None,None]+np.arange(36).reshape(1,6,6)
    p=P[idx]
    line=p[:,:,:5].mean(2)
    delta=p-line[:,:,None,:]
    radius=np.linalg.norm(delta,axis=3).max((1,2))
    width=np.clip(radius*1.17,.009,.085)
    # Thin away broad outer facets without moving their roots or axial guides.
    core=np.array([1,.83,.61,.53,.42,1])
    P[idx]=(line[:,:,None,:]+delta*core[None,:,None,None])
    C[idx]*=.78
    x,y,z=line[:,0].T
    direction=unit(np.stack([x,np.maximum(-.38,y-2.22)*1.7,np.clip(z-.27,-.31,.28)],1))
    direction[y<2.006]=[0,-.62,.78]
    pigment=np.clip(C[idx[:,3,2]]*1.29,.043,.178)
    for k in range(3):
        twist=(k-1)*.907+rng.normal(0,.16,len(line))
        points=line.copy()
        t=np.linspace(0,1,6)[None,:,None]
        extra=(line[:,-1]-line[:,-2])[:,None,:]
        points+=t*t*extra*rng.uniform(.05,.67,(len(line),1,1))
        points+=direction[:,None,:]*width[:,None,None]*np.sin(t*2.66)*(.53+.28*k)
        points+=t*rng.normal(0,.006,(len(line),1,3))
        ribbon(points,direction,width*(1-.14*k),pigment*(1+.093*k),J[starts],W[starts],twist,k==2)
    print('Guides',len(starts))

def undercoat():
    # Short combed hairs emerge from sampled skin triangles around the nose bridge,
    # outer cheeks, neck and shoulders. Keep eye discs and the lip line clear.
    P,N,U,C,J,W,F=geo(hide)
    tri=P[F]
    x,y,z=tri.mean(1).T
    mask=((y>2.022)&(z<.975)&(abs(x)<.921))|((y>2.318)&(z<1.116))
    mask&=~((abs(x)<.236)&(y<2.314)&(z>.848))
    area=np.linalg.norm(np.cross(tri[:,1]-tri[:,0],tri[:,2]-tri[:,0]),axis=1)*mask
    count=3460
    f=F[rng.choice(len(F),size=count,p=area/area.sum())]
    bary=rng.dirichlet([1,1,1],count)[:,:,None]
    root=(P[f]*bary).sum(1)
    normal=unit((N[f]*bary).sum(1))
    joints,weight=weights(J[f].reshape(count,-1),(W[f]*bary).reshape(count,-1))
    x,y,z=root.T
    above=(y>2.31)&(z>.53)
    direction=unit(np.stack([np.sign(x)*.31,np.where(above,.34,-.64),np.full(count,-.78)],1))
    tangent=unit(direction-normal*(direction*normal).sum(1,keepdims=True)+rng.normal(0,.062,(count,3)))
    length=rng.uniform(.063,.14,(count,1))*np.where(z>.91,.57,1)[:,None]
    width=length[:,0]*rng.uniform(.128,.239,count)
    t=np.linspace(0,1,5)[None,:,None]
    path=root[:,None,:]+length[:,None,:]*(t*tangent[:,None,:]+normal[:,None,:]*(.54*t-.259*t*t))
    tint=rng.uniform(.063,.147,(count,1))*np.array([[.914,.948,1.]])
    ribbon(path,normal,width,tint,joints,weight,rng.normal(0,.289,count))

def scar():
    # Sample a pair of healed cuts on the left side of the frontal bone.
    P,N,U,C,J,W,F=geo(hide)
    tri=P[F]
    tri=tri[(J[F[:,0],0]==5)&(tri[:,:,1].min(1)>2.231)]
    p,q,r=tri.transpose(1,0,2)
    a=q-p;b=r-p
    det=a[:,0]*b[:,1]-a[:,1]*b[:,0]
    det[abs(det)<1e-11]=np.nan
    for j in range(2):
        pts=[]
        for t in np.linspace(0,1,39):
            x=.012+.102*t+j*.029+.0017*np.sin(23*t)
            y=2.508-(.166+j*.011)*t-.024*j
            u=((x-p[:,0])*b[:,1]-(y-p[:,1])*b[:,0])/det
            v=((y-p[:,1])*a[:,0]-(x-p[:,0])*a[:,1])/det
            valid=(u>=0)&(v>=0)&(u+v<=1)
            if not valid.any():continue
            z=(p[:,2]+a[:,2]*u+b[:,2]*v)[valid].max()
            pts.append([x,y,z+.0014])
        P0=np.array(pts)
        n=len(pts);k=7
        t=np.linspace(.003,.997,n)[:,None,None]
        w=np.sin(t*np.pi)**.66*(.005 if j else .008)*(1+.066*np.sin(t*52))
        tangent=unit(np.gradient(P0,axis=0))
        U=unit(np.cross(tangent,[0,0,1]))
        normal=unit(np.cross(U,tangent))
        dist=np.array([-1,-.72,-.38,0,.38,.72,1])[None,:,None]
        height=np.array([-.41,.27,.48,.061,.41,.16,-.41])[None,:,None]
        vertices=P0[:,None,:]+w*(U[:,None,:]*dist+normal[:,None,:]*height)
        nr=unit(np.cross(np.gradient(vertices,axis=1),np.gradient(vertices,axis=0)))
        uv=np.concatenate(np.broadcast_arrays(t*.51,dist*.121+.3),2)
        col=(np.array([[61,44,45],[97,68,67],[123,88,82],[52,25,24],[123,88,82],[98,66,62],[61,44,45]])/255.)**2.2
        palette=np.broadcast_to(col[None,:,:],(n,k,3))
        joints=np.tile([5,0,0,0],(n*k,1));weights=np.tile([1.,0,0,0],(n*k,1))
        i=np.arange(n*k).reshape(n,k)[:-1,:-1].reshape(-1,1)
        faces=(i+np.array([0,1,k,1,k+1,k])).reshape(-1,3)
        sections.append(([val.reshape(-1,val.shape[-1]) for val in [vertices,nr,uv,palette]]+[joints,weights],faces))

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
sections=[]
if __name__=='__main__':
    reshape();undercoat();scar()
    idx=len(D['images'])
    D['images'].append(dict(name='T_FrostHowler_GuardAtlas',bufferView=view(guard_atlas()),mimeType='image/png'))
    D['textures'].append(dict(source=idx))
    D['materials'].append(dict(name='M_FrostHowler_GuardCards',doubleSided=True,alphaMode='MASK',alphaCutoff=.36,pbrMetallicRoughness=dict(metallicFactor=0,roughnessFactor=.88,baseColorTexture=dict(index=len(D['textures'])-1))))
    extend(len(D['materials'])-1,cards)
    extend(0,sections)
    save()


