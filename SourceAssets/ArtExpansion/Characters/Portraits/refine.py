"""Optional non-destructive facial pass following Cast expressions. Defaults to validation only."""
from pathlib import Path
import json,struct,argparse,hashlib,io
import numpy as np
from PIL import Image
root=Path(__file__).resolve().parent
def chunk(g,b,i):
    v=g['bufferViews'][i]
    n=v.get('byteOffset',0)
    return bytes(b[n:n+v['byteLength']])
def attribute(g,b,i):
    acc=g['accessors'][i]
    return np.frombuffer(chunk(g,b,acc['bufferView']),dtype={5126:'<f4',5123:'<u2',5125:'<u4'}[acc['componentType']]).reshape(acc['count'],-1).copy()
def replace(g,b,i,a):
    assert np.isfinite(a).all()
    acc=g['accessors'][i]
    assert acc['componentType']==5126 and len(a)==acc['count']
    v=g['bufferViews'][acc['bufferView']]
    off=v.get('byteOffset',0)
    data=a.astype('<f4').tobytes()
    assert len(data)==v['byteLength']
    b[off:off+len(data)]=data
    if 'min' in acc:
        acc.update(min=a.min(axis=0).tolist(),max=a.max(axis=0).tolist())
def protected(g,b):
    """Fingerprint all animation and morph samples, skin weights and bind matrices."""
    mesh=g['meshes'][0]
    names=mesh['extras']['targetNames']
    assert names==['Blink_L','Blink_R','Squint','BrowDraw','BrowRaise','Smile','LipPress','JawOpen']
    check=hashlib.sha256()
    ids=set()
    for p in mesh['primitives']:
        assert len(p['targets'])==len(names)
        for target in p['targets']:ids.update(target.values())
        ids.update((p['attributes']['JOINTS_0'],p['attributes']['WEIGHTS_0'],p['indices']))
    for clip in g['animations']:
        for s in clip['samplers']:ids.update((s['input'],s['output']))
    ids.add(g['skins'][0]['inverseBindMatrices'])
    check.update(json.dumps([g['nodes'],g['skins'],g['animations'],mesh['weights'],mesh['extras']]).encode())
    for i in sorted(ids):check.update(chunk(g,b,g['accessors'][i]['bufferView']))
    return check.digest()

def process(path,dest,also=None):
    raw=path.read_bytes()
    end=20+struct.unpack_from('<I',raw,12)[0]
    g=json.loads(raw[20:end])
    b=bytearray(raw[end+8:])
    before=protected(g,b)
    if also is not None:also(g,b,path.stem)
    refine(g,b,path.stem)
    assert protected(g,b)==before
    g['buffers'][0]['byteLength']=len(b)
    if dest is not None:
        dest.mkdir(parents=True,exist_ok=True)
        j=json.dumps(g,separators=(',',':')).encode()
        j+=b' '*(-len(j)%4)
        with (dest/path.name).open('xb') as h:
            h.write(struct.pack('<4sIII4s',b'glTF',2,28+len(j)+len(b),len(j),b'JSON'))
            h.write(j)
            h.write(struct.pack('<I4s',len(b),b'BIN\0'))
            h.write(b)
    print(path.stem,'8 morphs + skin + clip verified',flush=True)

def smooth(x):
    y=np.clip(x,0,1)
    return y*y*(3-2*y)


# Added lateral fullness at chin, corner correction, hairline offset, fringe part, age.
profile={
    'Kaelen':(.001,.001,.039,1,33),'Smith':(.0005,.001,.021,-1,49),
    'Farmer':(.002,.001,.019,1,64),'Guard':(.0005,.002,.014,1,40),
    'Elder':(.004,.006,.008,1,77),'Merchant':(.005,-.0028,.007,-1,31),
    'Healer':(.003,.0014,.006,1,38),'Hunter':(.002,.001,.011,-1,28),
    'Innkeeper':(-.0015,.001,.008,-1,48),'Stablehand':(.003,.0003,.025,1,21),
    'Wayfarer':(.002,.001,.022,1,45)}

def refine(g,buf,role):
    key=role.removesuffix('Tailored').removesuffix('Master').removesuffix('Trail')
    fullness,mouth,lift,part,age=profile[key]
    slots={g['materials'][q['material']]['name']:q for q in g['meshes'][0]['primitives']}
    def arr(slot,channel):return attribute(g,buf,slots[slot]['attributes'][channel])
    def setarr(slot,channel,a):replace(g,buf,slots[slot]['attributes'][channel],a)
    eyes=arr('eyes','POSITION')
    half=eyes[eyes[:,0]>0]
    ex,ey,ez=(half.min(0)+half.max(0))*.5
    female=ez<.122
    uv=arr('eyes','TEXCOORD_0')
    # Keep both pupils on a shared forward axis and increase the visible iris modestly.
    uv[:,0]=.5+(uv[:,0]-.5)*.926
    uv[:,1]=.449+(uv[:,1]-.449)*.93+(.005 if female else .001)
    setarr('eyes','TEXCOORD_0',uv)
    p=arr('skin','POSITION')
    x,y,z=p.T
    h=y-ey
    side=np.sign(x)
    a=np.abs(x)
    front=smooth((z-ez+.048)/.046)
    def zone(cx,cy,s,t):
        return front*np.exp(-((a-cx)/s)**2-((h-cy)/t)**2)
    temple=zone(.059,-.024,.019,.019)
    cheek=zone(.046,-.051,.025,.022)
    jaw=zone(.043,-.084,.024,.025)
    lip=zone(.021,-.066,.015,.014)
    nose=zone(.002,-.039,.014,.022)
    brow=zone(.023,.017,.026,.012)
    lid=zone(ex,.002,.015,.005)
    crease=zone(.027,-.064,.035,.009)
    # Reduce planar changes at the cheek and chin without scaling the whole skeleton.
    x+=side*(fullness*jaw+.0023*cheek-.0029*temple)
    z+=.0017*cheek-.0024*temple-.0012*brow-.0028*nose
    y+=mouth*lip-.00057*lid-.00076*brow+.0006*nose
    y-=.23*(h+.066)*crease
    if key=='Elder':
        y+=.0025*zone(.024,-.073,.011,.014)
        z-=.002*zone(.02,-.075,.022,.011)
    # Fair the midface only. Keep lip and eyelid loops intact.
    i=attribute(g,buf,slots['skin']['indices']).reshape(-1,3)
    weight=np.clip(.33*temple+.31*cheek+.17*jaw,0,.49)
    target=np.zeros_like(p)
    count=np.zeros(len(p))
    for k in range(3):
        np.add.at(target,i[:,k],p[i[:,(k+1)%3]]+p[i[:,(k+2)%3]])
        np.add.at(count,i[:,k],2)
    p+=weight[:,None]*(target/np.maximum(1,count[:,None])-p)
    tri=p[i]
    fn=np.cross(tri[:,1]-tri[:,0],tri[:,2]-tri[:,0])
    normals=np.zeros_like(p)
    for k in range(3):np.add.at(normals,i[:,k],fn)
    unit=lambda v:v/np.maximum(np.linalg.norm(v,axis=1,keepdims=True),1.e-12)
    n=unit(.37*arr('skin','NORMAL')+.63*unit(normals))
    setarr('skin','POSITION',p)
    setarr('skin','NORMAL',n)

    # Existing strand topology from portrait.py, retaining indices and expression correspondence.
    strands=arr('brows','POSITION')
    assert len(strands) in (23188,39823,27988)
    crown=strands[-20500:]
    x,y,z=crown.T
    h=y-ey
    forehead=smooth((z-.026)/.07)*smooth((h+.01)/.057)
    over=smooth((h-.074)/.043)
    span=np.clip(h/.124,0,1)
    # Sweep the fringe to break up even spacing at the hairline.
    fringe=forehead*(1-over)
    x+=part*fringe*(.009+.004*np.cos(58*x+3*part))+.0027*np.sin(74*h+31*x)*(1-over)
    z+=lift*forehead*(1-.65*over)+.002*np.sin(79*x+54*h)*fringe
    y+=.006*fringe*np.sin(45*x+2*part)
    if key=='Kaelen':
        y-=.005*over
        z-=.003*over
    if key in ('Guard','Farmer','Stablehand'):
        y-=.004*over
    # Add restrained breakup to the ends of existing locks.
    tips=crown[:-910].reshape(-1,10,3,3)
    drift=np.random.default_rng(age).uniform(-.005,.005,(len(tips),1,1,3))
    tips+=drift*np.linspace(0,1,10)[None,:,None,None]**5
    brows=strands[-23188:-20500]
    brows[:,1]-=.0014
    brows[:,2]-=.00075
    beard=strands[:-23188]
    if len(beard):
        ax=np.abs(beard[:,0])
        lower=smooth(((ey-.072)-beard[:,1])/.031)
        beard[:,0]+=np.sign(beard[:,0])*lower*fullness*.48
        beard[:,2]+=.0015*lower+.0016*np.sin(159*beard[:,0]+73*beard[:,1])*lower
        beard[:,1]+=mouth*np.exp(-((ax-.021)/.015)**2-((beard[:,1]-ey+.066)/.014)**2)
    setarr('brows','POSITION',strands)
    # A little pigment at the scalp and chin keeps pale roots from breaking through.
    c=arr('skin','COLOR_0')
    x,y,z=p.T
    roots=smooth((y-ey-.049)/.038)
    c[:,:3]*=(1-roots*.48)[:,None]
    if len(beard):
        jawmask=smooth((ey-y-.073)/.024)*smooth((z-ez+.036)/.031)
        c[:,:3]*=(1-.21*jawmask)[:,None]
    setarr('skin','COLOR_0',c)
    g['buffers'][0]['byteLength']=len(buf)

if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--out',type=Path)
    cli.add_argument('--src',type=Path,default=root.parent/'Cast')
    cli.add_argument('stems',nargs='*')
    args=cli.parse_args()
    paths=[args.src/(name+'.glb') for name in args.stems] if args.stems else sorted(args.src.glob('*Tailored.glb'))
    if not paths:cli.error('No Cast GLBs found')
    if args.out and args.out.resolve()==args.src.resolve():cli.error('Choose a fresh destination')
    for f in paths:process(f,args.out)

