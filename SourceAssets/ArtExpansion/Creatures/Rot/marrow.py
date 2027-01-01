"""Briar Hart and grave-drowned Griever. Shared bind poses with Revenants."""
import numpy as np, json, struct
from pathlib import Path
from math import pi,sin,cos,exp
A=np.array
def unit(x):return x/np.maximum(np.linalg.norm(x,axis=-1,keepdims=True),1e-9)
def attach(doc,kin,write):
    source=dict(Hart='SK_HartWarden_Gore',Griever='SK_GrieverHollow_Stumble')[kin]
    raw=(Path(__file__).resolve().parents[1]/'Revenants'/'Actions'/(source+'.glb')).read_bytes()
    n=struct.unpack_from('<I',raw,12)[0]
    action=json.loads(raw[20:20+n])
    assert action['nodes']==doc['nodes'][:-1]
    def get(i):
        a=action['accessors'][i];v=action['bufferViews'][a['bufferView']]
        return np.frombuffer(raw,dtype='<f4',offset=n+28+v['byteOffset'],count=v['byteLength']//4).reshape(a['count'],-1)
    clip=action['animations'][0]
    times=write(get(clip['samplers'][0]['input']),'f',True)
    for sampler in clip['samplers']:
        sampler['input']=times
        sampler['output']=write(get(sampler['output']))
    doc['animations'].insert(0,clip)

def spoil(kin,parts,bones,loft,stripe,spur,r):
    elk=kin=='Hart'
    scale=A([1.12,1.21,1.09] if elk else [.958,.81,.96])
    names=list(bones)
    # Undo the source width/height pass while working in the original anatomical space.
    for m in parts:
        for d,f in parts[m]:
            d[0]/=scale
            d[1][:]=unit(d[1]*scale)
    def keep(m,d):
        b=names[d[4][0,0]]
        if b.startswith('digit_'):return False
        if m=='hair' and b=='head' and np.ptp(d[0][:,1])>.12 and d[0][:,1].max()<2.64:return False
        return True
    for m in list(parts):parts[m]=[(d,f) for d,f in parts[m] if keep(m,d)]
    tendon=(107,79,57);torn=(97,51,39);fresh=(104,29,22);rot=(56,40,31);old=(63,24,19);sinew=(136,112,81)
    moss=(58,58,39);bone=(133,113,79);horn=(141,119,84)
    def front(x,y,allowed=('hide','bone'),joint='head'):
        best=-5
        for m in allowed:
            if m not in project:continue
            v,link=project[m]
            mask=(v[:,:,0].min(1)<=x)&(v[:,:,0].max(1)>=x)&(v[:,:,1].min(1)<=y)&(v[:,:,1].max(1)>=y)
            if joint:mask&=(link==names.index(joint))
            if not mask.any():continue
            p,q,t=v[mask].transpose(1,0,2)
            a=q-p;b=t-p
            det=a[:,0]*b[:,1]-a[:,1]*b[:,0]
            det[abs(det)<1e-12]=np.nan
            u=((x-p[:,0])*b[:,1]-(y-p[:,1])*b[:,0])/det
            w=((y-p[:,1])*a[:,0]-(x-p[:,0])*a[:,1])/det
            valid=(u>=0)&(w>=0)&(u+w<=1)
            if valid.any():best=max(best,float((p[:,2]+u*a[:,2]+w*b[:,2])[valid].max()))
        return best
    project={}
    for m in ['hide','bone']:
        # Cache the cranial envelope for hair attachments and scar placement.
        v=[];j=[]
        for d,f in parts[m]:
            if names[d[4][0,0]]!='head':continue
            v.append(d[0][f]);j.append(d[4][f[:,0],0])
        project[m]=(np.concatenate(v),np.concatenate(j))
    for s,l in [(-1,'l'),(1,'r')]:
        up='f'+l+'_upper';lo='f'+l+'_lower';wrist='f'+l+'_foot'
        thigh='b'+l+'_upper';shin='b'+l+'_lower'
        # Crooked metacarpals, individual distal joints and curved terminal hooks.
        for i in range(5):
            b='digit_'+l+str(i)
            x=(.966+(i-2)*.042)*s
            y=.992+.009*(i-2)**2
            spread=(i-2)*s*r(.028,.044)
            length=r(.228,.284)-.026*abs(i-2)
            t0=A([x,y+.046,.333])
            t1=A([x+spread*.56,y-.091,.412])
            t2=A([x+spread,y-.163,.448])
            t3=A([x+spread*1.17,y-length,.508])
            loft([wrist,b,b,b,b],rot,[(*t0,0),(x,y,.369,.031),(*(t1+[0,.017,0]),.019),(*t1,.034),(*t2,.021),(*t3,.027),(*(t3+[0,-.021,.021]),0)],12,3)
            for k in [-1,1]:
                stripe(b,sinew,t1+[.014*k,.022,.017],t3+[.013*k,.003,.012],.006,.731,'hide',8)
            hook=r(.171,.256) if elk else r(.111,.196)
            loft(b,horn,[(*(t3+[0,.033,-.018]),0),(*t3,.025),(*(t3+[-s*.008,-hook*.311,.047]),.021),(*(t3+[-s*.026,-hook*.713,.086]),.012),(*(t3+[-s*.067,-hook*.929,.157]),.005),(*(t3+[-s*.101,-hook*.826,.199]),0)],13,4,'bone',.018)
            loft(wrist,sinew,[((.922+i*.014)*s,1.171,.312,0),((.929+i*.012)*s,1.085,.36,.011),((.923+i*.017)*s,1.028,.397,.009),(x,y,.386,0)],8,3)
        # Muscle tears span upper arms and legs on opposite sides. Fibres remain anchored to the underlying mover.
        hurt=(s<0)==elk
        def tear(joint,p,q,span,dark):
            p=A(p);q=A(q)
            axis=unit(q-p);side=unit(np.cross(axis,[0,0,1]))
            normal=unit(np.cross(side,axis))
            for i in range(-11,12):
                u=i/11;offset=span*u
                pts=[]
                for v in np.linspace(0,1,8):
                    width=.011*(.54+.42*sin(v*pi)+.15*cos(i))
                    bulge=sin(pi*v)
                    tip=(.034+.044*u*u)*bulge-.032*(1-bulge)
                    position=p+(q-p)*v+side*(offset*bulge+.008*sin(11*v+i*.23))+normal*(tip+r(-.004,.004))
                    pts.append((*position,width if 0<v<1 else 0))
                col=(r(65,127),r(19,37),r(17,29)) if abs(i)<8 else (111,74,53) if abs(i)<10 else (74,57,38)
                loft(joint,col,pts,7,2,'wet' if abs(i)<8 else 'hide',.067)
            # Raised connective cords cross the muscle grain.
            for i in range(6):
                u=r(.217,.682)
                f=p+(q-p)*u;g=f+(q-p)*r(.081,.253)
                loft(joint,sinew,[(*(f+side*span),0),(*(f+side*.04+normal*.068),.006),(*(g+normal*.046),.004),(*(g-side*span+normal*.036),.007),(*(g-side*span*1.21),0)],8,2)
        if hurt:
            tear(up,(.392*s,2.218,.226),(.735*s,1.848,.124),.069,old)
            tear(shin,(.384*s,.734,.307),(.428*s,.391,.033),.043,old)
        else:
            tear(lo,(.799*s,1.742,.132),(.947*s,1.12,.312),.051,old)
            tear(thigh,(.183*s,1.086,.134),(.39*s,.731,.302),.058,old)
        # Broken intercostals, pooled dark tissue and staggered hanging fascia.
        for i in range(11):
            u=i/10; y=1.566+.047*i
            x0=r(.024,.063)*s;z0=.284+.121*u
            x1=(.192+.119*sin(u*1.87))*s
            loft('chest' if i>3 else 'spine',old if i%2 else torn,[(x0,y,.181,0),(x0,y-.027,z0,.026,.019),(.146*s,y-.047,z0+.013,.032,.021),(x1,y+.018,.244,.026,.013),(x1,y+.102,.116,0)],9,3,'wet',.078)
            for j in range(2):
                v=r(.007,.028)
                loft('chest' if i>3 else 'spine',sinew if i%3==1 else rot,[(x0,y-.089,z0,0),((.082+v)*s,y-.039,z0+.043,.008),((.167+v)*s,y+.006,z0+.015,.005),((.221+v)*s,y+.059,z0-.034,.007),(x1,y+.126,.144,0)],7,2)
        for i in range(18):
            x=r(.106,.3)*s;z=r(.206,.363);y=r(1.683,2.154)
            loft('chest',old if i%3 else torn,[(x,y,z-.064,0),(x,y-.063,z,.01),(x+.023*s,y-.17,z-.037,.005),(x+.043*s,y-r(.211,.395),z-.042,0)],6,2,'wet')
        # Torn jaw membrane around the exposed hinge, including salivary strands.
        for i in range(15 if hurt else 7):
            x=r(.103,.149)*s;z=r(.731,.844)
            loft(['head','head','jaw','jaw'],fresh if i%3 else sinew,[(x,2.378,z,0),(x+.021*s,2.279,z+.006,.009),(x+.01*s,2.174,z+.017,.005),(x*.73,2.061,z+.042,.009),(x*.571,2.033,z+.043,0)],7,3,'wet')
        # Scalp roots attach at the anterior surface, then arc over the ears in tangled cohorts.
        for i in range(22):
            x0=r(.044,.158)*s; y0=r(2.481,2.597)
            z0=front(x0,y0,('hide',))
            if z0<.491:continue
            phase=r(0,2*pi);leng=r(.292,.624) if elk else r(.527,.906)
            for j in range(9):
                root=A([x0,y0,z0-.012])+A([r(-.006,.006),r(-.004,.004),r(-.005,.005)])
                length=leng*r(.794,1.124)
                curl=r(.012,.033)
                width=r(.0013,.006)
                pts=[]
                for k in range(10):
                    t=k/9
                    x=root[0]+s*(.214-abs(root[0]))*(1-exp(-7*t))+s*.094*t+s*curl*sin(13*t+phase)*t
                    y=root[1]+.055*sin(t*pi)-length*t**1.52
                    z=root[2]-.123*t+.051*sin(9*t+phase)*t+.047*sin(pi*t)
                    pts.append((x,y,z,width*(1-.771*t) if 0<k<9 else 0))
                val=r(34,76)
                loft('head',(val,val*.869,val*.753),pts,5,1,'hair',.039)
        # Split cords under deltoids and exposed trailing elbow lashes.
        for i in range(36):
            t=r(.046,.151);x=.421*s
            loft([up,up,lo,lo],rot if i%2 else tendon,[(x,2.238,.089,0),(.59*s,2.083,t+.064,.009),(.731*s,1.875,t,.006),(.83*s,1.724,t-.02,.006),(.869*s,r(1.411,1.562),t+.066,0)],6,2)
    patina(parts,scale,elk)

def patina(parts,scale,elk):
    # Occluded surfaces gather tar, mud and dried haemoglobin. Visible tips retain highlights.
    streams=[d for mat in ('hide','hair','wet','bone') for d,f in parts.get(mat,[])]
    P=np.concatenate([d[0] for d in streams]).astype('f')
    N=np.concatenate([d[1] for d in streams]).astype('f')
    ao=np.zeros(len(P),'f');power=np.zeros(len(P),'f')
    for step in range(14):
        a=2.39996*step;y=1.-2*(step+.5)/14
        ray=A([cos(a)*(1-y*y)**.5,y,sin(a)*(1-y*y)**.5],dtype='f')
        u=unit(np.cross(ray,A([0,1.,0],dtype='f')))
        x,y,z=(P@A([u,np.cross(ray,u),ray]).T).T
        x=((x-x.min())*117).astype(int);y=((y-y.min())*117).astype(int)
        idx=x+(x.max()+1)*y
        depth=np.full(idx.max()+1,-99,'f')
        np.maximum.at(depth,idx,z)
        d=depth[idx]-z
        w=np.maximum(N@ray,0)
        ao+=w*np.clip((d-.008)*61,0,1)*np.exp(-d*5)
        power+=w
    shade=1-.84*ao/np.maximum(power,.0001)
    i=0
    for d in streams:
        n=len(d[0]);d[3]*=shade[i:i+n,None];i+=n
    for m in parts:
        for d,f in parts[m]:
            x,y,z=d[0].T
            if m in ('bone','hide','wet'):
                wave=(np.sin(x*64+z*28+y*31)+.61*np.sin(x*125+97*y+np.sin(73*z))+.331*np.cos(151*z-77*y))
                ribs=(abs(x)<.449)&(y>1.435)&(y<2.161)
                blood=np.clip(.176+.426*wave+.182*np.sin(z*25+x*31),0,1)
                blood*=np.where(ribs,.89,.53)
                blood+=np.clip(1-abs(y-2.145)*8.29,0,1)*(z>.745)*.43
                d[3]*=np.clip((.963+.127*wave[:,None])*(1-blood[:,None]*A([.334,.812,.837])),.062,1.093)
                if m=='bone':d[3]*=np.clip(.81+.17*np.sin(37*x+81*y+np.sin(z*17)),.461,1)[:,None]
                d[3][:]=np.clip(d[3],.001,1)
            d[0]*=scale;d[1][:]=unit(d[1]/scale)

