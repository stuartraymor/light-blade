"""Hand-set attack poses, in-place lower-body IK and GLB clip export. +Y up, +Z facing."""
import json, struct
import numpy as np
from pathlib import Path
from math import sin,cos,pi,exp
A=np.array
HERE=Path(__file__).resolve().parent
# Each row is an absolute key time in seconds, hip displacement in metres,
# torso pitch, yaw, roll and local head pitch, yaw, roll followed by jaw opening.
# The last two sets of four are left/right upper arm pitch/yaw/roll and elbow flex.
keys={
'HartWarden_Gore':[
(.24, (.04,-.04,-.048),( -8,14,-6),(-12,-16,7,9), (7,9,-12,-16),(6,-13,11,-13)),
(.56, (.03,-.21,-.18),(19,23,6),(28,-26,-7,-13),(20,8,-16,-14),(9,-13,17,-28)),
(.74, (-.038,-.18,.117),(31,9,1),(24,-12,-5,-12),(11,-8,-14,-17),(19,12,11,-12)),
(.87, (-.06,-.148,.254),(26,-14,-6),(14,7,-9,-6), (16,-13,-5,-21),(27,19,9,-16)),
(1.06,(-.073,-.043,.136),(-6,-26,-9),(-17,15,4,19),(-13,16,-19,-21),(14,-16,24,-27)),
(1.28,(-.05,-.051,.024),(-9,-13,-3),(-6,9,4,8),(-10,24,-11,-15),(-6,-19,17,-21)),
(1.62,(0,-.02,-.017),(4,7,2),(5,-5,2,-6),(-1,7,-3,-6),(4,-4,4,-8))],
'GrieverHollow_Stumble':[
(.19,(.014,-.016,0),(-4,-3,2),(3,-8,-8,5),(0,0,-3,-5),(4,-13,8,-11)),
(.34,(-.063,-.061,-.127),(-14,-28,16),(-17,13,-12,14),(13,-18,-29,-22),(-18,-31,12,-43)),
(.58,(-.112,-.174,.037),(17,-15,14),(22,14,6,-13),(-21,16,-12,-22),(-11,-29,24,-38)),
(.84,(-.039,-.221,.21),(31,12,-7),(7,-11,16,5),(-45,37,-13,-29),(-43,-21,6,-31)),
(1.03,(.092,-.166,.178),(21,32,-16),(-18,-23,14,11),(-41,52,-28,-22),(-53,-2,21,-18)),
(1.29,(.087,-.115,.068),(4,14,-11),(-7,-17,8,3),(-13,26,-22,-28),(-24,-14,29,-19)),
(1.53,(.036,-.077,.021),(13,-9,7),(12,6,-10,-11),(4,6,-6,-13),(-16,-3,9,-9)),
(1.92,(.008,-.024,.03),(5,2,-3),(-7,-2,6,6),(-7,17,-4,-14),(-8,-8,5,-8))],
'ShroudVeil_Reach':[
(.38,(.014,-.042,-.08),(-6,15,-2),(8,-12,-9,-13),(8,12,-12,-19),(-12,-11,15,-32)),
(.72,(.076,-.123,-.092),(8,21,-8),(-8,-18,7,-11),(-11,19,-16,-26),(-37,-20,14,-37)),
(.98,(.041,-.084,.106),(16,-11,-6),(-12,14,7,9),(-27,25,-17,-26),(-65,-36,3,-34)),
(1.19,(.01,-.111,.186),(19,-19,4),(-18,17,-8,14),(-45,17,-8,-31),(-73,-49,-4,-24)),
(1.49,(-.031,-.094,.134),(10,-14,8),(-16,8,-13,4),(-43,28,-19,-27),(-64,-43,2,-36)),
(1.87,(-.041,-.026,-.021),(-4,-11,4),(3,9,-7,-9),(-8,31,-8,-14),(-24,-41,14,-39)),
(2.22,(0,-.012,-.014),(5,4,1),(2,-4,-3,-4),(1,7,-3,-4),(-7,-12,4,-19))],
'VesperTalon_Swoop':[
(.26,(0,-.187,-.075),(15,7,1),(-10,-7,-4,-9),(7,4,-13,-12),(3,-7,8,-9)),
(.46,(0,.115,-.131),(1,11,4),(-5,-9,-5,4),(-16,19,-24,-26),(-18,-14,17,-33)),
(.74,(-.05,.51,-.104),(14,13,7),(-4,-8,-8,-7),(-28,18,-22,-39),(-37,-31,6,-35)),
(.97,(-.084,.406,.01),(34,4,5),(-21,-4,-9,12),(-73,25,-8,-34),(-71,-25,9,-37)),
(1.17,(-.029,.178,.498),(43,-7,-4),(-31,9,-4,16),(-89,28,-9,-29),(-96,-32,3,-24)),
(1.37,(.013,.086,.585),(32,-11,-3),(-18,19,-4,4),(-76,41,-14,-28),(-79,-34,17,-29)),
(1.62,(.014,-.164,.214),(21,-14,3),(-11,9,-4,-9),(-22,8,-29,-12),(-19,-5,31,-17)),
(1.91,(0,-.108,.058),(7,5,2),(3,-6,6,-7),(1,5,-11,-17),(3,-9,19,-15))],
'BlackthornLord_Cleave':[
(.22,(-.026,-.025,-.026),(-4,9,-1),(-4,-8,0,0),(-15,24,-11,-27),(-12,-19,7,-23)),
(.52,(-.07,-.113,-.106),(-8,-25,7),(3,21,-6,0),(-41,22,-54,-57),(-19,-34,5,-39)),
(.715,(-.043,-.093,-.13),(-11,-39,9),(6,35,-7,0),(-57,18,-68,-64),(-26,-31,4,-33)),
(.891,(-.012,-.085,.12),(7,-9,5),(-8,8,-4,0),(-55,34,-42,-42),(-21,-9,15,-27)),
(1.009,(.036,-.145,.201),(21,24,-9),(-15,-18,6,0),(-54,34,-13,-29),(-3,15,16,-21)),
(1.186,(.067,-.169,.143),(19,38,-14),(-9,-26,8,0),(-47,51,3,-21),(9,15,19,-24)),
(1.494,(.023,-.079,.037),(11,16,-7),(-9,-19,4,0),(-23,47,-6,-31),(4,-8,4,-18)),
(1.793,(-.012,-.028,-.025),(2,-4,2),(2,7,-2,0),(-13,12,-14,-19),(-2,-7,3,-11))]
}
# Durations and evaluation times.
durations=dict(zip(keys,[1.94,2.25,2.6,2.24,2.08]))
strikes=dict(zip(keys,[.84,.92,1.19,1.17,1.01]))

def spline(t,times,v):
    # Monotone Hermite segments preserve intentional holds and abrupt reversals.
    v=A(v,float);times=A(times)
    i=max(0,min(len(v)-2,np.searchsorted(times,t)-1))
    dt=times[i+1]-times[i];u=np.clip((t-times[i])/dt,0,1)
    def tangent(j):
        if j==0 or j==len(v)-1:return 0
        a=(v[j]-v[j-1])/(times[j]-times[j-1]);b=(v[j+1]-v[j])/(times[j+1]-times[j])
        return np.where(a*b>0,2*a*b/(a+b+1e-14),0)
    return v[i]+(v[i+1]-v[i])*u*u*(3-2*u)+dt*u*(1-u)*((1-u)*tangent(i)-u*tangent(i+1))

def unit(v):return v/max(np.linalg.norm(v),1e-11)
def target(a,b):
    a,b=unit(a),unit(b)
    x,y,z=np.cross(a,b);K=A([[0,-z,y],[z,0,-x],[-y,x,0]])
    return np.eye(3)+K+K@K/max(1+np.dot(a,b),1e-8)

def euler(x,y,z):
    a,b,c=np.deg2rad([x,y,z])
    return A([[cos(c),-sin(c),0],[sin(c),cos(c),0],[0,0,1]])@A([[cos(b),0,sin(b)],[0,1,0],[-sin(b),0,cos(b)]])@A([[1,0,0],[0,cos(a),-sin(a)],[0,sin(a),cos(a)]])

def quat(M):
    # Stable extraction even as the sword wrist rotates through a large arc.
    p=M[0,0];q=M[1,1];r=M[2,2]
    i=np.argmax([p-q-r,q-r-p,r-p-q,p+q+r])
    s=M+M.T
    a,b,c=M[2,1]-M[1,2],M[0,2]-M[2,0],M[1,0]-M[0,1]
    return unit(A([[1+p-q-r,s[0,1],s[0,2],a],[s[1,0],1+q-r-p,s[1,2],b],[s[2,0],s[2,1],1+r-p-q,c],[a,b,c,1+p+q+r]])[i])

def frame(name,t,bind):
    rows=keys[name]
    duration=durations[name]
    poses=[np.zeros(18)]+[np.concatenate(k[1:]) for k in rows]+[np.zeros(18)]
    v=spline(t,[0]+[k[0] for k in rows]+[duration],poses)
    delta,torso,head,jaw,left,right=v[:3],v[3:6],v[6:9],v[9],v[10:14],v[14:]
    phase=t/duration
    bell=lambda x,width:exp(-((t-x)/width)**2)*sin(pi*phase)
    R={b:np.eye(3) for b in bind}
    R['spine']=euler(*(torso*.49));R['chest']=euler(*(torso*.51))
    R['neck']=euler(*(head*.43));R['head']=euler(*(head*.57))
    R['jaw']=euler(jaw,0,0)
    iswing=name.startswith('Vesper')
    isblade=name.startswith('Blackthorn')
    if iswing:
        lift=spline(t,[0,.31,.47,.72,1.15,1.41,1.67,2.24],[0,0,1,1,1,1,0,0])
        flap=spline(t,[0,.26,.46,.71,.93,1.18,1.44,1.69,2.24],[0,32,-36,24,7,-23,27,-25,0])
    for s,l,arm in [(-1,'l',left),(1,'r',right)]:
        up='f'+l+'_upper';lo='f'+l+'_lower';hand='f'+l+'_foot'
        R[up]=euler(*arm[:3]);R[lo]=euler(arm[3],0,s*arm[3]*.13)
        gesture=bell(strikes[name],.292)
        R[hand]=euler(13*gesture,s*8*gesture,6*s*gesture)
        if isblade and l=='l':
            blade=spline(t,[0,.22,.52,.715,.891,1.009,1.186,1.494,1.793,2.08],[[0,0,0],[7,0,-9],[-23,-12,16],[-41,-17,16],[21,9,-6],[82,19,-13],[115,11,-24],[74,8,-4],[19,7,4],[0,0,0]])
            R[hand]=(R['spine']@R['chest']@R[up]@R[lo]).T@euler(*blade)
        for i in range(5):
            curl=bell(strikes[name]+.17+.021*i,.221)
            R['digit_'+l+str(i)]=euler((-29 if not isblade else -48)*curl+9*gesture,0,s*(i-2)*6*gesture)
        # Analytic two-bone contact. Rotate the original bend pole with the hip-to-ankle vector.
        a='b'+l+'_upper';b='b'+l+'_lower';foot='b'+l+'_foot'
        p,q=bind[b],bind[foot]
        offset=np.zeros(3)
        if name.startswith('Griever') and l=='l':
            offset=spline(t,[0,.384,.585,.823,1.45,1.738,1.997,2.25],[[0,0,0],[0,0,0],[-.084,.154,.122],[-.089,0,.325],[-.089,0,.325],[-.057,.109,.158],[0,0,0],[0,0,0]])
        if iswing:
            R['wing_'+l]=euler(6*lift,s*21*lift,s*flap)
            offset=delta*lift+A([.04*s,.33+.06*s,-.41-.057*s])*lift
        line=p+q-delta+offset
        L,U,V=np.linalg.norm(line),np.linalg.norm(p),np.linalg.norm(q)
        mid=(U*U-V*V+L*L)/(2*L)
        pole=target(p+q,line)@unit(p-unit(p+q)*np.dot(p,unit(p+q)))
        knee=mid*unit(line)+pole*np.sqrt(max(0,U*U-mid*mid))
        R[a]=target(p,knee)
        R[b]=R[a].T@target(q,line-knee)
        R[foot]=(R[a]@R[b]).T@euler(24*lift if iswing else 0,0,0)
    return R,delta+bind['hips']

def read(path):
    b=path.read_bytes()
    n=struct.unpack_from('<I',b,12)[0]
    return json.loads(b[20:20+n]),b[n+28:]

def emit(name):
    model=name.split('_')[0]
    src,data=read(HERE.parent/('SK_'+model+'.glb'))
    skin=src['skins'][0]
    nodes=[src['nodes'][i] for i in skin['joints']]
    bind={n['name']:A(n['translation']) for n in nodes}
    av=src['accessors'][skin['inverseBindMatrices']]
    v=src['bufferViews'][av['bufferView']]
    ibm=np.frombuffer(data,'<f4',count=len(nodes)*16,offset=v['byteOffset']).reshape(-1,16)
    buf=bytearray();acc=[];views=[]
    def write(a,typ):
        a=A(a,dtype='<f4')
        assert np.isfinite(a).all()
        acc.append(dict(bufferView=len(views),count=len(a),type=typ,componentType=5126))
        if typ=='SCALAR':acc[-1].update(min=[0.0],max=[float(a[-1])])
        views.append(dict(buffer=0,byteOffset=len(buf),byteLength=a.nbytes))
        buf.extend(a.tobytes())
        return len(acc)-1
    skin['inverseBindMatrices']=write(ibm,'MAT4')
    times=np.linspace(0,durations[name],round(durations[name]*60)+1)
    time=write(times,'SCALAR')
    samples=[frame(name,t,bind) for t in times]
    channels=[];samplers=[]
    def track(i,prop,a):
        channels.append(dict(sampler=len(samplers),target=dict(node=i,path=prop)))
        samplers.append(dict(input=time,output=write(a,'VEC3' if prop=='translation' else 'VEC4'),interpolation='LINEAR'))
    track(1,'translation',[p for R,p in samples])
    for i,b in enumerate(bind):
        rotations=A([quat(R[b]) for R,p in samples])
        for j in range(1,len(rotations)):
            if np.dot(rotations[j-1],rotations[j])<0:rotations[j]*=-1
        assert np.allclose(np.linalg.norm(rotations,axis=1),1)
        track(i,'rotation',rotations)
    doc=dict(asset=dict(version='2.0'),scene=0,scenes=[dict(nodes=[0])],nodes=nodes,skins=[skin],animations=[dict(name='A_'+name,channels=channels,samplers=samplers)],bufferViews=views,accessors=acc,buffers=[dict(byteLength=len(buf))])
    js=json.dumps(doc).encode();js+=b' '*(-len(js)%4)
    dest=HERE/('SK_'+name+'.glb')
    dest.write_bytes(struct.pack('<4sIII4s',b'glTF',2,len(js)+len(buf)+28,len(js),b'JSON')+js+struct.pack('<I4s',len(buf),b'BIN\0')+buf)
    print(dest.name,len(times),'frames')
if __name__=='__main__':
    for key in keys:emit(key)


