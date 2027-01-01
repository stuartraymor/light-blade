"""Sculpted cranial profiles and torn garments for the second horde pass."""
import numpy as np
from math import pi,sin,cos,exp
A=np.array

def dress(kin,parts,bones,loft,stripe,spur,r):
    elk,ghoul,bat,shade,knight=[kin==k for k in ('Hart','Griever','Vesper','Shroud','Blackthorn')]
    H='head';J='jaw';C='chest';S='spine';P='hips';K='neck'
    names=list(bones)
    ivory=(177,153,114) if elk else (160,143,113) if ghoul else (186,174,151) if shade else (96,90,97)
    tendon=(106,79,64);red=(94,44,37);dead=(66,48,44);cavity=(23,15,16);tooth=(194,171,132)
    iron=(84,83,93);gilt=(172,135,88);cloth=(46,44,50);leather=(92,67,53)
    skin=(74,69,79) if bat else (81,68,58) if ghoul else (67,51,44)
    def keep(m,d,f):
        v=d[0]
        b=names[d[4][0,0]]
        if b in (H,J):
            if elk and (v[:,1].max()>2.66 or v[:,0].min()>.251 or v[:,0].max()<-.251):return True
            return False
        if m=='hair' and b==P:return False
        if shade and m=='hair':return False
        if ghoul and b==C and v[:,1].min()<1.31 and v[:,1].max()>2.16:return False
        if b in (C,S) and m=='bone' and np.ptp(v[:,0])>.19:return False
        if b in ('fl_lower','fr_lower') and v[:,1].max()>1.78 and v[:,1].min()>1.55 and np.ptp(v[:,0])>.135:return False
        if b in ('fl_lower','fr_lower') and .57<np.ptp(v[:,1])<.71 and not knight:return False
        if knight and m=='steel' and b in ('fl_upper','fr_upper',C,S):return False
        if b.startswith('digit_') and m=='bone' and knight:return False
        return True
    for m in list(parts):
        parts[m]=[(d,f) for d,f in parts[m] if keep(m,d,f)]
    # Closed ring profile. Rings ascend in Y, with longitudinal seam at the back.
    def shell(boneset,color,stations,sculpt=None,mat='hide',steps=42,sub=4):
        if isinstance(boneset,str):boneset=[boneset]
        base=A(stations)
        u=np.linspace(0,len(base)-1,(len(base)-1)*sub+1)
        i=np.minimum(u.astype(int),len(base)-2)
        t=(u-i)[:,None]
        p,q,z,w=base[np.maximum(0,i-1)],base[i],base[i+1],base[np.minimum(len(base)-1,i+2)]
        rings=q+.5*t*((z-p)+t*((2*p-5*q+4*z-w)+t*(-p+3*q-3*z+w)))
        a=np.linspace(-pi,pi,steps+1)[None,:]
        y,x0,z0,rx,rz=[rings[:,j,None] for j in range(5)]
        x=x0+np.maximum(.0001,rx)*np.sin(a)
        y=np.broadcast_to(y,x.shape).copy()
        z=z0+np.maximum(.0001,rz)*np.cos(a)
        t=np.linspace(0,1,len(y))[:,None]
        tint=.915+.051*np.sin(7*a+3*t)+.048*np.cos(19*a-17*t)
        if sculpt:sculpt(x,y,z,a,t,tint)
        xyz=np.stack([x,y,z],2)
        dx=np.roll(xyz[:,:-1],-1,1)-np.roll(xyz[:,:-1],1,1)
        normal=np.cross(dx,np.gradient(xyz[:,:-1],axis=0))
        normal/=np.maximum(1e-12,np.linalg.norm(normal,axis=2,keepdims=True))
        normal=np.concatenate([normal,normal[:,:1]],1)
        col=np.clip(tint[:,:,None]*(A(color)/255)**2.2,0,1)
        uv=np.stack(np.broadcast_arrays((a+pi)/(2*pi),t),2)
        joints=np.zeros((*x.shape,4),np.uint16);weights=np.zeros_like(joints,dtype='f')
        for j,b in enumerate(boneset):
            weight=np.maximum(0,1-abs(t*(len(boneset)-1)-j))
            joints[:,:,j%2]+=np.uint16(weight>0)*names.index(b)
            weights[:,:,j%2]+=weight
        o=np.arange(x.size).reshape(x.shape)[:-1,:-1].reshape(-1,1)
        F=(o+A([0,1,steps+1,1,steps+2,steps+1])).reshape(-1,3)
        parts.setdefault(mat,[]).append(([u.reshape(-1,u.shape[-1]) for u in [xyz,normal,uv,col,joints,weights]],F))
    def skull(x,y,z,a,t,value):
        X=np.abs(x)
        def d(cx,cy,rx,ry):
            return np.exp(-((X-cx)/rx)**2-((y-cy)/ry)**2)*np.clip(np.cos(a)*3,0,1)
        socket=d(.089,2.399+.13*X,.059,.051)
        nose=d(.02,2.319,.017,.041)
        cheek=d(.127,2.343,.039,.028)
        z+=-.078*socket-.037*nose+.023*cheek+.023*d(.082,2.455+.14*X,.071,.03)
        z+=.0048*np.cos(54*x+34*y+np.sin(40*z))+.0023*np.sin(133*y+83*x)
        x+=.009*np.sin(14*y+3*z)
        if ghoul:
            x+=.016*np.sin((y-2.31)*21)
            value*=1-.55*np.exp(-((x+.112)/.068)**2-((y-2.424)/.115)**2)
        if bat:
            x*=1+.097*np.cos((y-2.31)*21)
            value*=.75+.2*np.cos(81*x+9*y)
        if shade:
            value*=.94+.251*np.sin(47*x+16*y)
        value*=np.clip(1-1.64*socket-1.22*nose+.17*cheek-.46*d(.079,2.238,.063,.046),.035,1.24)
        value*=.83+.14*np.sin(93*x+20*z)+.07*np.sin(y*229+x*153)
    muzzle=1.088 if elk else .979 if bat else .926
    if not knight:
        shell(H,ivory,[(2.217,0,muzzle-.104,.052,.044),(2.238,0,muzzle-.113,.105,.113),(2.277,0,muzzle-.128,.109,.133),(2.318,0,.741,.149,muzzle-.763),(2.352,0,.718,.181,.192),(2.404,0,.697,.175,.195),(2.493,0,.676,.174,.202),(2.572,0,.644,.139,.164),(2.621,0,.631,.069,.103),(2.643,0,.621,.004,.01)],skull,'hide',80,7)
        stripe(H,cavity,(0,1.992,.78),(0,2.272,.786),.11,.841,'wet')
        if ghoul or shade:
            stripe(J,(86,36,35),(0,2.134,.757),(.024,2.057,.864),.059,.79,'wet')
        # Maxillary and mandibular tooth rows follow separate horseshoe arcs.
        for side in [-1,1]:
            x=lambda v:side*v
            stripe(H,dead,(x(.013),2.216,muzzle-.003),(x(.106),2.225,muzzle-.107),.022,.78,'wet')
            loft(J,ivory,[(x(.138),2.333,.686,0),(x(.143),2.237,.754,.033,.043),(x(.124),2.103,.784,.026,.034),(x(.094),2.041,muzzle-.089,.032,.034),(x(.041),2.017,muzzle-.036,.032),(-.016*side,2.018,muzzle-.036,.022)],15,4)
            for ii in range(11):
                theta=(ii+.5)/11*1.74
                for b,sign in [(H,-1),(J,1)]:
                    if ghoul and side>0 and ii in [2,7] and b==H:continue
                    xx=side*(.109 if b==H else .094)*sin(theta)
                    zz=muzzle-(.16 if elk else .132)*(1-cos(theta))-(.011 if b==H else .047)
                    yy=2.245+.012*ii/10 if b==H else 2.027+.027*ii/10
                    length=r(.043,.072)+(r(.047,.095) if ii==5 and (elk or bat) else 0)
                    loft(b,tooth,[(xx,yy-.009*sign,zz,0),(xx,yy+.006*sign,zz,.012),(xx,yy+length*.48*sign,zz+.007,.010),(xx+.005*side,yy+sign*length,zz-.005,.001)],9,2,'bone')
            # Recessed irregular orbital ring and narrow asymmetric nose cavity.
            rim=[(.034,2.396,.894),(.046,2.438,.905),(.093,2.466,.884),(.151,2.458,.826),(.161,2.412,.805),(.135,2.369,.848),(.077,2.354,.884),(.035,2.373,.893),(.034,2.396,.894)]
            loft(H,ivory,[(x(xx),yy+(side*.006),zz,.014 if i in [1,2,3] else .009) for i,(xx,yy,zz) in enumerate(rim)],11,4)
            stripe(H,(27,20,18),(x(.047),2.389,.872),(x(.14),2.425,.817),.047,.57,'wet',20)
            if not (ghoul and side<0):
                stripe(H,(189,198,217),(x(.073),2.4,.889),(x(.091),2.414,.878),.009,.85,'glow',14)
            else:
                for i in range(8):
                    stripe(H,red,(x(.062+i*.006),2.421,.864),(x(.092+i*.008),2.251,.811),.006,.84,'wet',7)
            stripe(H,cavity,(x(.028),2.285,muzzle-.017),(x(.008),2.363,.905),.015,.88,'wet')
            stripe(H,ivory,(x(.036),2.354,.884),(x(.161),2.303,.789),.021,.82)
            for i in range(6):
                loft([J,J,H],tendon if i%3 else red,[(x(.122+i*.003),2.082,.78,0),(x(.134+i*.003),2.171,.746+i*.01,.009),(x(.151),2.226,.738+i*.016,.007),(x(.14),2.344,.723+i*.014,0)],8,3)
            # Branching fissures meet the orbital lip.
            for i in range(3 if side==1 else 1):
                xx=.039+i*.036
                loft(H,(84,68,53),[(x(xx),2.455,.891-i*.022,0),(x(xx+.002),2.488,.885-i*.022,.003),(x(xx-.011),2.514,.867-i*.023,.002),(x(xx+.009),2.548,.833-i*.026,.0001)],6,2)
            if ghoul:
                # Ruptured jowl and remnants of slack skin
                for i in range(9):
                    x0=x(.112+i*.005)
                    loft([J,J,H,H],(86+i*3,58+i*4,48+i*3),[(x(.064),2.024,.855,0),(x0,2.116,.787+.007*i,.012),(x0,2.241,.81+.003*i,.013),(x(.129+i*.004),2.322,.839,.021),(x(.141),2.392,.748,0)],7,3)
            if shade:
                stripe(H,(113,88,71),(x(.021),2.457,.906),(x(.157),2.493,.818),.014,.62)
                for i in range(7):
                    loft(H,(137,122,104),[(x(.09),2.283,.86,0),(x(.163+i*.006),2.228,.828,.01),(x(.167+i*.006),2.122,.829,.005),(x(.141+i*.007),1.987,.783,0)],6,2)
            if elk or bat:
                loft(H,skin,[(x(.089),2.404,.611,0),(x(.196),2.429,.577,.071,.054),(x(.296),2.475,.503,.059,.042),(x(.436),2.577,.423,0)],14,4)
                stripe(H,red,(x(.167),2.404,.636),(x(.376),2.531,.49),.038,.619)
                if bat:
                    loft(H,(101,85,74),[(x(.089),2.439,.597,0),(x(.18),2.542,.501,.096),(x(.286),2.629,.412,.069),(x(.286),2.761,.493,.041),(x(.182),2.862,.698,0)],17,5,'bone')
                    stripe(H,skin,(x(.035),2.425,.912),(x(.236),2.528,.554),.066,.841)
            if ghoul or elk:
                for i in range(77):
                    a=r(-.91,1.032); xx=.159*cos(a);zz=.652+.194*sin(a)
                    length=r(.19,.597) if ghoul else r(.133,.296)
                    loft(H,(r(37,68),39,35),[(x(xx*.57),2.583,zz-.045,0),(x(xx+.024),2.461,zz,r(.005,.014)),(x(xx+.039),2.384-length*.396,zz+.029,.007),(x(xx+.071),2.359-length,zz+.066,0)],6,2,'hair')
    # Anatomical tethering and costume work.
    outfit(kin,shell,bones,loft,stripe,spur,r)

def outfit(kin,shell,bones,loft,stripe,spur,r):
    elk,ghoul,bat,shade,knight=[kin==k for k in ('Hart','Griever','Vesper','Shroud','Blackthorn')]
    H='head';C='chest';S='spine';P='hips';K='neck'
    ivory=(137,119,91) if elk else (133,115,92) if ghoul else (111,98,96)
    tendon=(106,79,64);red=(98,44,37);dead=(66,48,44);cavity=(23,15,16)
    iron=(90,89,96);gilt=(165,129,88);cloth=(52,48,50);leather=(92,67,53)
    skin=(74,69,79) if bat else (81,68,58) if ghoul else (67,51,44)
    def drape(x,y,z,a,t,v):
        wave=np.sin(13*a+np.cos(6*t+a*3))+.51*np.cos(23*a-3*t)+.26*np.sin(41*a+2*t)
        x+=.027*wave*np.sin(a)
        z+=.027*wave*np.cos(a)
        y+=.018*np.sin(4*a+7*t)+(.078*np.sin(17*a)+.041*np.cos(37*a))*(1-t)**5
        v*=.824+.19*wave
    def plate(x,y,z,a,t,v):
        z+=.043*np.exp(-(a/.221)**2)
        y-=.063*np.exp(-(a/.431)**2)
        v*=.781+.176*np.cos(a*12)+.087*np.sin(31*a+19*t)
    def chain(b,x,y,z,rx,ry,col):
        pts=[(x+rx*cos(i*pi/6),y+ry*sin(i*pi/6),z,.006) for i in range(13)]
        loft(b,col,pts,6,1,'steel',.012)
    if knight:
        shell(H,iron,[(2.112,0,.692,.147,.184),(2.184,0,.732,.193,.263),(2.316,0,.724,.198,.294),(2.476,0,.695,.218,.288),(2.583,0,.641,.186,.232),(2.684,0,.592,.095,.161),(2.724,0,.58,.001,.001)],plate,'steel',56,4)
        shell(C,iron,[(1.583,0,.155,.304,.271),(1.728,0,.134,.366,.347),(1.956,0,.153,.434,.394),(2.067,0,.166,.491,.356),(2.163,0,.136,.416,.266),(2.307,0,.178,.232,.176)],plate,'steel',64,5)
        for i in range(4):
            y=1.221+i*.128
            shell(S,(61+i*5,61+i*5,71+i*5),[(y,0,.068,.364,.298),(y+.022,0,.068,.379,.306),(y+.136,0,.068,.316,.266),(y+.16,0,.071,.292,.205)],plate,'steel',42,3)
        for i in range(11):
            y=2.128+i*.025
            stripe(H,(139,119,92),(-.061,y,1.038+.034*sin(i*.285)),(.061,y,1.038+.034*sin(i*.285)),.008,.637,'steel')
        for i in range(37):
            x=r(-.057,.057)
            loft(H,(77,35,41),[(x,2.557,.669,0),(x,2.727,.617,.028),(x+r(-.031,.031),r(2.786,2.861),.377,.021),(x+r(-.093,.093),r(2.487,2.797),r(-.117,.185),0)],7,3,'hair')
    if shade:
        shell(H,(64,57,56),[(2.006,0,.514,.23,.281),(2.186,0,.526,.254,.293),(2.468,0,.571,.248,.276),(2.603,0,.601,.202,.252),(2.707,0,.616,.01,.027)],drape,'hair',56,5)
        shell([P,S,C,C],cloth,[(.229,0,-.031,.494,.318),(.717,0,.012,.413,.279),(1.17,0,.042,.292,.238),(1.393,0,.085,.215,.173),(1.81,0,.144,.343,.289),(2.071,0,.166,.449,.309),(2.244,0,.201,.392,.217),(2.354,0,.243,.188,.184)],drape,'hair',100,5)
        shell(C,(97,88,74),[(1.826,0,.187,.327,.373),(2.048,0,.193,.475,.337),(2.226,0,.193,.536,.281),(2.302,0,.236,.303,.261),(2.324,0,.298,.156,.222)],drape,'hair',78,4)
        for i in range(37):
            a=(i-18)*.067
            chain(S,.273*sin(a),1.297+.197*abs(a),.079+.251*cos(a),.019,.012,(145,103,57))
        for i in range(19):
            chain(P,.053+.013*sin(i*.165),1.279-.029*i,.346,.012,.019,(128,93,58))
        chain(P,.065,.683,.347,.055,.054,gilt)
        stripe(P,gilt,(.065,.613,.347),(.065,.747,.347),.009,1,'steel')
    if ghoul or elk or bat:
        # Asymmetric paired ribs sweep around the thorax to the sternum.
        for s in [-1,1]:
            for i in range(8):
                u=i/7
                y=1.597+.068*i+.01*s
                w=(.171+.184*sin(.14+2.014*u))*(1.023 if s>0 else 1)
                z=.277+.128*u
                points=[(.014*s,y+.126,-.028,0),(.178*s,y+.096,.001,.023),
                        (s*w,y+.054,.172,.024,.035),(s*w*.873,y-.031,.284,.024),
                        (.143*s,y-.073,z,.017),(.029*s,y-.018,z+.024,.019),(.009*s,y+.042,z+.021,0)]
                if ghoul and s<0 and i in (3,4,5):
                    points=points[:4]+[(s*.205,y-.129,z+.074,0)]
                loft([S,C] if i<2 else C,ivory,points,13,4,'bone')
                if not bat:
                    for j in range(3):
                        x=r(.052,.17)
                        stripe(C,red if j==2 else dead,(x*s,y-.08,z-.037),((x+.089)*s,y+.071,z+.018),.014,.549,'wet',8)
    for s,l in [(-1,'l'),(1,'r')]:
        a='f'+l+'_upper';b='f'+l+'_lower';w='f'+l+'_foot'
        th='b'+l+'_upper';g='b'+l+'_lower';ft='b'+l+'_foot'
        # Olecranon and patella are blended over neighboring joints.
        loft([a,b,b],skin,[(.648*s,1.946,.112,0),(.737*s,1.817,.057,.093,.077),(.816*s,1.758,.016,.082,.093),(.841*s,1.663,.082,.073),(.878*s,1.514,.147,0)],14,4)
        loft([th,g,g],skin,[(.303*s,.826,.198,0),(.364*s,.761,.282,.087,.068),(.409*s,.683,.306,.071,.063),(.443*s,.588,.213,.047),(.429*s,.47,.091,0)],15,4)
        for i in range(6):
            x=i*.017
            loft([b,b,w],tendon if i%3 else red,[((.743+x)*s,1.813,.074,0),((.813+x)*s,1.567,.183,.017),((.883+x)*s,1.36,.252,.012),((.924+x)*s,1.106,.347,.009),((.934+x)*s,.98,.363,0)],7,3)
            loft([th,g,g],tendon,[((.271+x)*s,.831,.267,0),((.342+x)*s,.72,.339,.013),((.39+x)*s,.554,.224,.008),((.413+x)*s,.349,.014,0)],7,3)
        for i in range(5):
            finger='digit_'+l+str(i)
            x=(.966+(i-2)*.042)*s; yy=.992+.009*(i-2)**2
            xx=x+.032*(i-2)*s
            z=.427
            stripe(finger,iron if knight else skin,(x,yy+.036,.361),(xx,yy-.157,z),.031,.81,'steel' if knight else 'hide',10)
            stripe(finger,iron if knight else tendon,(xx,yy-.147,z),(xx-.011*s,yy-.218,.467),.029,.899,'steel' if knight else 'hide',10)
            if knight:spur(finger,(xx,yy-.191,.459),(-.024*s,-.078,.06),.024,iron,8,'steel')
        if shade:
            for i in range(29):
                u=i*2*pi/29
                loft([a,a,b,b,b],cloth,[(.356*s,2.261,.212,0),((.496+.161*cos(u))*s,2.096,.151+.184*sin(u),.057),((.779+.105*cos(u))*s,1.79,.067+.119*sin(u),.054),((.871+.128*cos(u))*s,1.531,.147+.143*sin(u),.049),((.933+.147*cos(u))*s,1.317,.243+.181*sin(u),.044),((.981+.203*cos(u))*s,r(.924,1.271),.254+.191*sin(u),0)],7,3,'hair')
            loft(H,(101,96,89),[(0,2.691,.772,0),(.137*s,2.609,.851,.04),(.211*s,2.439,.917,.039),(.218*s,2.275,.857,.053),(.178*s,2.094,.808,.053),(.024*s,1.96,.641,.042)],14,4,'hair')
            for i in range(24):
                x=r(.158,.249)
                spur(H,(x*s,2.491,r(.582,.835)),(s*r(.028,.201),-r(.393,.689),-.353),r(.012,.045),cloth,7,'hair')
        if elk or bat or ghoul:
            # Draped strips and hoary strands around the pelvis.
            for i in range(37):
                u=r(-1.54,1.54)
                x=.249*cos(u);z=.169*sin(u)
                loft(P,(63,53,44) if not bat else (59,48,54),[(.79*x*s,1.267,z,0),(x*s,1.204,z,.039),((x+.043)*s,1.075,1.36*z,.028),((x+.081)*s,r(.773,1.029),1.59*z,.013),((x+.125)*s,r(.612,.769),1.81*z,0)],6,2,'hair')
            for i in range(21):
                x=r(.11,.314);y=r(1.671,2.047)
                loft(C,tendon if i%3 else dead,[(.047*s,y-.021,.328,0),(.123*s,y+.021,.347,.012),(x*s,y+.13,.266,.011),((x+.146)*s,y+.158,.121,0)],7,3)
            if elk or ghoul:
                for i in range(28):
                    x=r(.214,.519)
                    loft(a,dead,[(x*s,2.212,.073,0),((x+.042)*s,2.247,.142,.017),((x+.097)*s,2.103,.215,.016),((x+.247)*s,r(1.781,2.021),.107,0)],6,2,'hair')
        if knight:
            stripe(H,cavity,(.017*s,2.357,1.042),(.179*s,2.437,.894),.031,.741,'hide',15)
            stripe(H,(255,93,42),(.032*s,2.363,1.052),(.143*s,2.412,.961),.011,.844,'glow',14)
            loft(H,gilt,[(0,2.359,1.087,0),(.079*s,2.411,1.027,.017),(.201*s,2.496,.877,.022),(.241*s,2.519,.706,0)],9,3,'steel')
            loft(H,(74,60,51),[(.14*s,2.456,.562,0),(.278*s,2.527,.502,.1),(.382*s,2.674,.457,.071),(.344*s,2.851,.511,.038),(.267*s,2.972,.673,0)],17,4,'bone')
            for i in range(3):
                x=.482+.074*i;y=2.183-i*.083
                shell(a,iron,[(y-.071,s*x,.132,.214,.234),(y-.019,s*x,.132,.233,.25),(y+.075,s*x,.132,.206,.214),(y+.139,s*x,.132,.153,.172),(y+.184,s*x,.132,.01,.012)],plate,'steel',29,3)
                for q in range(5):
                    xx=x+.156*sin((q-2)*.537);zz=.143+.262*cos((q-2)*.479)
                    stripe(a,gilt,(s*xx,y-.064,zz),(s*xx,y-.026,zz),.016,.73,'steel',8)
                spur(a,(s*x,y+.095,.154),(.177*s,.258-.049*i,-.088),.059,iron,13,'steel')
            for i in range(5):
                loft(C,gilt,[(0,1.74+i*.072,.524,0),(.096*s,1.787+i*.072,.544,.012),(.223*s,1.844+i*.072,.507,.009),(.391*s,1.929+i*.072,.377,0)],9,3,'steel')
            for i in range(4):
                x=.218+.041*i;y=1.209-i*.092
                shell(th,(68,65,72),[(y-.087,s*x,.135,.151,.171),(y-.046,s*x,.133,.156,.194),(y+.058,s*x,.117,.147,.161),(y+.08,s*x,.126,.117,.12)],plate,'steel',26,3)
            stripe(g,iron,(.384*s,.803,.301),(.43*s,.557,.199),.126,.971,'steel',14)
            stripe(ft,iron,(.44*s,.113,-.084),(.461*s,.046,.363),.151,.68,'steel',18)
            for i in range(11):
                x=.038+.031*i
                loft(P,(74,29,35),[(x*s,1.318,.252,0),(x*s,1.19,.325,.042),(x*s,1.01,.361,.041),(x*s,.83,.378,.033),((x+.018)*s,r(.471,.727),.398,0)],8,3,'hair')

