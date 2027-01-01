"""Append fitted panels to portrait GLBs while retaining every joint and action.
Run python -B tailor.py after the Portraits pass. --test examines the earlier Artisans.
"""
import sys,json,struct,copy,io
from pathlib import Path
import numpy as np
from PIL import Image
from math import pi,tau,cos,sin,exp
here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent))
import wardrobe as w
from wardrobe import patch,tube,soft,sp,cast
from verify_wardrobe import parse
test='--test' in sys.argv
hip='pelvis'
# Each cut has a separate pigment, weight and border pattern.
dye=[(90,53,35),(147,118,71),(33,88,87),(44,63,88),(71,78,43),(132,64,44),(172,162,118),(84,51,37),(103,88,65),(103,80,78),(47,71,48)]
def textile():
    N=1024
    rng=np.random.default_rng(184+i)
    def noise(a,b):
        return np.asarray(Image.fromarray(rng.standard_normal((b,a),dtype=np.float32)).resize((N,N),Image.Resampling.BICUBIC))
    u=np.arange(N,dtype='f')[None,:]/N
    v=u.T
    fiber=noise(473,39)*.05+noise(48,472)*.059+noise(N,N)*.048
    weave=np.sin(u*tau*205)*np.cos(v*tau*203)
    mottling=noise(8,14)*.061+noise(44,52)*.042+noise(159,144)*.04
    dust=np.clip((.56+v**3+noise(23,32)*.18+noise(117,93)*.17)-1,0,1)
    pigment=1+fiber+.08*weave+mottling-.38*dust
    silk=i in (2,3,6,9,10)
    raw=np.array(dye[i],np.float32)*pigment[:,:,None]
    if i in (0,8):
        raw*=np.clip(1-.27*noise(9,11)-.08*noise(3,7),.39,1.2)[:,:,None]
    d=np.minimum(u,1-u)
    # Woven tape. Small broken chevrons and running stitches.
    line=(abs(d-.041)<.004)|(abs(d-.096)<.003)|(abs(v-.94)<.005)|(abs(v-.978)<.004)
    filigree=(abs(d-.07-.019*np.cos(v*tau*(18+i)))<.005)|(abs(v-.958-.012*np.cos(u*tau*(8+i)))<.004)
    tape=np.where(line,1.,np.where(filigree,.76 if silk else .18,0)).astype('f')
    tape*=np.clip(.76+.28*weave+fiber+noise(128,192)*.14,0,1) * (1 if silk else .47)
    raw=raw*(1-tape[:,:,None])+np.array([206,164,96],np.float32)*tape[:,:,None]
    out=io.BytesIO()
    Image.fromarray(raw.clip(0,255).astype('uint8')).save(out,'JPEG',quality=92,subsampling=0)
    w.g['images'].append(dict(name='T_'+role+'_Border',bufferView=w.view(out.getvalue()),mimeType='image/jpeg'))
    w.g['textures'].append(dict(source=len(w.g['images'])-1))
    mat=copy.deepcopy(mats['shirt'])
    mat['name']='M_'+role+'_Border'
    mat['pbrMetallicRoughness'].update(baseColorFactor=[1,1,1,1],baseColorTexture=dict(index=len(w.g['textures'])-1))
    w.g['materials'].append(mat)
def weights(u,v):
    return (sp,hip,min(1,v*2.7))
def stitches(key,bone,fn,count,size=.00115):
    for k in range(count):
        if (k+3*i)%37==16:continue
        tube(key,(lambda u,v:weights(u,(k+.36)/count)) if bone==weights else bone,[fn((k+.04)/count),fn((k+.67)/count)],size,4,d=.71)
def bound(key,bone,fn,n=64,r=.004):
    tube(key,bone,[fn(t) for t in np.linspace(0,1,n)],r,7)
def garments():
    # A fitted yoke with staggered lengths and variable side coverage.
    if i in (2,3,4,7,9,10):
        width,drop,slant,phase=[
            (.284,.26,.044,.13),(.301,.215,-.055,-.21),(.284,.298,.061,.64),
            (.291,.272,-.106,-.55),(.287,.341,.036,.11),(.301,.217,-.022,.39)
        ][(2,3,4,7,9,10).index(i)]
        def shoulder(u,v):
            a=(u-.5)*tau+phase
            warp=.007*sin(13*a+5*v)+.004*sin(26*a+4*v)+.011*sin(6*a-6*v)
            r=.113+(width+.016-.113)*v**.61+warp
            z=.024+(.129+.111*v**.66+warp)*cos(a)
            y=eye-.092-v*(drop+slant*sin(a)+.05*cos(a)**2)+.009*sin(a*3+7*v)+.006*sin(18*a+v)
            if i==10:z-=.021
            return (r*sin(a),y,z,.81+warp*8-.18*v**7)
        patch('trim',sp,shoulder,107,29,rev=True)
        for t in [.017,.99]:
            bound('boots',sp,lambda u:shoulder(u,t)[:3],122,.005)
        stitches('thread',sp,lambda u:shoulder(u,.956)[:3],112,.0018)
        if i in (4,9):
            for k in range(107):
                p=np.array(shoulder(k/107,.995)[:3])
                v=.022+.012*sin(9*k)+.01*sin(2*k)
                tube('shirt',sp,[p,p+[.003,-v,.002],p+[-.003,-v*1.54,.002]],[.006,.004,.00046],5,d=.6+.2*sin(3*k))
        # Chased collar pin.
        c=np.array(shoulder(.5-phase/tau+.04,.81)[:3])
        soft('latten',sp,c,(.026,.026,.01),.98)
        bound('latten',sp,lambda u:c+[.021*sin(tau*u),.021*cos(tau*u),.009],36,.0024)
        soft('boots',sp,c+[0,0,.011],(.009,.009,.005),.8)
    # A loose cuff that follows the sleeve rather than a rigid accessory.
    for side in [-1,1]:
        for j in range(2 if i in (0,1,8) else 1):
            def cuff(u,v):
                a=tau*u
                t=v*.063+j*.034
                x=.435-t*.53
                y=1.149+t*.51
                z=.131-t*.75
                if female:x*=.875;y*=.912;z*=.81
                r=(.068+.005*cos(3*a+v*8)+.003*sin(11*a+4*v))*(.9 if female else 1)
                return (side*(x+r*(.69*cos(a)-.533*sin(a))),y+r*(.724*cos(a)+.51*sin(a)),z+r*.671*sin(a),.68+.16*sin(v*9+a*2))
            # Bind to the arm nearest the rest position.
            group='shirt' if i in (0,1,5,8) else 'bracers'
            arm='lowerarm_'+('l' if side>0 else 'r')
            patch(group,arm,cuff,38,10)
            bound('belt',arm,lambda u:cuff(u,.04)[:3],42,.0041)
    if i in (0,5,6,8):
        # Edge binding is sewn directly to the recut apron.
        def panel(u,v):
            q=u*2-1
            d=[.01,.069,.012,-.047][(0,5,6,8).index(i)]
            width=.102+.108*v+.01*sin(v*8+i)
            x=width*q+d*v*.52
            y=waist+.295-.777*v+v**3*(d*q+.027*q*q+.014*sin(5*q+i))
            z=.219*size-.029*q*q+.023*sin(6*v)**2+.008*cos(15*q+2*v)+.033*v+.006*sin(9*q+18*v)
            return (x,y,z,.85+.081*sin(q*19+4*v)-.15*v**5)
        patch('trim',weights,panel,61,44,rev=True)
        bound('boots',hip,lambda u:panel(u,.994)[:3])
        stitches('thread',hip,lambda u:panel(u,.969)[:3],41)
        for side in (0,1):
            bound('belt',lambda u,v:weights(u,v),lambda v:panel(side,v)[:3],47,.0044)
            soft('latten',sp,panel(.07+.86*side,.04)[:3],(.009,.009,.005),.71)
        # Wrapped waist tie across the apron.
        def tie(u,v):
            q=2*u-1
            return (.177*q,waist+.023-.058*v+.012*sin(q*4+i),.204*size+.053*(1-q*q)+.005*sin(v*13+q*4),.74+.09*cos(q*12+v*9))
        patch('belt',hip,tie,39,10,rev=True)
        for t in [.07,.915]:stitches('thread',hip,lambda u:tie(u,t)[:3],34)
        for j in range(3):
            x=.054+(j-1)*.022
            soft('latten',hip,(x,waist-.01,.204*size+.057-.053*(x/.177)**2),(.005,.005,.004))
    if i in (1,2,3,4,7,9,10):
        # Two cut fronts with a split for the stride. Shorter righthand panel for hunters.
        for side in [-1,1]:
            length={1:.328,2:.724,3:.431,4:.497,7:.462,9:.595,10:.367}[i]
            if i in (4,7,10) and side==1:length*=.68
            def split(u,v):
                s=.061+.12*v+u*(1.84+.13*sin(4*v+i))
                r=.201*size+.084*v+.013*sin(13*s+5*v)+.007*cos(31*s-v)
                y=waist-.037-v*length+.041*sin(4*u+i)*v**4+.027*side*v*u
                if i in (2,4,7):y-=.086*v**5*(1-u)
                return (side*r*sin(s),y,.029+(.18*size+.078*v+.012*sin(13*s+4*v))*cos(s),.8+.11*sin(13*s+4*v)-.16*v**5)
            patch('trim',hip,split,46,35,rev=(side==1))
            bound('boots',hip,lambda v:split(0,v)[:3],54,.0035)
            stitches('thread',hip,lambda v:split(.035,v)[:3],42,.0013)
            if i in (3,7,10):
                for j in range(7):
                    soft('latten',hip,split(.078,.075+j*.122)[:3],(.005,.005,.004))
    if i==10:
        from ranger import cloak
        # Bias binding and a narrow parallel row of hand stitches.
        for side in (0,1):
            bound('boots',weights,lambda t:cloak(side,t)[:3],98,.005)
            stitches('thread',weights,lambda v:np.array(cloak(.012+.976*side,v)[:3])+[0,0,-.004],95,.00165)
            x=.102*(1 if side else -1)
            for j in range(8):
                z=-.382+.005*cos(j)
                soft('latten',sp,(x,1.364-j*.021,z),(.003,.003,.002),.9)


def outfit(mesh):
    keys=['POSITION','NORMAL','TEXCOORD_0','COLOR_0','JOINTS_0','WEIGHTS_0']
    for name in sorted(set(w.groups)|{'skirt','boots','shirt','jerkin','trousers','pine','pack','belt','bracers'}):
        if name not in mesh and name!='trim':continue
        if name=='trim':
            p=dict(material=len(w.g['materials'])-1)
            w.g['meshes'][0]['primitives'].append(p)
            add=[]
        else:
            p=mesh[name]
            vals=[read(p['attributes'][k]).copy() for k in keys]
            pos,n,uv,c,j,q=vals
            tri=read(p['indices']).reshape(-1,3).astype(int)
            x,y,z=pos.T
            a=np.arctan2(x,z-.021)
            # Tuck the original yokes and aprons under their patterned outer layers.
            if i in (2,3,4,7,9) and name=='shirt':
                match=(np.abs(uv[:,0]*86-np.rint(uv[:,0]*86))<1e-5)&(np.abs(uv[:,1]*27-np.rint(uv[:,1]*27))<1e-5)&(j[:,0]==4)
                x[match]*=.89
                z[match]*=.89
            if i in (0,5,6,8) and name==('bracers' if i==0 else 'thread'):
                match=(np.abs(uv[:,0]*46-np.rint(uv[:,0]*46))<1e-5)&(np.abs(uv[:,1]*29-np.rint(uv[:,1]*29))<1e-5)&(z>.122)&(y<waist+.29)
                z[match]-=.019
            age=np.clip((waist+.05-y)/.78,0,1)
            grain=.79+.095*np.sin(53*x+19*z+4*np.sin(7*y))+.051*np.cos(72*z-36*y)+.065*np.sin(88*x+7*y+31*z)
            depth=.68 if i in (0,1,4,7,8,10) else .43
            if name not in ('latten','plate'):
                c[:,:3]*=(grain*(1-depth*age**3))[:,None]
                c[:,2]*=1-.2*age
            # Allow irregular hems, folded shirt sleeves, and boot creases.
            if name in ('skirt','shirt','trousers','boots','pine','jerkin'):
                if name=='skirt':
                    t=np.clip((waist-y)/(.78 if female else .41),0,1)
                    fold=np.sin((13+i%5)*a+t*2+.94*np.sin(7*t+a))+.42*np.sin(27*a-5*t)
                    f=(.005+.012*t)*fold+.018*t
                    x+=np.sin(a)*f;z+=np.cos(a)*f
                    y+=t**4*(.022*np.sin(4*a+i)+.009*np.cos(9*a+i))
                    c[:,:3]*=(.89+.094*fold-.21*t**5)[:,None]
                elif name=='pine':
                    # Muddy selvedge, horizontal compression folds, heavy shoulder gathers.
                    t=np.clip((.73-y)/.31,0,1)
                    z+=np.where(z<-.185,.009*np.sin(22*y+9*x)*np.clip(1.19-y,0,1),0)
                    c[:,:3]*=(1-.45*t**3)[:,None]
                else:
                    weight=(np.abs(x)>.21)&(y<eye-.145)&(y>waist+.025) if name=='shirt' else y<.456 if name=='boots' else y>.59 if name=='trousers' else (y>waist+.05)&(y<eye-.186)&(abs(x)<.167)
                    f=.0042*np.sin(97*y+21*x-31*z+1.5*np.cos(51*x))+.0028*np.sin(186*y-42*x+41*z)
                    pos+=n*((f+.0047)*weight)[:,None]
                    c[:,:3]*=(.92+weight*f*19)[:,None]
                # Preserve seam normals for small elements and use the edited surface elsewhere.
                points=pos[tri]
                fn=np.cross(points[:,1]-points[:,0],points[:,2]-points[:,0])
                nn=np.zeros_like(pos)
                for k in range(3):np.add.at(nn,tri[:,k],fn)
                nn/=np.maximum(np.linalg.norm(nn,axis=1)[:,None],1e-10)
                nn[(nn*n).sum(1)<0]*=-1
                n[:]=n*.46+nn*.54
            add=[(*vals,tri)]
        add+=w.groups.get(name,[])
        offsets=np.cumsum([0]+[len(a[0]) for a in add])
        pos,n,uv,c,j,q=[np.concatenate(v) for v in list(zip(*add))[:6]]
        tri=np.concatenate([a[-1]+offsets[k] for k,a in enumerate(add)])
        A,B,C=pos[tri].transpose(1,0,2)
        tri=tri[np.linalg.norm(np.cross(B-A,C-A),axis=1)>1e-11]
        n[np.linalg.norm(n,axis=1)<1e-8]=[0,1,0]
        n/=np.linalg.norm(n,axis=1)[:,None]
        p['attributes']={k:w.attribute(t,5123 if k=='JOINTS_0' else 5126,k=='POSITION') for k,t in zip(keys,[pos,n,uv,c.clip(0,1),j,q])}
        p['indices']=w.attribute(tri.reshape(-1,1),5125)

def build(f):
    global eye,waist,role,i,size,female,read,mats
    base=f.stem.removesuffix('Portrait')
    role=base.removesuffix('Master').removesuffix('Trail')
    i=[a[0] for a in cast]+['Kaelen']
    i=i.index(role)
    female=i!=10 and cast[i][1]=='f'
    size=cast[i][3] if i!=10 else 1
    eye=1.516 if female else 1.659
    waist=.957 if female else 1.052
    source,read=parse(f)
    w.g=g=copy.deepcopy(source)
    w.groups={}
    w.bones=[g['nodes'][j]['name'] for j in g['skins'][0]['joints']]
    mats={m['name']:m for m in g['materials']}
    mesh={g['materials'][p['material']]['name']:p for p in g['meshes'][0]['primitives']}
    w.acc=g['accessors'];w.views=g['bufferViews']
    raw=f.read_bytes()
    w.b=bytearray(raw[28+struct.unpack_from('<I',raw,12)[0]:])
    textile()
    garments()
    outfit(mesh)
    name=base+'Tailored'
    g['meshes'][0]['name']=g['nodes'][-1]['name']=name
    assert g['skins']==source['skins'] and g['nodes'][:53]==source['nodes'][:53] and g['animations']==source['animations']
    # Rotate the upper arms slightly out from the new waist layers.
    adjusted={}
    if i!=10:
        for clip in g['animations']:
            if 'idle' not in clip['name'].lower():continue
            for channel in clip['channels']:
                node=channel['target']['node']
                if node not in (6,25) or channel['target']['path']!='rotation':continue
                sampler=clip['samplers'][channel['sampler']]
                q=read(sampler['output']).copy()
                theta=(1 if node==6 else -1)*(.187 if i in (1,3,4,7,9) else .124)
                for axis,angle in [(2,theta),(0,-.076)]:
                    v=np.zeros_like(q)
                    v[:,axis]=np.sin(angle/2)
                    v[:,3]=np.cos(angle/2)
                    q=np.column_stack([v[:,3:]*q[:,:3]+q[:,3:]*v[:,:3]+np.cross(v[:,:3],q[:,:3]),v[:,3]*q[:,3]-(v[:,:3]*q[:,:3]).sum(1)])
                q/=np.linalg.norm(q,axis=1,keepdims=True)
                sampler['output']=w.attribute(q)
                adjusted[sampler['output']]=q
    g['buffers'][0]['byteLength']=len(w.b)
    js=json.dumps(g,separators=(',',':')).encode()
    js+=b' '*(-len(js)%4)
    if test:
        print(base,'dry run',len(w.b))
        return
    out=here/(name+'.glb')
    out.write_bytes(struct.pack('<4sIII4s',b'glTF',2,len(js)+len(w.b)+28,len(js),b'JSON')+js+struct.pack('<I4s',len(w.b),b'BIN\0')+w.b)
    d,r=parse(out)
    count=0
    for p in d['meshes'][0]['primitives']:
        attributes={k:r(a) for k,a in p['attributes'].items()}
        assert len(set(map(len,attributes.values())))==1
        assert all(np.isfinite(a).all() for a in attributes.values())
        assert np.allclose(attributes['WEIGHTS_0'].sum(1),1,atol=1e-5)
        assert attributes['JOINTS_0'].max()<len(w.bones)
        indices=r(p['indices'])
        assert indices.max()<len(attributes['POSITION'])
        count+=indices.size//3
    for clip in d['animations']:
        for sampler in clip['samplers']:
            for k in ['input','output']:
                idx=sampler[k]
                if idx in adjusted:assert np.allclose(r(idx),adjusted[idx])
                else:assert np.array_equal(r(idx),read(idx))
    print(name,count,len(d['animations']),flush=True)

if __name__=='__main__':
    files=sorted((here.parent/('Artisans' if test else 'Portraits')).glob('*.glb' if test else '*Portrait.glb'))
    assert files
    for f in files:build(f)
