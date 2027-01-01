"""Defiant Diremaw anatomical and threat-display revision."""
import numpy as np
from math import sin,cos,pi

def snarl(bones,write):
    duration=2.4
    t=np.linspace(0,duration,73)
    time=write(t[:,None],'f',True)
    channels=[];samplers=[]
    def track(b,path,v):
        channels.append(dict(sampler=len(samplers),target=dict(node=list(bones).index(b),path=path)))
        samplers.append(dict(input=time,output=write(v),interpolation='LINEAR'))
    def turn(name,x=0,y=0,z=0):
        a,b,c=np.deg2rad(np.broadcast_arrays(x,y,z,t)[0:3])*.5
        X,Y,Z=np.cos(a),np.cos(b),np.cos(c)
        i,j,k=np.sin(a),np.sin(b),np.sin(c)
        track(name,'rotation',np.stack([i*Y*Z-X*j*k,X*j*Z+i*Y*k,X*Y*k-i*j*Z,X*Y*Z+i*j*k],1))
    def bell(peak,width):
        return np.exp(-((t-peak)/width)**2)*np.sin(t*pi/duration)**.45
    wind=bell(.52,.22)
    bark=bell(1.11,.339)
    inhale=bell(1.73,.352)
    growl=np.sin(t*41)*bark
    phase=t*pi*2/duration
    turn('spine',-8*wind+11*bark+4*inhale,6*wind-12*bark,-5*bark)
    turn('chest',4*wind+4*bark,10*wind-8*bark)
    turn('neck',8*wind-11*bark,7*bark,-4*wind)
    turn('head',-2+2*np.cos(phase)+7*wind-14*bark+5*inhale+.7*growl,7*bark-6*inhale,8*bark)
    turn('jaw',-11-4*wind+34*bark+4*inhale+1.46*growl)
    for s,l in [(-1,'l'),(1,'r')]:
        turn('f'+l+'_upper',-6*bark,-s*(14*wind+(23+21*s)*bark),s*(-11*wind+(7-15*s)*bark))
        turn('f'+l+'_lower',-12*wind-(22+12*s)*bark,4*bark,s*3*bark)
        turn('f'+l+'_foot',14*bark,s*9*bark,s*19*wind)
        for i in range(5):
            turn('digit_'+l+str(i),13*wind-(17+i*3)*bark,s*(i-2)*6*bark)
    for i in range(5):
        turn('tail_'+str(i),5*np.sin(phase*2-.5*i),10*np.sin(phase-.5*i)-6*bark)
    return dict(name='A_Diremaw_Defiance',samplers=samplers,channels=channels)

def anatomy(parts,bones,loft,stripe,spur,r,low):
    skin=(83,78,82)
    fur=(72,68,74)
    nail=(147,126,101)
    names=list(bones)
    def primary(data):
        return names[data[4][0,0]]
    for m in ('hide','bone'):
        parts[m]=[(d,f) for d,f in parts[m] if not primary(d).startswith('digit_')]
    # Replace the previous lobe overlays with continuous contours.
    parts['hide']=[(d,f) for d,f in parts['hide'] if not (
        primary(d) in ('fl_upper','fr_upper','fl_lower','fr_lower','bl_upper','br_upper','bl_lower','br_lower') and np.all(d[5][:,0]==1) and np.ptp(d[0][:,1])>.266)]
    for s,l in [(-1,'l'),(1,'r')]:
        a='f'+l+'_upper';b='f'+l+'_lower';w='f'+l+'_foot'
        thigh='b'+l+'_upper';shin='b'+l+'_lower';foot='b'+l+'_foot'
        # Deeper deltoid, olecranon and wrist bridge
        loft([a,a,b,b],skin,[(s*.534,2.249,.149,0),(s*.758,2.192,.112,.246,.234),(s*.916,2.089,.07,.198,.222),(s*1.108,1.971,-.016,.161,.174),(s*1.201,1.823,.087,.147),(s*1.23,1.721,.197,0)],20,3)
        stripe(b,skin,(s*1.041,2.04,-.063),(s*1.274,1.779,.171),.143,.887)
        loft([b,b,w,w],skin,[(s*1.247,1.751,.185,0),(s*1.31,1.607,.252,.141),(s*1.371,1.465,.372,.118,.107),(s*1.405,1.331,.45,.186,.105),(s*1.42,1.213,.487,.104,.078),(s*1.42,1.169,.525,0)],18,4)
        # Opposing thumb and knuckle fan with a single continuous socket for each hook.
        for i in range(-2,3):
            bname='digit_'+l+str(i+2)
            x=s*(1.41+.073*i);y=1.276+.027*abs(i)
            xx=x+i*.039*s
            if i==-2:
                xx-=s*.042
                y+=.038
            tip=np.array([xx-.024*s,y-.238+.019*abs(i),.655+.017*i*i])
            p=np.array([x,y,.499])
            bones[bname]=(w,p)
            stripe(w,skin,(s*(1.334+.024*i),1.474,.457),(x,y-.024,.547),.033,.716,'hide',9)
            loft([w,bname,bname,bname],skin,[(x,y+.117,.417,0),(x,y+.027,.489,.062),(xx,y-.099,.545+.017*i*i,.045),(xx,y-.143,.577+.017*i*i,.051),(*tip,.044),(*(tip+[0,-.021,.015]),0)],13,3)
            loft(bname,nail,[(*(tip+[0,.041,-.04]),0),(*(tip+[0,.008,-.012]),.042),(*(tip+[-.012*s,-.049,.045]),.032),(*(tip+[-.031*s,-.088,.116]),.018),(*(tip+[-.081*s,-.11,.17]),0)],12,3,'bone')
        # Patella over the shin, muscular haunch and raised Achilles tendon.
        stripe(thigh,skin,(s*.206,1.216,.073),(s*.568,.714,.386),.172,1.091,'hide',16)
        loft([thigh,shin,shin],skin,[(s*.489,.834,.311,0),(s*.551,.774,.396,.116,.098),(s*.587,.676,.424,.124,.089),(s*.613,.598,.327,.081,.067),(s*.626,.531,.19,0)],16,3)
        stripe(shin,skin,(s*.619,.604,.188),(s*.651,.336,-.149),.109,.922)
        loft([shin,shin,foot,foot],skin,[(s*.629,.463,.104,0),(s*.651,.376,-.058,.095,.112),(s*.659,.304,-.116,.084,.078),(s*.695,.162,.073,.102,.086),(s*.703,.074,.237,0)],16,3)
        # Nasal wrinkles, drawn lips and folded gum under the canine
        for i in range(4):
            stripe('head',(93,81,81),(.011*s,2.273+.012*i,1.155-i*.024),(.122*s,2.204+i*.011,1.171-i*.024),.017,.82,'hide',12)
        stripe('head',(62,39,43),(.013*s,2.116,1.248),(.121*s,2.117,1.193),.018,.771,'wet')
        stripe('head',(80,43,46),(.11*s,2.116,1.193),(.168*s,2.155,.998),.028,.76,'wet')
        stripe('jaw',(72,44,47),(.018*s,1.854,1.179),(.107*s,1.871,1.108),.023,.81,'wet')
    # The throat must remain filled as the jaw opens.
    loft(['head','jaw','jaw'],(53,22,28),[(0,2.17,.93,0),(0,2.106,.916,.139,.086),(0,1.994,.957,.117,.068),(0,1.889,1.109,0)],16,3,'wet')
    grow(parts,bones,low)

def grow(parts,bones,low):
    rng=np.random.default_rng(777)
    def unit(a):return a/np.maximum(np.linalg.norm(a,axis=-1,keepdims=True),1e-10)
    # Densities are proportional to triangle area. Root weights follow the parent surface.
    for data,F in list(parts['hide']):
        xyz,n,uv,c,j,w=data
        p=xyz[F];tri=np.cross(p[:,1]-p[:,0],p[:,2]-p[:,0])
        area=np.linalg.norm(tri,axis=1)*.5
        count=int(area.sum()*(65 if low else 462))
        if count<4:continue
        ix=rng.choice(len(p),count,p=area/area.sum())
        face=F[ix]
        b=rng.dirichlet([1,1,1],count)[:,:,None]
        root=(xyz[face]*b).sum(1)
        normal=unit((n[face]*b).sum(1))
        x,y,z=root.T
        mask=((y>.274)&(z<.67)&((y>1.49)|(abs(x)<.97)))|((y>2.297)&(z<1.07))
        if not mask.any():continue
        row=face[np.arange(count),b[:,:,0].argmax(1)][mask]
        P=root[mask];N=normal[mask]
        count=len(P)
        X,Y,Z=P.T
        length=rng.uniform(.069,.195,count)
        length[Y<.6]*=.61
        length[Z>.69]*=.48
        length[(Y<1.6)&(abs(X)<.25)]*=1.26
        tangent=np.stack([.18*np.sign(X),-np.ones(count),np.full(count,-.46)],1)
        tangent[Z>.68]=[0,.51,-1]
        tangent+=rng.normal(0,.167,tangent.shape)
        D=unit(tangent-N*(tangent*N).sum(1,keepdims=True))
        U=unit(np.cross(N,D))
        pos=[];nr=[];col=[];tex=[]
        width=length*rng.uniform(.071,.177,count)
        light=rng.uniform(.58,1.42,count)
        base=np.array([.061,.059,.067])[None,:]*light[:,None]
        offset=rng.random((count,2))
        for t,h,k in [(0,-.12,.33),(.16,.069,1),(.55,.165,.66),(.86,.143,.247),(1,.19,.003)]:
            for u,v in [(-1,0),(0,1),(1,0)]:
                pos.append(P+length[:,None]*(D*t+N*h)+width[:,None]*k*(U*u+.44*N*v))
                nr.append(unit(N+D*.094+U*u*.51))
                col.append(base*(.48+t*.86))
                tex.append(offset+np.stack([width*u*1.96,length*t*2],1))
        arr=[np.stack(values,1).reshape(-1,len(values[0][0])) for values in (pos,nr,tex,col)]
        arr.extend([np.repeat(a[row],15,axis=0) for a in (j,w)])
        corners=(np.arange(count)[:,None]*15+np.array([0,1,3,4,6,7,9,10])).ravel()
        faces=(corners[:,None]+np.array([0,3,1,1,3,4])).reshape(-1,3)
        # D cross U points outward. The buried root is intentionally open.
        parts['hair'].append((arr,faces))
