"""Surface-attached coats, keratin and ocular anatomy. In glTF metres."""
import numpy as np
from math import sin,cos,pi
A=np.asarray
def unit(v):return v/np.maximum(np.linalg.norm(v,axis=-1,keepdims=True),1e-9)
def eyes(parts,bones,animal,loft,stripe,low):
    # Layer radial collarette, pigment spokes, pupil and limbal ring over drawn lids.
    parts['glow']=[]
    spider=animal=='Brood'
    wolf=animal=='Wolf'
    iris=A(dict(Wolf=(244,181,85),Whelp=(231,90,34),Carrion=(104,190,202),Brood=(138,48,24))[animal])/255
    h=list(bones).index('head')
    for s in [-1,1]:
        for i in range(4 if spider else 1):
            if spider:
                O=A([s*(.048+i*.057),.822,.707-.0155*i])
                radius=.026-i*.0031
            elif wolf:
                O=A([s*.174,2.263,1.054])
                radius=.028
            else:
                O=A([s*.113,.844,.833])
                radius=.024
            Z=unit(A([s*(.47 if not spider else .27+i*.14),.03,1.]))
            X=unit(np.cross([0.,1.,0.],Z))
            Y=np.cross(Z,X)
            def pt(x,y,z):
                return O+radius*(X*x+Y*(y+s*x*.32)+Z*z)
            pos=[];norm=[];colors=[];uv=[];F=[]
            res=32 if low else 74
            for k,(rad,intensity) in enumerate([(.003,0),(.27,0),(.32,.23),(.36,1.1),(.52,.84),(.69,.58),(.8,.12),(.86,.02),(1.26,.01)]):
                for j in range(res+1):
                    a=2*pi*j/res
                    x=rad*cos(a)*(1 if spider else 1.14);y=rad*sin(a)*(1 if spider else .83)
                    z=.45-.41*rad**2
                    pos.append(pt(x,y,z))
                    norm.append(unit(Z+X*x*.64+Y*y*.7))
                    shade=.97+.15*cos(29*a)+.18*sin(14*a+rad)+.13*sin(22*a+rad*6)
                    colors.append(np.clip((iris*intensity*shade)**2.2+.0025,0,1))
                    uv.append([.5+x*.32,.5+y*.32])
                    if k and j:
                        b=len(pos)-1
                        F.extend([(b-res-2,b-1,b),(b-res-2,b,b-res-1)])
            n=len(pos)
            parts['glow'].append(([A(pos),A(norm),A(uv),A(colors),np.tile([h,0,0,0],(n,1)),np.tile([1.,0,0,0],(n,1))],A(F)))
            for top in [-1,1]:
                outline=[]
                for j in range(9):
                    x=j/4-1
                    y=top*(.79 if spider else .61)*(1-x*x)**.8
                    outline.append((*pt(1.28*x,y,.19-.48*x*x),radius*(.025 if j in [0,8] else .21 if top==1 else .127)))
                loft('head',(47,29,30) if top<0 else (28,22,23),outline,9,2,'wet',.012)
            stripe('head',(252,246,222),pt(-.25,.23,.428),pt(-.1,.32,.45),radius*.078,1,'glow',8)

def coat(parts,bones,animal,low):
    # Surface-area sampling across the skinned hide and the larger mane clumps.
    rng=np.random.default_rng(635)
    wolf=animal=='Wolf';spider=animal=='Brood';pup=animal=='Whelp'
    samples=[]
    for mat in ('hide','hair','bone'):
        if mat=='bone' and not spider:continue
        for data,f in parts.get(mat,[]):
            if len(data[0])>14000:continue
            p=data[0][f]
            a=np.linalg.norm(np.cross(p[:,1]-p[:,0],p[:,2]-p[:,0]),axis=1)*.5
            if not a.sum():continue
            amount=520 if wolf else 2600 if pup else 880 if spider else 1180
            count=rng.poisson(a.sum()*amount*(.18 if low else 1))
            if not count:continue
            sel=f[rng.choice(len(f),count,p=a/a.sum())]
            uvw=rng.dirichlet(np.ones(3),count)[:,:,None]
            P,N=[(v[sel]*uvw).sum(1) for v in data[:2]]
            I=sel[np.arange(count),np.argmax(uvw[:,:,0],axis=1)]
            samples.append((P,unit(N),data[4][I],data[5][I],np.full(count,mat=='hair')))
    P,N,J,W,mane=[np.concatenate(v) for v in zip(*samples)]
    X,Y,Z=P.T
    head=J[:,0]==list(bones).index('head')
    if wolf:
        keep=(Y>.16)&(~head | (Z<1.03) | (Y>2.30))
        keep&=~((abs(X)>1.2)&(Y<1.39))
    else:
        keep=(Y>.11)&(~head | (Z<.73))
    P,N,J,W,mane,head=[v[keep] for v in (P,N,J,W,mane,head)]
    x,y,z=P.T;n=len(P)
    root=rng.random(n)
    down=np.stack([np.sign(x)*.19,-np.ones(n),np.full(n,-.57)],1)
    down[head]=np.stack([np.sign(x[head])*.35,np.where(y[head]>(2.28 if wolf else .88),.46,-.42),np.full(head.sum(),-1.)],1)
    down[mane & (y>2.26)]=[0,.15,-1]
    if spider:down+=N*1.3
    D=unit(down-N*(down*N).sum(1,keepdims=True)+rng.normal(0,.22,(n,3)))
    U=unit(np.cross(N,D))
    L=rng.uniform(.027,.102,n)*np.where(mane,1.41,1.)
    if spider:L*=.62
    if not wolf:L*=.79
    L[(y<.67)&~mane]*=.57
    L[head & (z>.93)]*=.32
    width=rng.uniform(.00055,.00272,n)*(1.45 if low else 1.)
    base=A(dict(Wolf=[.096,.089,.087],Brood=[.093,.058,.037],Whelp=[.087,.049,.045],Carrion=[.081,.064,.059])[animal])
    pigment=base[None,:]*(.31+1.06*root**2)[:,None]
    pigment*=np.where((mane & (y>2.35))[:,None],1.52,1.)
    P=P-N*np.minimum(.002,L[:,None]*.09)
    pos=[];norm=[];col=[];uv=[]
    for t,sign in [(0,-1),(0,1),(.47,-1),(.47,1),(1,0)]:
        lift=(.65 if spider else .36)*t-.18*t*t
        pos.append(P+L[:,None]*(D*t+N*lift)+U*(width*sign*(1-.78*t))[:,None])
        norm.append(unit(N+.24*U*sign))
        col.append(pigment*(.33+1.22*t))
        uv.append(np.stack([root+sign*.004,np.full(n,t*.16)],1))
    arrays=[np.stack(a,1).reshape(-1,a[0].shape[-1]) for a in (pos,norm,uv,col)]
    arrays.extend([np.repeat(v,5,axis=0) for v in (J,W)])
    F=(np.arange(n)[:,None]*5+A([0,2,1,1,2,3,2,4,3])).reshape(-1,3)
    parts.setdefault('hair',[]).append((arrays,F))
    print('fine guard hairs',n)


def occlusion(parts):
    # Attenuate enclosed areas with distance-limited multi-direction visibility.
    surfaces=[d for m in ('hide','hair','bone','wet') for d,f in parts.get(m,[])]
    P=np.concatenate([d[0] for d in surfaces]).astype('f')
    N=np.concatenate([d[1] for d in surfaces]).astype('f')
    n=len(P)
    light=np.zeros(n,'f');weight=np.zeros(n,'f')
    for i in range(18):
        z=1-2*(i+.5)/18
        ray=A([cos(i*2.39996)*(1-z*z)**.5,sin(i*2.39996)*(1-z*z)**.5,z],dtype='f')
        u=unit(np.cross(ray,[0,0,1])).astype('f')
        M=np.stack([u,np.cross(ray,u),ray])
        x,y,z=(P@M.T).T
        x=((x-x.min())*58).astype(int);y=((y-y.min())*58).astype(int)
        k=x+(x.max()+1)*y;depth=np.full(k.max()+1,-99.,'f')
        np.maximum.at(depth,k,z)
        delta=depth[k]-z
        w=np.maximum(N@ray,0)
        light+=w*np.clip((delta-.012)*39,0,1)*np.exp(-delta*3.8)
        weight+=w
    ao=1-.75*light/np.maximum(weight,.1)
    idx=0
    for d in surfaces:
        n=len(d[0]);d[3][:]*=ao[idx:idx+n,None]
        idx+=n

def sculpt(parts,bones,loft,stripe,spur,animal,low):
    wolf=animal=='Wolf'
    spider=animal=='Brood'
    rng=np.random.default_rng(352)
    h='head';j='jaw'
    # Wear bands at tooth roots, natural warmer bone, variegated hides, capillary tint.
    for mat in ('bone','hide','hair'):
        for d,faces in parts.get(mat,[]):
            p=d[0];x,y,z=p.T
            shell=(np.sin(21*x+7*y+3*np.cos(12*z))*.061+np.cos(41*y+39*z)*.045+np.cos(11*z-8*x)*.073)
            tone=(1+shell)[:,None]
            if mat=='bone':
                t=(d[2][:,1]-d[2][:,1].min())/max(np.ptp(d[2][:,1]),.00001)
                t=np.clip(t,0,1)
                tone*=np.clip(.44+1.07*t-.42*t**4+.055*np.cos(55*t),.32,1.12)[:,None]
                d[3][:]*=A([1.,.913,.813])+t[:,None]*A([0,.06,.096])
                if wolf and list(bones)[d[4][0,0]] in (h,j) and z.mean()>1 and y.mean()<2.2:
                    # Opposing sickle teeth pass beside one another.
                    if abs(x.mean())>.082 and np.ptp(y)>.089:
                        x+=np.sign(x.mean())*(.023 if y.mean()>1.98 else -.018)
                        z+=.012 if y.mean()>1.98 else -.016
                    y+=rng.uniform(-.004,.004)
            if mat=='hair':
                d[3][:]*=A([1.08,.951,.816])
                if wolf and len(x)<100 and y.mean()>2.02:
                    center=p.mean(0)
                    p[:,0]=center[0]+(p[:,0]-center[0])*.94
            if mat=='hide':
                d[3][:]*=A([1.045,.93,.891])
                if spider:
                    # Broken, bilateral ochre chevrons across the abdomen.
                    bands=np.clip(np.sin(25*z+abs(x)*14+np.sin(18*x)) *5-2.6,0,1)*(z<-.415)*(y>.83)
                    d[3][:]+=bands[:,None]*A([.16,.084,.022])
            d[3][:]=np.clip(d[3]*tone,0,1)
    for s in [-1,1]:
        if wolf:
            # Nasal folds, flared nostril wing and the tear duct flowing onto the cheek.
            for i in range(4):
                c=(99-4*i,80-3*i,77-2*i)
                loft(h,c,[(s*.021,2.303+.009*i,1.153-.026*i,0),(s*.067,2.297+.012*i,1.145-.025*i,.011,.009),(s*.116,2.256+.011*i,1.151-.023*i,.013,.009),(s*.137,2.227+.01*i,1.133-.023*i,0)],10,3)
            loft(h,(37,26,26),[(s*.024,2.172,1.28,0),(s*.056,2.19,1.285,.012),(s*.077,2.212,1.262,.013),(s*.071,2.231,1.245,.009),(s*.025,2.238,1.232,0)],12,3,'wet')
            stripe(h,(14,10,13),(s*.043,2.186,1.287),(s*.074,2.219,1.262),.012,.74,'wet')
            loft(h,(48,25,25),[(s*.021,2.104,1.235,0),(s*.077,2.108,1.218,.017),(s*.129,2.127,1.193,.023),(s*.161,2.137,1.095,.017),(s*.19,2.119,.993,.008),(s*.183,2.091,.939,0)],12,3,'wet')
            # A dipped brow with short stiff hairs across the cheek rather than more large locks.
            for i in range(28 if not low else 7):
                q=rng.uniform(.03,.92)
                p=A([s*(.121+.119*q),2.278+.097*q,1.091-.161*q])
                spur(h,p,(s*.053,rng.uniform(.024,.052),-.061),rng.uniform(.002,.007),(114,97,78),5,'hair')
            # Ridged temporal horns with buried bases, contrasting slivers at worn tips.
            pts=[]
            for i in range(23):
                t=i/22
                v=.077*(1-t)**.71*(1+.067*cos(i*pi))
                pts.append((s*(.173+.212*t+.033*sin(t*pi)),2.409+.407*t-.102*t*t,.7-.395*t**1.6,v if i else 0))
            loft(h,(161,130,95),pts,15,2,'bone',.042)
            for i in range(14):
                q=rng.uniform(0,1)
                p=(s*(.117+.033*q),2.135+rng.uniform(.01,.066),1.188-.12*q)
                stripe(h,(60,44,39),p,(s*(abs(p[0])+.011),p[1]+.004,p[2]+.005),.0024,.74,'hide',6)
            for i in range(3):
                # Long shallow skin creases at the forelimb, over the moving deltoid.
                link=('fl' if s<0 else 'fr')+'_upper'
                stripe(link,(81,64,60),(s*(.673+.021*i),2.25-.031*i,.384),(s*.939,2.054-.02*i,.254),.017,.58,'hide',8)
        elif spider:
            # Folded grasping pedipalps and tarsal talons.
            loft(j,(86,59,39),[(.19*s,.633,.616,0),(.288*s,.608,.694,.053),(.346*s,.539,.84,.042),(.328*s,.479,.903,.028),(.234*s,.454,.982,0)],14,4,'bone')
            for i in range(4):
                b=('L' if s<0 else 'R')+str(i)+'_femur_tibia'
                p=A([(1.496+.216*sin(i))*s,.002,1.604-i*1.141])
                for k in (-1,1):
                    loft(b,(68,52,42),[(*(p+[0,.128,0]),0),(*(p+[k*.018,.059,.008]),.023),(*(p+[k*.026,.034,.056]),.017),(*(p+[k*.017,-.002,.093]),0)],9,3,'bone')
        else:
            # Jaw adductor and a wet lip fold laid along the tooth line.
            loft([h,h,j,j],(84,38,33),[(s*.113,.771,.568,0),(s*.134,.699,.621,.043,.031),(s*.113,.632,.697,.027,.018),(s*.082,.558,.772,0)],12,4)
            stripe(h,(46,27,27),(s*.051,.713,.908),(s*.111,.736,.712),.012,.86,'wet')
            for i in range(6):
                p=(s*.071,.746+.005*i,.873-.013*i)
                spur(h,p,(s*(.084+i*.009),.029-.011*i,.048),.0016,(155,124,99),5,'hair')
            for i in range(3):
                stripe(h,(65,43,37),(s*(.051+.013*i),.824+.012*i,.829),(s*(.131+.006*i),.912+.01*i,.663),.011,.8,'hide',8)
    eyes(parts,bones,animal,loft,stripe,low)
    coat(parts,bones,animal,low)
    occlusion(parts)
    return 'SK_'+dict(Wolf='FenHowler',Brood='Thornwidow',Carrion='OssuaryHound',Whelp='CoalWhelp')[animal]


