"""Frost-tipped winter pelt. Dense twisted locks with progressively finer tips."""
from math import cos,sin,pi
import numpy as np

def winter(parts,bones,loft,stripe,r,low):
    # Keep only the original neck core, tail, ears and skirt. Regrow every long outer fiber.
    retained=[]
    for data,faces in parts['hair']:
        if len(faces)>=180 or data[0][:,1].mean()<1.7:
            retained.append((data,faces))
    parts['hair']=retained
    def lock(b,p,v,bow,w,lum,phase):
        t=[0,.18,.41,.66,.85,1]
        pts=[]
        for x,k in zip(t,[0,1,.82,.47,.21,0]):
            q=np.array(p)+np.array(v)*x+np.array(bow)*sin(x*pi)
            q[0]+=w*.46*sin(phase+6*x)*x
            pts.append((*q,k*w,.456*k*w))
        loft(b,(lum*.925,lum*.947,lum*1.06),pts,5,1,'hair',.04)
        data=parts['hair'][-1][0]
        T=np.repeat(t,len(data[0])//len(t))[:,None]
        data[3][:]*=(.42+1.43*T**1.8)
        data[2][:,0]*=.168
    for s,l in [(-1,'l'),(1,'r')]:
        # Brow and lacrimal rim are bone ridges, covered in short guard hairs.
        stripe('head',(121,108,96),(.034*s,2.286,1.097),(.244*s,2.415,.863),.052,.721,'hide',18)
        stripe('head',(107,99,90),(.159*s,2.203,1.052),(.259*s,2.264,.951),.022,.737,'hide',15)
        stripe('head',(55,43,43),(.077*s,2.265,1.099),(.21*s,2.314,.973),.011,.666,'wet')
        for i in range(76 if not low else 16):
            t=r(0,1)
            lock('head',(s*(.054+.116*t),2.286+.091*t,1.079-.13*t),
                 (s*r(.051,.159),r(.056,.132),-.123),(.02*s,.022,.04),r(.004,.018),r(77,123),r(0,6))
        # Overlapping jaw ruff, parted at each zygomatic arch
        for i in range(178 if not low else 26):
            a=r(-1.04,.74)
            z=r(.769,.969)
            p=(s*(.182+.051*cos(a)-.18*(z-.818)),2.208+.19*sin(a),z)
            v=(s*r(.094,.223),.144*sin(a)-r(.042,.161),-r(.162,.318))
            lock('head',p,v,(s*.046,-.021,.045),r(.009,.046),r(68,118),r(0,6))
        for i in range(31 if not low else 7):
            lock('jaw',(s*r(.013,.078),1.892,r(1.077,1.151)),(s*.045,-r(.151,.269),-.078),(0,-.028,.041),r(.011,.027),r(55,97),r(0,6))
        # Ears with a dark inset and an outer margin
        stripe('head',(86,81,86),(.16*s,2.253,.676),(.497*s,2.616,.527),.123,.654,'hair')
        stripe('head',(72,46,52),(.245*s,2.319,.734),(.469*s,2.586,.59),.078,.52)
        for i in range(395 if not low else 56):
            a=r(-.348,1.534)
            z=r(-.109,.722)
            p=(s*(.466-.219*z)*cos(a),2.327+.361*sin(a),z)
            v=(s*r(.046,.173)*cos(a),r(.087,.25)*sin(a)-.033,-r(.214,.524))
            lock('neck' if z>.275 else 'chest',p,v,(s*.047*cos(a),.097*sin(a),-.023),r(.012,.064),r(47,97),r(0,6))
        # Bib drapes over each pectoral and breaks the hard edge of the shoulder
        for i in range(170 if not low else 24):
            u=r(.145,.622)
            p=(s*u,2.266+r(-.019,.127),.413+.092*cos(4*u))
            v=(s*r(.028,.18),-r(.213,.458)+u*.216,r(.041,.121))
            lock('chest',p,v,(s*.041,-.033,.083),r(.012,.044),r(52,101),r(0,6))
        for i in range(109 if not low else 15):
            a=r(-.48,1.67)
            p=(s*(.677+.178*cos(a)),2.199+.201*sin(a),r(.039,.261))
            lock('f'+l+'_upper',p,(s*r(.073,.208),-r(.12,.272),-.243),(.074*s,.083,.003),r(.012,.039),r(49,85),r(0,6))
        # Brow whiskers and cheek whiskers
        for i in range(11 if not low else 2):
            x=s*r(.112,.143)
            lock('head',(x,r(2.151,2.218),r(1.118,1.205)),(s*r(.125,.242),r(-.145,.108),r(-.136,-.066)),(0,.036,.056),.002,r(129,183),r(0,6))

def textures(noise,texture,unit,n):
    # Strand flow along V, broken into locks with fine undulating fibres.
    field=noise(n//4,12)*.44+noise(n//16,6)*.23+noise(n//2,36)*.25+noise(33,4)*.26
    y=np.arange(n)[:,None]
    x=np.arange(n)[None,:]
    shift=2*np.sin((x*13+y*3)*2*pi/n)+7*np.sin(y*6*pi/n)
    field=field[y,(x+shift.astype(int))%n]
    field+=noise(n,n)*.067
    dy,dx=np.gradient(field)
    alb=texture(np.repeat((191+field*76)[:,:,None],3,2),'GuardHair')
    norm=texture(unit(np.stack([-dx,-dy,np.ones_like(dx)*.88],2))*127+128,'GuardNormal')
    return alb,norm
