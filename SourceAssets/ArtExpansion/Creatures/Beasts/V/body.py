"""Profiles in neutral reference units. One common footprint with species-specific joints."""
from math import pi,sin,cos
import numpy as np
A=np.array
# height at shoulder, width, depth, belly factor, head size, muzzle extension, coat, scale
species={
 'MoorlandBull':(.856,.454,.434,.785,1.34,1.073,(71,60,58),1.78),
 'ThornbackCat':(.742,.199,.231,.74,.91,.525,(91,91,63),1.08),
 'BriarBoar':(.809,.362,.408,.932,1.14,1.18,(86,69,57),1.36),
 'HornedToad':(.458,.47,.331,1,1.45,.685,(95,85,58),.744),
 'IronhideMonitor':(.485,.365,.303,.96,1.09,1.32,(91,90,67),1.416),
 'BrambleHound':(.808,.264,.303,.637,1.075,.932,(61,54,55),1.05),
 'AshenRidgeback':(.875,.219,.277,.491,1.063,.615,(88,80,76),1.27),
 'SkullHound':(.802,.209,.246,.52,1.01,1.01,(78,55,51),1.15),
 'CoalWhelp':(.793,.199,.256,.612,1.032,.762,(78,64,63),.95),
 'OssuaryHound':(.919,.215,.268,.545,1.13,.964,(85,64,59),1.33),
 'SkullCrawler':(.654,.239,.235,.563,1.12,.623,(77,51,47),1.31)}
def body(name,bones,bone,parts,loft,stripe,spur,r):
    
    y,width,depth,belly,S,L,skin,scale=species[name]
    bull=name=='MoorlandBull';cat=name=='ThornbackCat';boar=name=='BriarBoar';toad=name=='HornedToad'
    monitor=name=='IronhideMonitor';crawl=name=='SkullCrawler'
    cold=monitor or toad
    bonehead=name in ('SkullCrawler','OssuaryHound','SkullHound')
    ungulate=bull or boar
    heavily=bull or boar or cold
    claw=(107,91,68);tooth=(202,181,139);dark=(25,18,18)
    hide=(66,57,49) if not cold else (92,88,59)
    plate=(148,126,96) if boar else (120,111,81)
    length=.63 if toad else 1.19 if monitor else 1.
    shoulder=.31*length
    rump=-.529*length
    back=y*(.912 if bull or boar else .964 if cold else 1.04)
    chin=y+(.09 if toad else -.03 if monitor else -.099 if boar else -.121 if bull else -.038)
    z0=.552*length+.054
    root=bone('root',None,0.,0.,0.)
    hips=bone('hips',root,0.,back,rump)
    sp=bone('spine',hips,0.,y,-.178*length)
    ch=bone('chest',sp,0.,y,shoulder)
    nk=bone('neck',ch,0.,y+.05,shoulder+.16)
    h=bone('head',nk,0.,chin,z0)
    jaw=bone('jaw',h,0.,chin-.08*S,z0+.103*S)
    # The ribcage widens ahead of the tucked flank. Raised withers in the charging species.
    torso=[(-.864,back,0,0),(-.731,back,width*.646,depth*.691),(-.546,back,width*.864,depth*.859),(-.324,back,width*belly,depth*belly),(-.072,y-.029,width*.917,depth*.923),(.115,y,width,depth),(.321,y+.013,width*.981,depth*1.07),(.517,y+.04,width*.772,depth*.926),(.699,y+.037,width*.45,depth*.474),(.751,y,0,0)]
    loft([hips,hips,sp,ch,ch],skin,[(0,b,a*length,c,d) for a,b,c,d in torso],40,5,'hide',.012)
    loft([ch,nk,h],skin,[(0,y+.046,shoulder-.146,0),(0,y+.113,shoulder+.03,width*.798,depth*.811),(0,y+.081,shoulder+.168,width*.798,depth*.826),(0,chin+.016,z0,.179*S,.181*S),(0,chin,z0+.142,0)],28,4,'hide',.018)
    # Full tail chain with a distinct curve per hunter.
    if not toad:
        n=12 if monitor or cat or name in ('BrambleHound','CoalWhelp') else 7
        tailP=[]
        for i in range(n):
            t=i/(n-1)
            if cat or name in ('BrambleHound','CoalWhelp'):
                u=max(0,(t-.494)*8.412)
                z=rump-.187-1.437*min(t,.494)-.264*sin(u)
                p=(.237*t,back-.084-.152*sin(pi*min(t,.494)*2)+.216*(1-cos(u)),z)
            elif monitor:p=(1.123*t*t,back-.07-.221*sin(t*pi*.731),rump-.051-2.641*t+.659*t**3)
            elif ungulate:p=(.311*t,back+.043-.326*t-.052*sin(pi*t*1.87),rump-.079-(.89 if bull else .625)*t)
            else:p=(.497*t,back-.337*sin(3.084*t),rump-.088-1.423*t)
            tailP.append(p)
        chain=[bone('tail_'+str(i),hips if not i else 'tail_'+str(i-1),*p) for i,p in enumerate(tailP)]
        rad=.034 if name=="SkullHound" else .266 if monitor else .051 if ungulate else .078 if cat else .06
        loft(chain,skin,[(0,back,rump,0)]+[(*p,rad*(1-i/n)**(.89 if monitor else .546)) for i,p in enumerate(tailP)]+[(*(A(tailP[-1])*2-A(tailP[-2])),0)],17,4)
        for i,p in enumerate(tailP):
            if monitor or bonehead:
                radius=rad*(1-i/n)**.83
                stripe(chain[i],plate,A(p)+[0,radius*.533,.103],A(p)+[0,radius*.67,-.19],radius*.765,.627,'bone')
                spur(chain[i],A(p)+[0,radius*.719,0],(.014,radius*1.071,-.175),radius*.453,claw)
            if i<n-1 and (monitor or name=='SkullHound'):
                step=A(tailP[i+1])-p
                for sign in [-1,1]:
                    for t in [.02,.47]:
                        m=A(p)+step*t;R=rad*(1-(i+t)/n)**.73
                        if monitor:
                            for k in (1,2):
                                a=k*.515
                                normal=A([sign*sin(a),cos(a),0])
                                v=m+normal*R
                                loft(chain[i],plate,[(*(v-step*.36-normal*.043),0),(*v,R*.334,R*.197),(*(v+step*.46+normal*R*.087),R*.25,R*.12),(*(v+step*.923+normal*R*.146),0)],12,3,'bone')
                        else:
                            stripe(chain[i],tooth,m-step*.166,m+step*.197,R*1.54,.872,'bone',13)
                            spur(chain[i],m,(sign*R*2.52,R*1.11,-.047),R*.742,tooth,10)
        if ungulate:
            for j in range(55):
                spur(chain[-1],A(tailP[-1])+[r(-.034,.034),r(-.029,.029),r(-.05,.025)],(r(-.061,.061),r(-.154,-.069),r(-.256,-.075)),r(.008,.021),hide,6,'hair')
    for s,l in [(-1,'l'),(1,'r')]:
        for front in [True,False]:
            limb=('f' if front else 'b')+l+'_'
            z=shoulder if front else rump
            y0=y if front else back
            thick=(.212 if bull and front else .177 if ungulate else .154 if cold else .104)*(1 if front else 1.129)
            sign=-1 if front else 1
            base=width*.706
            if cold:
                # Folded thighs and outward-facing elbows, with planted palms.
                end=.61 if toad else .728
                p0=(base*s,y0,z)
                p1=((width+.196)*s,y0*.821,z+sign*.244)
                p2=((width+.14)*s,.144,z-sign*.128)
                p3=(end*s,.084,z-sign*.214)
            else:
                end=base+(.154 if bull else .213 if bonehead else .117)
                if crawl and front:end=.598
                if bull and front:z+=.051
                p0=(base*s,y0,z)
                p1=((base+.084+(.202 if front and crawl else 0))*s,y0*.584,z+sign*(.148 if front else .186))
                p2=((end-.021)*s,.214,z-sign*.123)
                p3=(end*s,.097,z+.117 if front else z-.037)
            hook=front and (crawl or name=='BrambleHound')
            if hook:
                p2=(p2[0],.276,p2[2]-.06)
                p3=(p3[0],.129,p3[2]+.022)
            up=bone(limb+'upper',ch if front else hips,*p0)
            lo=bone(limb+'lower',up,*p1)
            ankle=bone(limb+'ankle',lo,*p2)
            foot=bone(limb+'foot',ankle,*p3)
            def mix(p,q,t):return A(p)*(1-t)+A(q)*t
            a=A(p0);b=A(p1);c=A(p2);d=A(p3)
            from limbs import sculpt
            sculpt(parts,bones,[up,lo,ankle,foot],s,a,b,c,d,thick,front,skin,cold,bonehead,ungulate)
            if ungulate:
                for j in [-1,1]:
                    x=d[0]+.052*j
                    loft(foot,(67,54,44),[(x,.008,d[2]-.063,0),(x,.023,d[2],.052,.023),(x,.058,d[2]+.074,.063,.063),(x+.012*j,.049,d[2]+.151,.051,.046),(x+.016*j,.029,d[2]+.205,0)],17,4,'bone')
                    stripe(foot,skin,d+[0,.093,-.029],d+[.052*j,-.003,.092],.056)
            else:
                stripe(foot,skin,d+[0,.03,-.099],d+[0,-.029,.138],.108,.581)
                toes=5 if cold else 4
                for j in range(toes):
                    pivot=(j-(toes-1)*.5)
                    reach=.172+(.136 if cold or crawl or bonehead else .035)-.024*abs(pivot)
                    px=d[0]+pivot*(.096 if cold or crawl or bull or bonehead else .047)
                    if hook:
                        spread=.124 if crawl else .082
                        base=d+[pivot*.027,.013,.045]
                        kn=d+[pivot*spread*.71,.007-.023*abs(pivot),.204 if crawl else .135]
                        end=A([d[0]+pivot*spread,.073,d[2]+(.413 if crawl else .272)-.035*abs(pivot)])
                        loft(foot,skin,[(*d,0),(*base,.038),(*mix(base,kn,.61),.029),(*kn,.037),(*mix(kn,end,.618),.021),(*end,.027),(*(end+[0,-.014,.03]),0)],13,4)
                        loft(foot,claw,[(*(end-[0,0,.032]),0),(*end,.023),(*(end+[.006*pivot,.002,.048]),.017),(*(end+[.012*pivot,-.026,.091]),.011),(*(end+[.013*pivot,-.069,.112]),0)],12,4,'bone')
                        continue
                    tip=A([px,.048,d[2]+reach])
                    loft(foot,skin,[(*(d+[0,.031,0]),0),(*(d+[pivot*.027,.015,.054]),.041),(*mix(d,tip,.711),.029 if cold or crawl else .044),(*tip,.027),(*(tip+[0,-.018,.019]),0)],11,3)
                    spur(foot,tip-[0,0,.028],(.012*pivot,-.044,.097),.022,claw,11,bend=(0,-.31,0))
            if bonehead:
                stripe(lo,tooth,b+[.055*s,.019,.002],c+[.033*s,-.02,.023],.033,.821,'bone',15)
            if bonehead or monitor:
                stripe(up,plate,a+[s*.046,.061,.063],b+[s*.06,.014,.028],thick*.867,.766,'bone',15)
                for j in range(3):
                    spur(lo,mix(b,c,.15*j+.06)+[.047*s,.014,.012],(.072*s,.116-j*.021,-.052),.03,plate)
        if bonehead or name in ('AshenRidgeback','CoalWhelp'):
            for i in range(9):
                t=i/8;z=.292-.065*i
                w=width*(1.171-.301*t)
                ht=depth*(.967-.211*t)
                rib=tooth if bonehead else skin
                loft(ch if i<5 else sp,rib,[(0,y+ht*.831,z,0),(s*w*.568,y+ht*.854,z,.031),(s*w*.966,y+.053,z-.04,.029),(s*w*.91,y-.108,z-.034,.025),(s*w*.519,y-ht*.936,z+.033,.021),(s*.017,y-ht,z+.059,0)],12,4,'bone' if bonehead else 'hide')
                if bonehead:
                    stripe(ch if i<5 else sp,(86,41,34),(s*w*.85,y-.109,z-.049),(s*w*.876,y+.109,z-.076),.012,.81,'wet')
            if bonehead:
                if name=='OssuaryHound':
                    loft(ch,tooth,[(s*.175,y+.224,.374,0),(.216*s,y+.196,.351,.093,.051),(.311*s,y+.069,.291,.068,.042),(.33*s,y-.043,.254,.032,.021),(.315*s,y-.169,.251,0)],17,5,'bone')
                    stripe(ch,tooth,(s*.237,y+.191,.354),(s*.348,y-.092,.241),.024,.63,'bone')
                else:loft(ch,tooth,[(s*.125,y+.221,.312,0),(.223*s,y+.209,.302,.113),(.324*s,y+.026,.222,.091),(.346*s,y-.107,.203,.063),(.341*s,y-.206,.184,0)],15,4,'bone')
    # Dorsal spines and shoulder shields.
    for i in range(17):
        q=i/16
        z=(.536-1.258*q)*length
        ht=float(np.interp(z/length,[p[0] for p in torso],[p[1]+p[3] for p in torso]))
        link=ch if q<.409 else sp if q<.714 else hips
        size=(.057+.181*sin(.42+q*pi))*(.82 if not cold else .713)
        if not bull and (not cat or i<7) and (not boar or i<13):
            spur(link,(0,ht-.058,z),(r(-.023,.023),size,-.088),.045 if not cold else .072,tooth if bonehead or cat or boar else plate,14)
        if name in ('BrambleHound','CoalWhelp','AshenRidgeback','OssuaryHound') or bull:
            if q>.69:continue
            for k in range(7):
                x=r(-.074,.074); zz=z+r(-.04,.04)
                spur(link,(x,ht-.057,zz),(.41*x,r(.053,.143),r(-.193,-.086)),r(.012,.036),hide if not bonehead else tooth,7,'hair' if not bonehead else 'bone')
        if monitor or toad or boar:
            for s in [-1,1]:
                if boar and i>5:continue
                for j in range(2):
                    x=(.136+.089*j)*s
                    if monitor:
                        hy=ht-.059-j*.072
                        loft(link,plate,[(x*.79,hy-.063,z+.099,0),(x*.937,hy-.026,z+.04,.079,.044),(x,hy+.018,z-.029,.063,.032),(x+.028*s,hy+.067,z-.154,0)],14,4,'bone')
                        continue
                    stripe(link,plate,(x,ht-.087-j*.07,z+.076),(x,ht-.052-j*.057,z-.091),.089,.647,'bone',11)
                    if not j or i%2==0:spur(link,(x,ht-.067-j*.058,z),(.051*s,.113,-.085),.046,plate,9)
    if crawl:
        for s in [-1,1]:
            spur('f'+('l' if s<0 else 'r')+'_upper',(.196*s,y+.013,.31),(.264*s,.361,-.019),.086,tooth,18)
    if bull:
        for s in [-1,1]:
            stripe(ch,skin,(s*.266,y+.396,.084),(s*.431,y-.263,.289),.198,1.23,'hide',27)
            for j in range(8):
                u=j/7
                stripe(ch,skin,(s*(.29+.238*u),y+.292-.191*u,.058),(s*.478,y-.144,.372),.074,.781,'hide',17)
    if boar:
        for s in [-1,1]:
            for j in range(3):
                for i in range(4):
                    x=s*(.386-.024*j);z=.163+i*.09
                    stripe(ch,plate,(x,y+.021+.081*j,z),(x,y+.168+.081*j,z-.039),.061,.841,'bone')
    from heads import face
    face(name,bones,parts,loft,stripe,spur,r,skin,plate,chin,z0,S,L)
    for group in parts.values():
        for data,faces in group:data[0]*=scale
    for n,(parent,p) in list(bones.items()):bones[n]=(parent,p*scale)

