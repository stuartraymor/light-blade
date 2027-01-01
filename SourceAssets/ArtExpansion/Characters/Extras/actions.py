"""Generate standalone action tracks. Place in Extras alongside the main character kit."""
from pathlib import Path
import sys, json, struct
import numpy as np
out=Path(__file__).resolve().parent
sys.path.insert(0,str(out.parent))
from verify_wardrobe import parse

# Pose keys are right and left wrist coordinates relative to the respective shoulder
# in chest axes. X points toward the character's left. Distances in meters.
plans={
'Smith':('Forge',3,[[-.1,-.21,.38],[.06,.17,.28],[.06,.24,.29],[.07,-.31,.36],[.07,-.27,.38]],[.05,-.27,.36],.24),
'Farmer':('ScatterSeed',2,[[.2,-.31,.18],[.18,-.26,.22],[.08,-.22,.39],[-.2,-.25,.34],[-.21,-.29,.26]],[-.15,-.35,.22],.11),
'Merchant':('Offer',1,[[.17,-.36,.18],[.17,-.17,.25],[.08,-.13,.44],[.08,-.13,.44],[.12,-.19,.33]],[-.12,-.25,.29],.02),
'Guard':('Salute',1,[[-.07,-.46,.18],[.07,-.12,.26],[.17,0,.17],[.17,0,.17],[.17,0,.17]],[.08,-.46,.14],-.06),
'Hunter':('ShadeEyes',1,[[-.06,-.4,.23],[-.05,.03,.31],[.14,.19,.18],[.15,.19,.18],[.14,.18,.2]],[.09,-.31,.31],-.07),
'Innkeeper':('WipeTable',3,[[.24,-.31,.26],[.15,-.28,.33],[-.16,-.28,.33],[-.09,-.3,.36],[.1,-.31,.29]],[.09,-.33,.22],.21),
'Healer':('GrindHerbs',4,[[.16,-.14,.26],[.11,-.15,.3],[.16,-.14,.34],[.21,-.15,.3]],[-.14,-.26,.3],.26),
'Wayfarer':('PointRoute',1,[[.13,-.27,.23],[.09,-.06,.37],[-.06,.04,.5],[-.18,.04,.47],[-.21,.04,.46]],[.08,-.39,.23],-.07),
'Stablehand':('BrushFlank',3,[[-.05,.01,.42],[.06,.08,.41],[.09,-.12,.44],[.09,-.29,.33],[-.07,-.21,.35]],[.01,.03,.42],.03),
'Elder':('Benediction',1,[[.08,-.4,.2],[.12,-.15,.28],[.04,.11,.35],[.04,.11,.35],[-.1,.07,.3]],[-.15,-.25,.19],.14)}
def unit(v):return v/np.linalg.norm(v)
def align(a,b):
    a,b=unit(a),unit(b)
    return unit(np.r_[np.cross(a,b),1+a@b])
def rotate(q,v):
    return v+2*np.cross(q[:3],np.cross(q[:3],v)+q[3]*v)
def mul(a,b):
    b=np.asarray(b)
    return np.r_[a[:3]*b[3]+b[:3]*a[3]+np.cross(a[:3],b[:3]),a[3]*b[3]-a[:3]@b[:3]]
def inv(q):return q*[-1,-1,-1,1]
def solve(a,b,target,sign):
    # Two-link analytic IK with elbows biased outward and down.
    A,B=np.linalg.norm(a),np.linalg.norm(b)
    L=np.clip(np.linalg.norm(target),abs(A-B)+.005,A+B-.004)
    axis=unit(target)
    pole=np.array([sign*.68,-1.,-.42])
    h=(L*L+A*A-B*B)/(2*L)
    elbow=axis*h+unit(pole-axis*(axis@pole))*np.sqrt(max(0,A*A-h*h))
    q=align(a,elbow)
    return q,align(b,rotate(inv(q),axis*L-elbow))

def build(role,clearance=False):
    d,read=parse(out.parent/(role+'.glb'))
    action,reps,keys,left,pitch=plans[role]
    names=[n['name'] for n in d['nodes']]
    ts=np.linspace(0,6,145)
    clip=d['animations'][0]
    curves={}
    for c in clip['channels']:
        name=names[c['target']['node']]
        key=(name,c['target']['path'])
        curves[key]=read(clip['samplers'][c['sampler']]['output']).copy()
    def rot(b):return curves[b,'rotation']
    def joint(b):return np.asarray(d['nodes'][names.index(b)]['translation'])
    for f,t in enumerate(ts):
        s=((t/6*reps+(.45 if clearance else 0))%1)*len(keys)
        i=int(s)
        u=.5-.5*np.cos((s-i)*np.pi)
        target=(1-u)*np.array(keys[i])+u*np.array(keys[(i+1)%len(keys)])
        rot('head')[f]=mul(rot('head')[f],[np.sin(pitch/2),0,0,np.cos(pitch/2)])
        for side,sign,goal in [('r',-1,target),('l',1,np.asarray(left))]:
            upper,lower,hand,clav=[n+'_'+side for n in ('upperarm','lowerarm','hand','clavicle')]
            if clearance:
                goal=np.array(goal,float)
                # Bias low reaches outside the hip pouches and the layered apron.
                w=np.clip((-goal[1]-.12)*5.6,0.,1.)
                goal[2]+=w*(.081 if abs(goal[0])<.17 else .052)
                goal[0]+=sign*w*.043
            q,r=solve(joint(lower),joint(hand),goal,sign)
            rot(upper)[f]=mul(inv(rot(clav)[f]),q)
            rot(lower)[f]=r
    for (name,path),q in curves.items():
        if path=='rotation':
            for i in range(1,len(q)):
                if q[i]@q[i-1]<0:q[i]*=-1
            assert np.allclose(np.linalg.norm(q,axis=1),1)
        assert np.allclose(q[0],q[-1])
    # Rebuild the compact skeletal track, without duplicating meshes or textures.
    buf=bytearray()
    g=dict(asset=dict(version='2.0'),nodes=d['nodes'][:53],scenes=[dict(nodes=[0])],scene=0,accessors=[],bufferViews=[],animations=[clip])
    def pack(x):
        i=len(g['accessors'])
        raw=np.asarray(x,dtype='<f4').tobytes()
        g['bufferViews'].append(dict(buffer=0,byteOffset=len(buf),byteLength=len(raw)))
        g['accessors'].append(dict(bufferView=i,componentType=5126,count=len(x),type={1:'SCALAR',3:'VEC3',4:'VEC4'}[x.shape[1]]))
        buf.extend(raw)
        return i
    time=pack(ts[:,None])
    g['accessors'][time].update(min=[0],max=[6])
    clip['name']=role+'_'+action
    for c in clip['channels']:
        key=names[c['target']['node']],c['target']['path']
        clip['samplers'][c['sampler']]=dict(input=time,output=pack(curves[key]))
    g['buffers']=[dict(byteLength=len(buf))]
    j=json.dumps(g,separators=(',',':')).encode()
    j+=b' '*(-len(j)%4)
    file=(out.parent/'Work' if clearance else out)/(clip['name']+'.glb')
    file.write_bytes(struct.pack('<4sIII4s',b'glTF',2,28+len(j)+len(buf),len(j),b'JSON')+j+struct.pack('<I4s',len(buf),b'BIN\0')+buf)
    parsed,check=parse(file)
    assert all(np.isfinite(check(s['output'])).all() for s in parsed['animations'][0]['samplers'])
    print(file.name)
if __name__=='__main__':
    for role in plans:build(role)

