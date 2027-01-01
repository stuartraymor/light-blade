"""In-place motion. Angles in radians. IK in the sagittal plane."""
import numpy as np
from body import species
from math import sin,cos,pi,sqrt,atan2,acos
def quat(x=0,y=0,z=0):
    a,b,c=sin(x/2),sin(y/2),sin(z/2)
    u,v,w=cos(x/2),cos(y/2),cos(z/2)
    return [a*v*w-u*b*c,u*b*w+a*v*c,u*v*c-a*b*w,u*v*w+a*b*c]
def animate(name,bones,write):
    clips=[]
    scale=species[name][-1]
    cold=name in ('HornedToad','IronhideMonitor')
    attack={'MoorlandBull':'Gore','BriarBoar':'TuskSweep','HornedToad':'Hop','ThornbackCat':'Pounce','IronhideMonitor':'Thrash','BrambleHound':'Savage','AshenRidgeback':'Howl','SkullCrawler':'Rend','CoalWhelp':'Bark','SkullHound':'Snap','OssuaryHound':'Crush'}[name]
    def p(b):return bones[b][1]/scale
    for clip,duration in [('Idle',3.1),('Prowl',1.17),('Run',.652),(attack,1.13 if attack!='Howl' else 2.3),('Recoil',.716),('Fall',1.416)]:
        channels=[];samplers=[];keys={}
        times=np.linspace(0,duration,round(duration*30)+1)
        for t in times/duration:
            u=t*2*pi
            run=clip=='Run';walk=clip=='Prowl'
            def pulse(start,end):
                return sin(pi*np.clip((t-start)/(end-start),0,1))**2
            def rot(link,*angles):keys.setdefault((link,'rotation'),[]).append(quat(*angles))
            lift=.013*sin(u);reach=nod=turn=twist=roll=collapse=air=0.
            bite=.082*cos(u)
            if walk or run:
                lift=(.044 if run else .017)*sin(2*u)
                nod=.047*sin(2*u-.53);turn=.053*sin(u);bite=.103*cos(2*u)
            if clip==attack:
                a,b,c=pulse(0,.41),pulse(.22,.763),pulse(.377,.932)
                lift=-.074*a;reach=.183*b-.058*a
                nod=-.286*a+.369*b-.231*c
                bite=.129*a-.223*b+.303*c
                if attack in ('Gore','TuskSweep'):nod=.54*a-.58*b;turn=.364*(b-c)
                if attack=='Thrash':turn=1.12*(b-c);twist=.34*(a-b)
                if attack in ('Hop','Pounce'):
                    air=pulse(.19,.813);lift+=air*(.441 if cold else .349)-.079*pulse(.69,.965)
                    nod=.217*(c-b);reach=.097*b
                if attack=='Howl':
                    nod=-1.212*pulse(.037,.928);reach=0;lift=.046*b;bite=.282*b
                if attack=='Bark':bite+=.39*sin(2*u)**2;nod-=.32*b
            if clip=='Recoil':
                reach=-.193*pulse(0,.834);turn=.554*pulse(0,.61);nod=-.414*pulse(0,.717)
            if clip=='Fall':
                collapse=.5-.5*cos(pi*min(1,t/.809))
                lift=-(p('hips')[1]-species[name][1]*1.19)*collapse
                roll=1.39*collapse;nod=.204*collapse;turn=-.16*collapse;bite=.22*collapse
            keys.setdefault(('hips','translation'),[]).append((p('hips')+[0,lift,reach])*scale)
            rot('hips',0,0,roll)
            rot('spine',0,0,twist*.31)
            rot('chest',0,0,twist*.5)
            rot('neck',nod*.43+.028*sin(u),turn*.38,twist)
            rot('head',nod*.57+.067*sin(u),turn*.62+.054*cos(u),-.121*turn)
            rot('jaw',bite)
            for i in range(10):
                if 'tail_'+str(i) in bones:rot('tail_'+str(i),.031*sin(u-i*.523),.103*sin(u-i*.614)-turn*.096,0)
            for i,limb in enumerate(['fl_','fr_','bl_','br_']):
                front=i<2
                phase=u+([0,1.04,3.26,4.17] if run else [0,pi,pi,0])[i]
                stride=(.28 if run else .144 if walk else 0)*(.694 if cold else 1.)
                height=stride*.54*max(0,sin(phase))**2
                foot=stride*cos(phase)
                a,b,c=[p(limb+v)[1:] for v in ('upper','lower','ankle')]
                delta=c-a+[height-lift+air*(.12 if front else .033),foot-reach+air*(.207 if front else -.143)]
                def angle(q):return atan2(-q[1],-q[0])
                def norm(q):return sqrt(q@q)
                x=norm(b-a);y=norm(c-b);z=max(.001,norm(delta))
                def solve(x,y):return acos(max(-1,min(1,(x*x+z*z-y*y)/(2*x*z))))
                sign=1 if front else -1
                A=angle(delta)+sign*solve(x,y)-angle(b-a)
                B=angle(delta)-sign*solve(y,x)-angle(c-b)
                A=(A+pi)%(2*pi)-pi;B=(B+pi)%(2*pi)-pi
                A=A*(1-collapse)+collapse*sign*.451;B=B*(1-collapse)-collapse*sign*.091
                rot(limb+'upper',A,0,(-1 if i%2 else 1)*air*.23)
                rot(limb+'lower',B-A)
                rot(limb+'ankle',-B+height*1.04)
                rot(limb+'foot',-height*.744)
        time=write(times[:,None],'f',True)
        for (b,path),values in keys.items():
            if path=='rotation' and np.allclose(np.array(values),[0,0,0,1]):continue
            channels.append(dict(sampler=len(samplers),target=dict(node=list(bones).index(b),path=path)))
            samplers.append(dict(input=time,output=write(values),interpolation='LINEAR'))
        clips.append(dict(name=clip,channels=channels,samplers=samplers))
    return clips


