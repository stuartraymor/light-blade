"""Portrait pass. Rebuild each character GLB without altering costume sections or animation."""
from pathlib import Path
import os,sys,io,json,struct
import numpy as np
from PIL import Image, ImageDraw
sys.dont_write_bytecode=True
root=Path(__file__).resolve().parent
sys.path.insert(0,str(root.parent))
from verify_wardrobe import parse
# age, hair tone in linear light, iris, nose width, bridge length, cheek depth, jaw width, eyelid tilt, lip curvature, hair sweep, beard length
profiles={
'Kaelen':(33,[.067,.035,.019],[95,119,93],.04,.003,.002,.092,.001,.001,-1,.026),
'Smith':(49,[.054,.03,.019],[105,70,45],.16,-.002,.006,.099,-.001,-.002,-1,.061),
'Farmer':(64,[.21,.155,.1],[110,121,108],.05,.004,-.002,-.088,-.002,.002,1,.041),
'Merchant':(31,[.048,.019,.011],[105,66,25],-.1,.002,.003,-.043,.001,.003,1,0),
'Guard':(40,[.084,.045,.019],[86,94,97],.095,.005,.002,.062,.001,-.002,1,.013),
'Hunter':(28,[.172,.048,.019],[63,106,76],.03,-.003,.004,.044,.002,.0005,-1,0),
'Innkeeper':(48,[.059,.027,.014],[87,60,35],.09,-.003,.006,.026,-.001,.004,-1,0),
'Healer':(38,[.235,.131,.049],[80,99,115],-.078,.001,.002,-.052,.001,.001,1,0),
'Wayfarer':(45,[.026,.018,.012],[80,64,50],.11,.004,-.002,.038,-.001,-.001,1,.043),
'Stablehand':(21,[.165,.064,.021],[118,89,51],-.065,-.004,.003,-.068,.001,.002,-1,.002),
'Elder':(77,[.27,.235,.191],[100,114,106],.085,.005,-.005,-.04,-.002,-.002,1,0)}
def unit(v):
    return v/np.maximum(np.linalg.norm(v,axis=-1,keepdims=True),1e-9)
def pack(data):
    j=len(g['bufferViews'])
    g['bufferViews'].append(dict(buffer=0,byteOffset=len(buf),byteLength=len(data)))
    buf.extend(data);buf.extend(bytes(-len(buf)%4))
    return j

def texture(index,im,tag):
    data=io.BytesIO()
    im.save(data,format='JPEG',quality=94,subsampling=0)
    img=g['images'][index]
    img.update(name=role+'_'+tag,bufferView=pack(data.getvalue()),mimeType='image/jpeg')
def image(index):
    view=g['bufferViews'][g['images'][index]['bufferView']]
    a=view['byteOffset']
    return Image.open(io.BytesIO(buf[a:a+view['byteLength']])).convert('RGB')
def write(index,x,position=False):
    a=g['accessors'][index]
    x=np.asarray(x,dtype={5126:'<f4',5123:'<u2',5125:'<u4'}[a['componentType']])
    a.update(count=len(x),bufferView=pack(x.tobytes()))
    if position:a.update(min=x.min(0).tolist(),max=x.max(0).tolist())

def decals():
    # Existing MPFB facial UV island, at four times the authored texel density.
    pbr=mat['skin']['pbrMetallicRoughness']
    index=pbr['baseColorTexture']['index']
    src=image(index).resize((4096,4096),Image.Resampling.BICUBIC)
    box=(2864,1520,4096,2720)
    face=np.asarray(src.crop(box),dtype='f')
    yy,xx=np.indices(face.shape[:2],dtype='f')
    x=529.2-380-yy*.25
    y=716+xx*.25-858
    a=np.abs(x)
    def spot(dx,dy,rx,ry):
        return np.exp(-((a-dx)/rx)**2-((y-dy)/ry)**2)
    # Shading along tear troughs, lips, upper socket, nose and laugh lines.
    cheek=spot(57,22,24,18)
    nose=spot(0,37,18,16)
    flush=.1*nose+.074*cheek+.024*spot(36,12,18,6)
    veins=spot(32,0,24,13)
    fold=spot(15+(y-40)*.52,56,1.3,15)
    lip=spot(0,59,18,6)
    shadow=.27*spot(35,-3,19,6)+.14*spot(9,44,5,3)+.094*veins+.26*spot(0,60,22,1.3)+.11*spot(0,73,17,3)
    furrow=spot(11,-23,1.5,12)+fold
    for k in range(4):
        furrow+=spot(22,-32-k*7+.08*a+1.2*np.sin(.19*x+k),33,.52)
        furrow+=spot(57,(a-46)*(.21*k-.22)+3,11,.51)
    weather=np.clip((age-24)/52,.035,1)
    grit=rng.normal(size=x.shape).astype('f')
    fine=np.clip(grit-1.06,0,2.6)
    specks=Image.new('L',src.crop(box).size)
    painter=ImageDraw.Draw(specks)
    for i in range(920 if role in ('Hunter','Stablehand','Farmer') else 360):
        a0,b0=rng.normal([639,594],[113,180]);r=rng.uniform(.5,3.65)
        painter.ellipse([a0-r,b0-r,a0+r,b0+r],fill=int(rng.uniform(10,73)))
    pigment=np.asarray(specks,dtype='f')/255
    mask=np.clip(spot(0,34,96,100)*3,0,1)
    scars=np.zeros_like(x)
    if role in ('Guard','Kaelen','Smith','Hunter'):
        scars=np.exp(-((x-49+.34*y+.5*np.sin(y*.44))/.95)**2-((y-11)/26)**2)
    face*=1+(flush[...,None]*np.array([.24,-.74,-.94]))
    face*=1+lip[...,None]*np.array([-.04,-.21,-.17])
    value=(1-shadow-.175*weather*furrow-.032*fine-pigment+.018*grit+.12*scars)
    if beard:
        stubble=spot(38,77,40,30)+spot(6,83,23,15)+spot(11,52,13,5)
        value-=.13*stubble*(1-lip)*np.clip(1+.63*grit,0,2)
    face*=(1+(value-1)*mask)[...,None]
    src.paste(Image.fromarray(np.clip(face,0,255).astype('uint8')),box)
    texture(index,src,'Complexion')
    del src,face
    # High frequency pore structure and crease direction in tangent space.
    height=(-.23*fine-.65*weather*furrow-.4*scars+.027*grit)*mask
    dy,dx=np.gradient(height)
    relief=unit(np.stack([-dx,dy,np.ones_like(dx)],-1))
    normal=Image.new('RGB',(4096,4096),(128,128,255))
    normal.paste(Image.fromarray(((relief+1)*127.5).astype('uint8')),box)
    texture(mat['skin']['normalTexture']['index'],normal,'Dermis')
    mat['skin']['normalTexture']['scale']=.69
    pbr['roughnessFactor']=.65
    # Iris centered lower within the eyeball to meet the midpoint between the lids.
    y,x=(np.indices((512,512),dtype='f')-255.5)/512
    y+=.051
    r=np.hypot(x,y); t=np.arctan2(y,x)
    radial=np.sin(t*78+np.sin(7*t)*5+r*19)+.64*np.cos(131*t+r*47)
    sclera=np.array([205,193,175])*(1-.42*np.clip(2*r,0,1))[...,None]
    pigment=np.asarray(iris)*(1+.16*radial+.18*np.cos(t*5)-.4*np.clip((r-.106)*42,0,1))[...,None]
    pigment+=(np.exp(-((r-.066)/.014)**2)*.18)[...,None]*[202,101,29]
    color=np.where((r<.137)[...,None],pigment,sclera)
    color=np.where((r<.057)[...,None],[10,8,7],color)
    spotlit=np.exp(-((x+.041)**2+(y+.047)**2)/.000061)
    color+=spotlit[...,None]*171
    eye=mat['eyes']['pbrMetallicRoughness']
    texture(eye['baseColorTexture']['index'],Image.fromarray(color.clip(0,255).astype('uint8')),'Iris')
    eye['roughnessFactor']=.19


def sculpt():
    section=mesh['eyes']['attributes']
    eye=r(section['POSITION']).copy()
    right=eye[eye[:,0]>0]
    global eyeline,pupil
    pupil=(right.min(0)+right.max(0))*.5
    eyeline=pupil[1]
    eye[:,2]+=.0011
    write(section['POSITION'],eye,True)
    ids=mesh['skin']['attributes']
    xyz=r(ids['POSITION']).copy()
    n=r(ids['NORMAL'])
    c=r(ids['COLOR_0']).copy()
    x,y,z=xyz.T
    h=y-eyeline
    ax=abs(x)
    def zone(dx,dy,rx,ry):
        return np.exp(-((ax-dx)/rx)**2-((h-dy)/ry)**2)*np.clip((z-.057)/.043,0,1)
    nose=zone(.003,-.037,.017,.024)
    chin=zone(.034,-.087,.037,.024)
    lips=zone(.021,-.063,.009,.012)
    socket=zone(pupil[0],-.002,.02,.012)
    brow=zone(.031,.016,.022,.009)
    temple=zone(.063,.012,.012,.027)
    malar=zone(.048,-.026,.022,.017)
    under=zone(.034,-.013,.018,.005)
    forehead=zone(.023,.044,.042,.016)
    sag=max(0,(age-30)/50)
    x+=nose*(width*x+.0016*sweep)+chin*x*jaw+np.sign(x)*.0015*malar
    y+=(smile+(.006 if role=="Elder" else 0))*lips+.0014*nose+socket*(ax-pupil[0])*tilt*58-.0038*sag*chin
    z+=bridge*nose+cheek*malar+.0029*brow+.0026*chin-.0028*temple+.0016*sag*under
    z+=sag*.00037*np.cos(h*1010+x*19)*forehead
    c[:,:3]*=(1-.084*temple-.078*under-.072*sag*chin)[:,None]
    i=r(mesh['skin']['indices']).reshape(-1,3)
    tri=xyz[i]
    fn=np.cross(tri[:,1]-tri[:,0],tri[:,2]-tri[:,0])
    smooth=np.zeros_like(n)
    for k in range(3):np.add.at(smooth,i[:,k],fn)
    n=unit(.41*n+.59*unit(smooth))
    write(ids['POSITION'],xyz,True)
    write(ids['COLOR_0'],c.clip(0,1))
    write(ids['NORMAL'],n)
    return xyz,n

def locks(points,widths,color):
    """Tapered facets with smooth normals and a stable binormal, jointly head-weighted."""
    p=np.asarray(points)
    count,steps,_=p.shape
    tangent=unit(np.gradient(p,axis=1))
    basis=np.zeros((count,1,3));basis[:,0,0]=1
    basis[abs(tangent[:,0,0])>.9]=[0,0,1]
    side=unit(np.cross(tangent,basis))
    across=unit(np.cross(tangent,side))
    angle=np.arange(3)*np.pi*2/3
    n=side[:,:,None,:]*np.cos(angle)[None,None,:,None]+across[:,:,None,:]*np.sin(angle)[None,None,:,None]
    q=p[:,:,None,:]+np.asarray(widths)[:,:,None,None]*n
    a=np.arange(count*steps*3).reshape(count,steps,3)[:,:-1]
    b=np.roll(a,-1,axis=-1)
    i=np.stack([a,b,a+3,b,b+3,a+3],axis=-1).reshape(-1,3)
    c=np.repeat(np.asarray(color).reshape(count,3),steps*3,axis=0)
    chunks.append((q.reshape(-1,3),n.reshape(-1,3),c,i))

def hair(xyz,n):
    global chunks
    chunks=[]
    # Select the jaw and grow facial hair with grain along the lower cheek.
    x,y,z=xyz.T
    dy=y-eyeline
    if beard:
        mask=(dy<-.042)&(dy>-.13)&(z>.068)&(n[:,1]<.58)
        mask&=~((abs(x)<.032)&(dy>-.079)&(dy<-.058))
        mask&=~((abs(x)<.019)&(dy>-.05))
        mask&=(abs(x)<.03)|(dy<-.079+abs(x)*.43)
        ids=np.where(mask)[0]
        ids=rng.choice(ids,860 if beard>.01 else 320)
        anchors=xyz[ids]+rng.normal(size=(len(ids),3))*.0014
        v=n[ids]
        stache=(dy[ids]>-.061)&(abs(x[ids])<.036)
        L=np.where(stache,min(beard,.009),beard)*rng.uniform(.58,1.21,len(ids))
        t=np.linspace(0,1,5)[None,:,None]
        bend=np.column_stack([np.where(stache,np.sign(x[ids])*.75,-x[ids]*4),-np.ones(len(ids)),rng.normal(.02,.13,len(ids))])
        p=anchors[:,None,:]+v[:,None,:]*(-.0015+.006*np.sin(t*2.36))+L[:,None,None]*t*bend[:,None,:]
        sizes=rng.uniform(.0007,.0018,len(ids))[:,None]*np.array([.6,1.,.82,.51,.05])
        c=haircolor*rng.uniform(.4,1.52,(len(ids),1))
        c[rng.random(len(c))<max(0,(age-37)/120)]=[.25,.212,.169]
        locks(p,sizes,c)
    if beard>.01:
        # Grow a contiguous moustache from the upper lip rather than the sideburns.
        count=249
        a=rng.uniform(-.023,.023,count)
        start=np.empty((count,3))
        for k,u in enumerate(a):
            v=eyeline-.055-.004*abs(u/.023)
            mask=((x-u)**2+(y-v)**2<.003**2)
            start[k]=[u,v,z[mask].max(initial=pupil[2]+.021)]
        t=np.linspace(0,1,5)[None,:,None]
        end=np.column_stack([np.sign(a)*.009,-.007-.006*abs(a/.023),-.006*abs(a/.023)])
        p=start[:,None,:]+end[:,None,:]*t
        p[:,:,2]+=.004*np.sin(t[:,:,0]*2.85)-.001
        locks(p,np.tile([.0012,.0014,.0012,.00075,.00012],(count,1)),haircolor*rng.uniform(.54,1.15,(count,1)))
    # Project brows to the actual forehead surface on either side.
    for sign in [-1,1]:
        t=rng.uniform(0,1,112)
        x0=sign*(.012+.042*t)
        h0=eyeline+.014+.008*np.sin(t*2.72)+rng.normal(0,.0017,len(t))
        z0=[]
        for u,v in zip(x0,h0):
            d=(x-u)**2+(y-v)**2
            z0.append(z[d<.006**2].max(initial=pupil[2]+.006))
        rootpoints=np.column_stack([x0,h0,z0])
        t1=np.linspace(0,1,4)[None,:,None]
        end=np.column_stack([sign*(.004+.004*t),.006-.011*t,-.006*t])
        p=rootpoints[:,None,:]+t1*end[:,None,:]
        p[:,:,2]+=.0014*np.sin(t1[:,:,0]*3)-.0006
        locks(p,np.tile([.00045,.00082,.00053,.0001],(len(t),1)),haircolor*.65*rng.uniform(.55,1.5,(len(t),1)))
    # Individual swept locks. Split the shape into a dark underlayer and a softer outer mass.
    lengths={'Hunter':.142,'Healer':.095,'Elder':.11,'Merchant':.172,'Innkeeper':.106,'Stablehand':.052,'Smith':.053,'Farmer':.069,'Guard':.032,'Wayfarer':.108,'Kaelen':.036}
    for layer,m in enumerate([252,295,106]):
        a0=(np.arange(m)*2*np.pi/m+rng.normal(0,.024,m))[:,None]
        v=np.linspace(0,1,10)[None,:]
        front=np.maximum(0,np.cos(a0))
        lower=.053-.145*(1-np.cos(a0))-.012*np.sin(3*a0+1.6*sweep)
        lower=np.maximum(-.103,lower)
        lower+=rng.normal(0,.0045,(m,1))
        t=np.minimum(1,v*1.31)
        swept=sweep*(.41+.26*np.cos(a0*3)+rng.normal(0,.073,(m,1)))
        a=a0+swept*(1-t)+np.sin(6*t+a0)*.051
        theta=np.pi/2*(1-t)+np.arcsin(lower/.124)*t
        lift=.0033*layer+.0035*np.sin(t*np.pi)+rng.normal(0,.0017,(m,1))
        if role=='Kaelen':lift-=.012
        # Break up the temple silhouette with swept wisps and curled ends.
        tail=np.maximum(0,v*1.31-1)/.31
        length=(.009+lengths[role]*(1-front**.5))*rng.uniform(.58,1.2,(m,1))
        sx=.087+lift
        sy=.115+lift
        sz=.113+lift
        p=np.stack([(sx*np.cos(theta)+.009*tail)*np.sin(a)+.012*tail*np.sin(5*v+a0),
                    eyeline+sy*np.sin(theta)-tail*length,
                    .027+(sz*np.cos(theta)+.008*tail)*np.cos(a)-.028*tail*tail],-1)
        size=rng.uniform(.68,1.19,(m,1))*[.0069,.0037,.0011][layer]*np.array([.51,.81,1,1,.97,.87,.8,.67,.44,.02])
        col=haircolor*rng.uniform(.4,1.56,(m,1))*(.64+.34*layer)
        gray=rng.random(m)<max(0,(age-35)/147)
        col[gray]=np.asarray([.255,.226,.183])*rng.uniform(.54,1.12,(gray.sum(),1))
        locks(p,size,col)
    # Dark contiguous foundation follows the individual hairline.
    u,v=np.meshgrid(np.linspace(0,np.pi*2,65),np.linspace(.0,.994,14))
    lower=np.maximum(-.103,.055-.145*(1-np.cos(u))-.012*np.sin(3*u+1.6*sweep))
    t=np.arcsin(lower/.124)*(1-v)+np.pi/2*v
    normal=np.stack([np.cos(t)*np.sin(u),np.sin(t),np.cos(t)*np.cos(u)],-1).reshape(-1,3)
    radii=[.079,.104,.1] if role=='Kaelen' else [.087,.115,.111]
    p=normal*radii+[0,eyeline,.027]
    a=np.arange(65*14).reshape(14,65)[:-1,:-1]
    i=np.stack([a,a+1,a+66,a,a+66,a+65],axis=-1).reshape(-1,3)
    chunks.append((p,normal,np.tile(haircolor*.39,(len(p),1)),i))
    sec=mesh['brows']
    ids=sec['attributes']
    coords,normals,colors=(np.concatenate(v) for v in list(zip(*chunks))[:3])
    indices=np.concatenate([t[3]+offset for t,offset in zip(chunks,np.cumsum([0]+[len(f[0]) for f in chunks]))])
    size=len(coords)
    write(ids['POSITION'],coords,True);write(ids['NORMAL'],normals)
    write(ids['TEXCOORD_0'],coords[:,:2]*3)
    write(ids['COLOR_0'],np.column_stack([colors.clip(0,1),np.ones(size)]))
    write(ids['JOINTS_0'],np.tile([44,0,0,0],(size,1)))
    write(ids['WEIGHTS_0'],np.tile([1,0,0,0],(size,1)))
    write(sec['indices'],indices.ravel())
    mat['brows']['pbrMetallicRoughness'].update(baseColorFactor=[1,1,1,1],roughnessFactor=.56)


def build(path):
    global g,r,mesh,mat,rng,buf,role,age,haircolor,iris,width,bridge,cheek,jaw,tilt,smile,sweep,beard
    role=path.stem.removesuffix('Master').removesuffix('Trail')
    age,haircolor,iris,width,bridge,cheek,jaw,tilt,smile,sweep,beard=profiles[role]
    haircolor=np.array(haircolor)
    rng=np.random.default_rng(2700+age)
    raw=path.read_bytes()
    buf=bytearray(raw[28+struct.unpack_from('<I',raw,12)[0]:])
    g,r=parse(path)
    assert g['nodes'][44]['name']=='head'
    mat={m['name']:m for m in g['materials']}
    mesh={g['materials'][m['material']]['name']:m for m in g['meshes'][0]['primitives']}
    hair(*sculpt())
    decals()
    label=path.stem+'Portrait'
    g['nodes'][-1]['name']=g['meshes'][0]['name']=label
    g['buffers'][0]['byteLength']=len(buf)
    j=json.dumps(g,separators=(',',':')).encode()
    j+=b' '*(-len(j)%4)
    result=struct.pack('<4sIII4s',b'glTF',2,28+len(j)+len(buf),len(j),b'JSON')+j+struct.pack('<I4s',len(buf),b'BIN\0')+buf
    target=root/(label+'.glb')
    target.write_bytes(result)
    prev,_=parse(path)
    d,read=parse(target)
    assert prev['animations']==d['animations'] and prev['skins']==d['skins']
    assert prev['nodes'][:53]==d['nodes'][:53]
    assert np.array_equal(read(0),r(0))
    triangles=0
    for slot,item in mesh.items():
        ids=item['attributes']
        size=len(read(ids['POSITION']))
        idx=read(item['indices'])
        assert idx.max()<size and len(idx)%3==0
        triangles+=len(idx)//3
        for key,k in ids.items():
            a=read(k)
            assert len(a)==size and np.isfinite(a).all()
            if key=='NORMAL':assert np.allclose(np.linalg.norm(a,axis=1),1,atol=.0001)
            if slot not in ('brows','skin','eyes'):assert np.array_equal(a,r(k))
        assert np.allclose(read(ids['WEIGHTS_0']).sum(1),1)
    print(label,triangles,'triangles',len(result),'bytes',flush=True)
if __name__=='__main__':
    sources=root.parent/'Artisans'
    for item in ([sources/(s+'.glb') for s in sys.argv[1:]] or sorted(sources.glob('*.glb'))):
        build(item)



