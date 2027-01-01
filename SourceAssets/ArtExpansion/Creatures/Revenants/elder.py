"""Revision pass for the Hollowpine horde."""
from math import pi,cos,sin
import numpy as np

def revise(kin,parts,bones,loft,stripe,spur,r):
    elk,knight,ghoul,bat,shade=[kin==i for i in ('Hart','Blackthorn','Griever','Vesper','Shroud')]
    tendon=(98,74,58); scar=(94,44,46); sinew=(117,109,91); grime=(62,50,46)
    black=(38,37,41); rust=(113,83,63); bronze=(164,125,77); brass=(201,162,97)
    ch='chest';k='neck';h='head';p='hips';sp='spine'
    names=list(bones)
    if bat:
        # Replace the fanned strips with continuous, bowed, double-sided panels.
        parts['hide']=[(d,f) for d,f in parts['hide'] if not names[d[4][0,0]].startswith('wing_') or len(f)>112]
    if knight or shade:
        for mat in ('hair','bone','wet','glow'):
            parts[mat]=[(d,f) for d,f in parts[mat] if names[d[4][0,0]] not in (h,'jaw',ch,sp)]
    if knight:
        parts['glow']=[]
        stripe(h,(47,36,32),(0,2.18,.983),(0,2.447,1.009),.153,.373,'steel',18)
        stripe(h,bronze,(0,2.106,.988),(0,2.539,.95),.029,1.34,'steel')
        stripe(ch,bronze,(0,1.716,.499),(0,2.195,.551),.028,1.37,'steel')
        stripe(p,rust,(0,1.452,.098),(0,1.113,.147),.36,.621,'hide',21)
    if shade:
        # Hollow cowl with a single submerged mask
        loft(h,black,[(0,2.037,.636,0),(0,2.14,.622,.274,.342),(0,2.377,.646,.249,.384),(0,2.59,.572,.202,.291),(0,2.782,.361,0)],28,4,'hair')
        stripe(h,(15,14,19),(0,2.102,.961),(0,2.527,.945),.181,.664,'wet',18)
    if ghoul:
        loft(ch,(89,80,65),[(0,1.268,.072,0),(0,1.432,.132,.24,.204),(0,1.81,.141,.286,.271),(0,2.039,.164,.317,.208),(0,2.194,.136,0)],22,4)
        # one ruined socket
        parts['glow']=parts['glow'][:1]
        stripe(h,(83,34,36),(.072,2.338,.86),(.147,2.45,.823),.058,.69,'wet')
    for s,l in [(-1,'l'),(1,'r')]:
        a='f'+l+'_upper';b='f'+l+'_lower';w='f'+l+'_foot';th='b'+l+'_upper';g='b'+l+'_lower'
        # Broken flexor sheaths and raised carpals
        for i in range(3):
            stripe(b,grime if knight else tendon,((.762+.031*i)*s,1.774,.122),((.91+.039*i)*s,1.088,.36),.018,.64)
            stripe(g,grime if knight else tendon,((.364+.028*i)*s,.745,.313),((.422+.021*i)*s,.29,.034),.019,.77)
        stripe(b,grime,(.749*s,1.817,.038),(.818*s,1.622,.09),.103)
        for i in range(5):
            stripe(w,rust if knight else tendon,((.921+.021*i)*s,1.124,.329),((.883+.042*i)*s,.967,.412),.016,.74,'steel' if knight else 'hide',8)
        if elk:
            for i in range(15):
                u=r(0,pi)
                x=.447+.161*cos(u)
                stripe(a,(67,53,42),(s*(x-.119),2.216+.152*sin(u),.098),(s*(x+.148),1.97+.046*sin(u),.169),.033,.62)
                spur(a,(s*.421,2.207+r(-.038,.127),r(.022,.222)),(s*r(.056,.256),r(.083,.297),-r(.07,.306)),r(.011,.046),tendon,7,'hair')
            # Velvet threads caught on the antler tines
            for i in range(9):
                x=r(.258,.691);y=2.606+(x-.21)*.381
                z=.636-(x-.21)*.358
                loft(h,(65,68,43),[(x*s,y,z,0),(x*s,y-.038,z,.011),((x+.014)*s,y-.111,z+.011,.007),((x+.024)*s,y-r(.145,.403),z+.042,0)],6,2,'hair')
            for i in range(12):
                loft(ch,(67,46,39),[(.309*s,2.113,.244,0),(r(.133,.272)*s,2.053,.333,.017),(r(.141,.241)*s,1.771,.355,.013),(r(.09,.23)*s,1.472,.248,.005)],7,3)
            for i in range(65):
                u=r(.14,1.39)
                spur(k,(.129*s*cos(u),2.357+.113*sin(u),r(.157,.61)),(r(.059,.211)*s,.157*sin(u),-r(.194,.509)),r(.021,.058),grime,6,'hair')
            stripe(h,(47,30,26),(.01*s,2.27,1.061),(.082*s,2.341,.983),.028,.786,'wet')
            spur(h,(.139*s,2.421,.653),(.296*s,.118,-.17),.059,(98,74,55))
        if ghoul:
            stripe(a,(117,103,89),(.301*s,2.231,.179),(.733*s,1.882,.093),.139,.839,'hide',17)
            stripe(th,(106,96,79),(.111*s,1.147,.021),(.397*s,.717,.281),.12,.931,'hide',16)
            # One side retains decayed flesh, the other exposes wet tissue
            if s>0:
                stripe(ch,(98,88,71),(.014,1.872,.343),(.377,2.165,.221),.167,.821,'hide',16)
                for i in range(11):
                    stripe(ch,(84,68,55),(.084+i*.017,1.903,.418),(.242+i*.016,2.162,.316),.023,.741)
            for i in range(18):
                x=r(.041,.284)
                spur(ch if i<8 else k,(x*s,2.211,r(.163,.32)),(.068*s,r(-.608,-.218),.182),r(.006,.032),scar if i%3 else tendon,6,'wet')
            for i in range(6):
                stripe(h,(101,91,79),(.031*s,2.42+i*.012,.836),(.144*s,2.422+i*.016,.711),.028,.64)
            # Broken iron manacles
            for i in range(3):
                yy=1.121+.024*i
                stripe(b,(84,72,57),(.951*s,yy-.031,.297),(.951*s,yy+.028,.278),.081,1,'steel')
            for i in range(5 if s<0 else 2):
                x=.992*s;y=1.128-.078*i
                for side in [-1,1]:
                    loft(b,(81,70,58),[(x,y,.278,0),(x+.029*side,y-.019,.272,.009),(x+.026*side,y-.092,.271,.009),(x,y-.107,.272,0)],6,3,'steel')
        if shade:
            stripe(h,(116,161,207),(.033*s,2.338,1.066),(.132*s,2.398,1.019),.018,.69,'glow')
            loft(h,(79,74,82),[(.035*s,2.572,.786,0),(.127*s,2.504,.944,.038),(.213*s,2.334,.956,.034),(.153*s,2.123,.912,.043),(.026*s,2.026,.776,.009)],12,4,'hair')
            # Mantle over the entire chest, split pointed hem
            for i in range(43):
                u=i/42*pi
                a0=sin(u);z=cos(u)
                x=a0*(.453+.027*sin(7*u));end=r(.133,.942)
                loft([ch,ch,sp,p,p],(42+11*sin(u*13),40,53),[(.158*a0*s,2.394,.294+.16*z,0),(.439*a0*s,2.223,.158+.303*z,.071),(.374*a0*s,1.914,.167+.334*z,.049),(.264*a0*s,1.446,.052+.286*z,.047),(.373*a0*s,1.056,.036+.324*z,.058),(x*s,end,-.084+.386*z,0)],7,3,'hair')
            for i in range(10):
                spur(a,(.353*s,2.244,r(.029,.253)),(.367*s,r(-.451,.179),-.483),.062,black,8,'hair')
        if bat:
            wing='wing_'+l
            wrist=np.array([1.043*s,2.969,-.423])
            edge=[(.262*s,2.131,.065),(.607*s,1.689,-.317),(1.244*s,1.758,-.686),(1.854*s,1.976,-.762),(2.332*s,2.512,-.829)]
            stripe(wing,(65,55,66),edge[0],wrist,.092)
            for i in range(4):
                v0=np.array(edge[i]);v1=np.array(edge[i+1])
                panel(parts,bones,wing,wrist,v0,v1)
                stripe(wing,(95,85,80),wrist,v1,.047)
                for j in range(5):
                    u=(j+1)/6
                    end=v0+(v1-v0)*u+[0,.186*sin(pi*u),0]
                    stripe(wing,(105,58,61),wrist,end,.012,.58,'hide',7)
            stripe(ch,(83,74,81),(.016*s,1.843,.349),(.401*s,2.16,.202),.179,.876,'hide',18)
            stripe(a,(89,82,87),(.412*s,2.17,.199),(.789*s,1.826,.111),.127)
            stripe(th,(78,73,76),(.138*s,1.155,.041),(.404*s,.719,.273),.134)
            spur(h,(.129*s,2.424,.703),(.284*s,.151,-.167),.094,(72,61,74))
            spur(h,(.066*s,2.49,.599),(.191*s,.361,-.223),.076,(113,104,96))
            stripe(h,(73,61,65),(.027*s,2.427,.873),(.149*s,2.499,.711),.063)
        if knight:
            # Raised visor seam, illuminated eye slit, bronze flutes
            stripe(h,(255,90,32),(.014*s,2.327,1.056),(.163*s,2.381,.99),.023,.86,'glow',15)
            stripe(h,brass,(.005*s,2.377,1.071),(.22*s,2.433,.811),.024,.88,'steel')
            stripe(h,bronze,(.209*s,2.412,.788),(.025*s,2.127,1.004),.027,.86,'steel')
            for i in range(5):
                x=.03+.028*i
                stripe(h,rust,(x*s,2.317,1.051-.013*i),(.63*x*s,2.169,1.029-.011*i),.011,.94,'steel')
                stripe(ch,bronze,(.008*s,1.76+i*.071,.558),(.353*s,1.937+i*.069,.382),.016,.811,'steel')
            for i in range(3):
                x=.378+i*.077;y=2.232-i*.067
                stripe(a,bronze,((x-.091)*s,y-.001,.324),((x+.161)*s,y-.092,.344),.024,.716,'steel')
                spur(a,((x+.063)*s,y+.047,.151),(.204*s,.276-i*.046,-.139),.056,rust,13,'steel')
                stripe(b,bronze,((.777+.04*i)*s,1.714,.183),((.903+.045*i)*s,1.123,.431),.015,.81,'steel')
            # Split crimson surcoat and tassets
            for i in range(11):
                x=.042+.027*i
                loft(p,(85,28,29),[(x*s,1.359,.208,0),(x*s,1.239,.266,.028),(x*s,1.056,.279,.026),((x+.043)*s,r(.611,.816),.317,0)],8,3,'hair')
            stripe(g,bronze,(.398*s,.692,.378),(.443*s,.171,.031),.028,.76,'steel')
            if s<0:
                stripe(w,rust,(-.968,.686,.486),(-.969,1.286,.407),.04,1,'hide')
                stripe(w,brass,(-1.185,1.161,.429),(-.722,1.161,.429),.047,.873,'steel')
                loft(w,(143,142,137),[(-.97,1.123,.429,0),(-.97,1.24,.431,.094,.019),(-.97,1.472,.423,.062,.016),(-.97,2.519,.41,.042,.012),(-.97,2.797,.408,0)],8,4,'steel',0)
    from anatomy import dress
    dress(kin,parts,bones,loft,stripe,spur,r)
    # Adjust proportions in bind space. Transform normals with inverse transpose.
    scale=np.array(dict(Hart=(1.12,1.21,1.09),Griever=(.958,.81,.96),Blackthorn=(.926,1.017,.91),Vesper=(1.24,.96,1.061),Shroud=(.841,1.081,.906))[kin])
    for m in list(parts):
        for d,f in parts[m]:
            d[0]*=scale
            d[1]/=scale
            d[1]/=np.linalg.norm(d[1],axis=1,keepdims=True)
    for name,(parent,pos) in list(bones.items()):
        bones[name]=(parent,pos*scale)
    for m in list(parts):
        if not parts[m]:del parts[m]

def panel(parts,bones,wing,wrist,v0,v1):
    u,v=np.meshgrid(np.linspace(0,1,28),np.linspace(.015,1,21))
    edge=v0+(v1-v0)*u[:,:,None]
    edge[:,:,1]+=.186*np.sin(pi*u)
    pos=wrist+(edge-wrist)*v[:,:,None]
    pos[:,:,2]-=.17*np.sin(pi*u)*np.sin(pi*v)+.006*np.sin(39*pi*u)*v
    normal=np.cross(np.gradient(pos,axis=1),np.gradient(pos,axis=0))
    normal/=np.linalg.norm(normal,axis=2,keepdims=True)
    col=(.58+.42*np.sin(pi*u)[:,:,None])*np.array([.136,.04,.052])
    joints=np.zeros((*u.shape,4),dtype='H')
    joints[:,:,0]=list(bones).index(wing)
    weight=np.zeros_like(joints,dtype='f');weight[:,:,0]=1
    corners=np.arange(u.size).reshape(u.shape)[:-1,:-1].reshape(-1,1)
    F=(corners+np.array([0,1,28,1,29,28])).reshape(-1,3)
    for s in [-1,1]:
        data=[p.reshape(-1,p.shape[-1]) for p in [pos+normal*s*.0015,normal*s,np.stack([u,v],2),col,joints,weight]]
        parts['hide'].append((data,F[:,::s]))

