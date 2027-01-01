"""In-memory angular corrections for the third generation. See ground.py --preview."""
import numpy as np,json,sys
from pathlib import Path
from struct import unpack_from
def correct(raw,path):
    raw=bytearray(raw)
    size=unpack_from('<I',raw,12)[0]
    g=json.loads(raw[20:20+size])
    def read(i):
        a=g['accessors'][i]
        b=g['bufferViews'][a['bufferView']]
        return np.frombuffer(raw,offset=28+size+b['byteOffset'],dtype='f',count=b['byteLength']//4).reshape(a['count'],-1)
    tree=any(q in path.stem for q in ('TimberGolem','RootSpriggan'))
    fungi=any(q in path.stem for q in ('FungalProwler','SporeCrawler'))
    segmented=any(q in path.stem for q in ('GiantCentipede','PearlbackLarva'))
    if tree:
        # Select the grounded root tips rigidly bound to each knee.
        joints={node['name']:i for i,node in enumerate(g['nodes'])}
        origin=-read(g['skins'][0]['inverseBindMatrices'])[:,12:15]
        feet={'L':[],'R':[]}
        for section in g['meshes'][0]['primitives']:
            attr=section['attributes']
            p=read(attr['POSITION'])
            j=read(attr['JOINTS_0']).view('H').reshape(len(p),4)
            for side in feet:
                feet[side].append(p[(p[:,1]<.24)&(j[:,0]==joints[side+'Knee'])])
        for side in feet:
            feet[side]=np.vstack(feet[side])
    for clip in g['animations']:
        walk=clip['name'].endswith('Stride')
        for ch in clip['channels']:
            name=g['nodes'][ch['target']['node']]['name']
            ar=read(clip['samplers'][ch['sampler']]['output'])
            a=np.linspace(0,2*np.pi,len(ar))
            x=y=z=a*0
            if 'Pearlback' in path.stem and name=='head':
                x=1.75*np.sin(a)+1.1*np.sin(2*a)
                y=4.75*np.cos(a)
            elif name.startswith('Segment'):
                i=int(name[7:])
                y=(1.43 if walk else .059)*(np.sin(a-i)-np.sin(a-i+1))
            elif fungi and name=='thorax':
                y=(1.12 if walk else .11)*np.sin(a)
            elif name[0] in 'LR' and name[1:2].isdigit() and name.endswith(('Hip','Knee','Elbow')):
                i=int(''.join(c for c in name if c.isdigit()))
                s=1 if name.startswith('R') else -1
                phase=a+np.pi*(s<0)+i*(1.22 if segmented else np.pi)
                lift=np.maximum(0,np.cos(phase))*walk
                if name.endswith('Hip'):
                    y=s*(13 if fungi or segmented else 7)*np.sin(phase)*walk
                    z=s*(12 if fungi or segmented else 7)*lift
                else:z=-s*3*lift
            elif tree and name in ('LThigh','RThigh','LKnee','RKnee'):
                phase=a+np.pi*name.startswith('L')
                s=1 if name.startswith('R') else -1
                lift=np.maximum(0,np.cos(phase))*walk
                if name.endswith('Thigh'):
                    x=10*walk*np.sin(phase)
                    # Match each stance foot to a low plane and swing foot to an arc.
                    # Solve roll after the knee bends, before the hip pitches.
                    side=name[0]
                    knee=origin[joints[side+'Knee']]
                    hip=origin[joints[name]]
                    px,py,pz=(feet[side]-knee).T
                    kz=np.radians(-8*lift[:,None])
                    vx=px+knee[0]-hip[0]
                    vy=np.cos(kz)*py-np.sin(kz)*pz+knee[1]-hip[1]
                    vz=np.sin(kz)*py+np.cos(kz)*pz+knee[2]-hip[2]
                    xp=np.radians(x[:,None])
                    low=np.full_like(xp,-.14)
                    high=np.full_like(xp,.44)
                    goal=.002+.126*lift[:,None]**1.4
                    for _ in range(19):
                        mid=(low+high)*.5
                        height=hip[1]+np.cos(xp)*(s*np.sin(mid)*vx+np.cos(mid)*vy)-np.sin(xp)*vz
                        raise_leg=height.min(axis=1,keepdims=True)<goal
                        low=np.where(raise_leg,mid,low)
                        high=np.where(raise_leg,high,mid)
                    z=s*np.degrees(high[:,0])
                else:x=-8*lift
            else:continue
            x,y,z=np.radians([x,y,z])/2
            cx,cy,cz=np.cos([x,y,z]);sx,sy,sz=np.sin([x,y,z])
            ar[:]=np.stack([sx*cy*cz+cx*sy*sz,cx*sy*cz-sx*cy*sz,cx*cy*sz+sx*sy*cz,cx*cy*cz-sx*sy*sz],axis=1)
    return raw
