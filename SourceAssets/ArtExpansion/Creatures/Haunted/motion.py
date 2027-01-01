"""Original in-place Diremaw clips. Positive X rotates muzzle down."""
import numpy as np
from math import pi,sin,cos,exp
def motion(bones, write):
    result=[]
    for name,length in [('Survey',3.6),('Walk',1.16),('Run',.68),('Bite',.8),('Lunge',1.12),('Rake',.92),('Stagger',.72),('Fall',1.44)]:
        frames=round(length*30)
        T=np.linspace(0,length,frames+1)
        samplers=[];channels=[]
        time=write(T[:,None],'f',True)
        def track(b,path,values):
            channels.append(dict(sampler=len(samplers),target=dict(node=list(bones).index(b),path=path)))
            samplers.append(dict(input=time,output=write(values),interpolation='LINEAR'))
        data={}
        hips=[]
        def rot(b,x=0,y=0,z=0):
            x,y,z=np.deg2rad([x,y,z])*.5
            a,d,f=cos(x),cos(y),cos(z)
            b1,e,g=sin(x),sin(y),sin(z)
            data.setdefault(b,[]).append([b1*d*f-a*e*g,a*e*f+b1*d*g,a*d*g-b1*e*f,a*d*f+b1*e*g])
        for u in T/length:
            t=2*pi*u
            x=y=z=0
            if name=='Survey':
                rot('spine',2*sin(t),3*cos(t))
                rot('neck',-3*sin(t),8*sin(t+.4))
                rot('head',2*cos(2*t),9*sin(t+.8),4*cos(t))
                rot('jaw',-9+5*sin(2*t))
                for j in range(5):rot('tail_'+str(j),3*cos(t-j*.31),9*sin(t-j*.47))
                for s,l in [(-1,'l'),(1,'r')]:
                    rot('f'+l+'_upper',0,s*3*cos(t),s*4*sin(t))
                    rot('f'+l+'_lower',4*cos(t),0,0)
                    for i in range(5):rot('digit_'+l+str(i),-7+5*cos(2*t+.25*i))
            elif name in ('Walk','Run'):
                k=1 if name=='Walk' else 1.64
                y=-.047*k*cos(t*2)
                x=.041*sin(t)
                rot('spine',6*(k-1)+4*sin(2*t),-8*cos(t),-3*sin(t))
                rot('head',-6*(k-1)-3*sin(2*t),6*cos(t))
                rot('jaw',5*cos(2*t))
                for j in range(5):rot('tail_'+str(j),3*cos(2*t-j*.31),6*sin(t-j*.47))
                for s,l in [(-1,'l'),(1,'r')]:
                    stride=s*cos(t)*k;lift=max(0,-s*sin(t))*k
                    rot('b'+l+'_upper',-25*stride-13*lift)
                    rot('b'+l+'_lower',10*stride+34*lift)
                    rot('b'+l+'_foot',15*stride-13*lift)
                    rot('f'+l+'_upper',8*stride,-s*21*stride)
                    rot('f'+l+'_lower',-6-11*lift)
            elif name in ('Rake','Bite','Lunge'):
                attack=exp(-((u-.48)/.14)**2)
                windup=exp(-((u-.24)/.116)**2)
                k=attack-windup*.6
                swipe=name=='Rake'
                z=(.57 if name=='Lunge' else .165)*k
                y=-.103*windup+(.11 if name=='Lunge' else -.054)*attack
                rot('spine',18*k,(-27 if swipe else 3)*k)
                rot('neck',-8*k)
                rot('head',-13*windup-3*k,7*k,6*windup)
                rot('jaw',19*windup-16*attack)
                for s,l in [(-1,'l'),(1,'r')]:
                    rot('b'+l+'_upper',-10*windup-s*7*k)
                    rot('b'+l+'_lower',15*windup)
                    rot('f'+l+'_upper',-24*k,-s*(69 if swipe and s>0 else 21)*k,s*15*windup)
                    rot('f'+l+'_lower',-31*attack)
                    for i in range(5):rot('digit_'+l+str(i),-28*attack)
            elif name=='Stagger':
                k=sin(pi*u)**.8*(1+.45*sin(2*t))
                z=-.22*k;y=-.093*k
                rot('spine',-15*k,18*k,7*k)
                rot('head',-16*k,-7*k,6*k)
                rot('jaw',11*k)
            else:
                k=min(1,u*1.42);k=k*k*(3-2*k)
                y=-.83*k;z=-.32*k
                rot('hips',-84*k,3*k,6*k)
                rot('neck',17*k)
                rot('jaw',9*k)
                for s,l in [(-1,'l'),(1,'r')]:
                    rot('b'+l+'_upper',-12*k)
                    rot('f'+l+'_upper',-18*k,4*s*k,-s*23*k)
            x,y,z=np.array([x,y,z])*(bones['hips'][1][1]/1.16)
            hips.append(bones['hips'][1]+np.array([x,y,z]))
        if name!='Survey':track('hips','translation',hips)
        if 'wing_l' in bones:
            for f in (T/length):
                for s,l in [(-1,'l'),(1,'r')]:
                    rot('wing_'+l,0,s*11*cos(f*2*pi),s*7*sin(f*2*pi))
        for b,v in data.items():
            if b not in bones:continue
            assert len(v)==len(T)
            track(b,'rotation',v)
        result.append(dict(name='A_Diremaw_'+name,channels=channels,samplers=samplers))
    return result
