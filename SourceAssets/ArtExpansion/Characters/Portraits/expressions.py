"""Optional neutral facial blend shapes for Tailored characters. Dry run by default."""
from pathlib import Path
import argparse,json,struct,sys
sys.dont_write_bytecode=True
import numpy as np
root=Path(__file__).resolve().parent
sys.path.insert(0,str(root.parent))
from verify_wardrobe import parse

names=['Blink_L','Blink_R','Squint','BrowDraw','BrowRaise','Smile','LipPress','JawOpen']
# Hand-tuned age and character response. Positive glTF X is the character's left.
profiles={
'KaelenTrail':(.78,.72,1.10),'SmithMaster':(.70,.78,1.12),
'FarmerMaster':(.68,1.05,.76),'MerchantMaster':(1.02,1.06,.95),
'GuardMaster':(.82,.68,1.12),'HunterMaster':(1.,.83,1.04),
'InnkeeperMaster':(.96,1.07,.89),'HealerMaster':(.88,.87,.82),
'WayfarerMaster':(.92,.87,1.),'StablehandMaster':(1.02,1.03,.9),
'ElderMaster':(.62,.78,.69)}

def smooth(x):
    x=np.clip(x,0,1)
    return x*x*(3-2*x)

def shapes(p,center,role,locks):
    opening,grin,expression=profiles[role]
    x,y,z=p.T
    h=y-center[1]
    a=np.abs(x)
    dx=a-center[0]
    side=np.sign(x)
    female=center[2]<.122
    # Restrict changes to the front of the face. Preserve neck, scalp and hands.
    mask=smooth((z-center[2]+.047)/.042)*smooth((.088-a)/.024)*smooth((.077-h)/.023)
    mask*=smooth((h+(.191 if locks else .145))/.026)
    if locks:mask*=smooth((z-center[2]+.018)/.019)
    def zone(ax,hy,rx,ry):
        return mask*np.exp(-((a-ax)/rx)**2-((h-hy)/ry)**2)
    def delta(u=0,v=0,w=0):
        d=np.stack(np.broadcast_arrays(u,v,w,h)[0:3],axis=1)
        d[np.abs(d)<.000001]=0
        return d.astype('<f4')
    eye=smooth((.018-abs(dx))/.009)*smooth((.015-np.abs(h+.002))/.006)
    eye*=smooth((z-center[2]-.003)/.007)
    if locks:eye*=0
    # Move lid margins towards the same curved crease, keep the lid in front of the globe.
    seam=-.0038+.0015*(dx/.014)**2
    halfgap=.0053 if female else .00435
    movement=np.where(h>-.002,-np.minimum(np.maximum(h-seam+.00032,0),halfgap+.0023),
                      np.minimum(np.maximum(seam-h+.00016,0),halfgap-.0012))
    for sign in (1,-1):
        w=eye*(x*sign>0)
        yield delta(v=w*movement,w=.00155*w)
    cheek=zone(.047,-.025,.021,.016)
    under=zone(.031,-.01,.018,.008)
    yield delta(v=eye*movement*.36+under*.00165+cheek*.00135,w=.00085*eye+.0012*cheek)
    brow=zone(.029,.018,.024,.011)
    if locks:brow*=smooth((.066-a)/.02)
    fold=zone(.006,.022,.005,.014)
    yield delta(-side*.004*brow*expression,-.0047*brow*expression,.0016*brow+.0013*fold)
    yield delta(.0006*side*brow,.0062*brow*expression,-.00038*brow)
    mouth=-.067 if female else -.065
    corner=zone(.023,mouth,.015,.014)
    chin=zone(0,mouth-.021,.036,.019)
    lips=zone(0,mouth,.027,.008)
    yield delta(side*.0046*corner*grin,(.006*corner+.0024*cheek+.0014*under)*grin,
                (.0025*cheek-.0023*corner)*grin)
    yield delta(-.001*side*lips,-(h-mouth)*lips*.40,.0014*lips+.0006*chin)
    # Small hinge excursion for speech. The jaw influences the beard as well.
    hinge=smooth((mouth+.004-h)/.011)*smooth((.073-a)/.034)*mask
    if locks:hinge*=smooth((mouth-.001-h)/.009)
    angle=opening*.096
    vy=h+.033
    vz=z-(center[2]-.081)
    yield delta(v=hinge*((np.cos(angle)-1)*vy-np.sin(angle)*vz),
                w=hinge*(np.sin(angle)*vy+(np.cos(angle)-1)*vz))

def convert(path,dest):
    role=path.stem.removesuffix('Tailored')
    g,read=parse(path)
    mesh=g['meshes'][0]
    assert len(g['meshes'])==1 and 'weights' not in mesh
    raw=path.read_bytes()
    buf=bytearray(raw[28+struct.unpack_from('<I',raw,12)[0]:])
    prim=mesh['primitives']
    def material(q):return g['materials'][q['material']]['name']
    p=next(q for q in prim if material(q)=='eyes')
    e=read(p['attributes']['POSITION'])
    left=e[e[:,0]>0]
    center=(left.min(0)+left.max(0))*.5
    assert .02<center[0]<.04 and 1.47<center[1]<1.7
    zeros={}
    def append(v):
        count=len(v)
        assert np.isfinite(v).all()
        assert np.linalg.norm(v,axis=1).max()<.024
        idx=len(g['accessors'])
        g['accessors'].append(dict(bufferView=len(g['bufferViews']),componentType=5126,
            type='VEC3',count=count,min=v.min(0).tolist(),max=v.max(0).tolist()))
        g['bufferViews'].append(dict(buffer=0,byteOffset=len(buf),byteLength=v.nbytes,target=34962))
        buf.extend(v.tobytes())
        return idx
    def zero(n):
        if n not in zeros:zeros[n]=append(np.zeros((n,3),dtype='<f4'))
        return zeros[n]
    for q in prim:
        assert 'targets' not in q
        p=read(q['attributes']['POSITION'])
        slot=material(q)
        if slot in ('skin','brows'):
            values=list(shapes(p,center,role,slot=='brows'))
            if slot=='skin':
                assert len(values)==len(names)
                for i,v in enumerate(values):
                    assert np.linalg.norm(v,axis=1).max()>.0004
                    if i<2:assert not v[p[:,0]*(1-2*i)<0].any()
            ids=[append(v) if v.any() else zero(len(p)) for v in values]
        else:ids=[zero(len(p))]*len(names)
        q['targets']=[{'POSITION':k} for k in ids]
    mesh.setdefault('extras',{})['targetNames']=names
    mesh['weights']=[0.]*len(names)
    g['buffers'][0]['byteLength']=len(buf)
    print(path.stem,len(names),'shapes,',round((len(buf)-len(raw))/1e6,2),'MB additional geometry',flush=True)
    if dest is None:return
    output=dest/(path.stem+'.glb')
    if output.exists():raise FileExistsError(output)
    dest.mkdir(parents=True,exist_ok=True)
    j=json.dumps(g,separators=(',',':')).encode()
    j+=b' '*(-len(j)%4)
    with output.open('xb') as f:
        f.write(struct.pack('<4sIII4s',b'glTF',2,28+len(j)+len(buf),len(j),b'JSON'))
        f.write(j)
        f.write(struct.pack('<I4s',len(buf),b'BIN\0'))
        f.write(buf)
    check,r=parse(output)
    assert check['animations']==g['animations']
    for q in check['meshes'][0]['primitives']:
        assert len(q['targets'])==len(names)
        for t in q['targets']:
            assert r(t['POSITION']).shape==r(q['attributes']['POSITION']).shape

if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--out',type=Path,help='Separate new output directory. Omit to test in memory.')
    cli.add_argument('stems',nargs='*',help='Optional input stems, default all 11')
    args=cli.parse_args()
    src=root.parent/'Tailored'
    if args.out and args.out.resolve()==src.resolve():cli.error('Output must be separate')
    paths=[src/(t+'.glb') for t in args.stems] if args.stems else sorted(src.glob('*Tailored.glb'))
    if not args.stems:assert len(paths)==len(profiles)
    for path in paths:convert(path,args.out)

