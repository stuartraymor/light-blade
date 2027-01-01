"""Species-specific canine, porcine, feline, bovine, amphibian and reptile heads."""
from math import sin,cos,pi
import numpy as np
A=np.array
def unit(v):return v/max(np.linalg.norm(v),1e-10)
def face(name,bones,parts,loft,stripe,spur,r,skin,plate,chin,z0,S,L):
    h='head';j='jaw'
    origin=A([0,chin,z0])
    def point(x,y,z):return origin+A([x,y,z])*S
    def trace(b,c,pts,n=17,k=3,m='hide',noise=.02):
        loft(b,c,[(*point(*q[:3]),*(v*S for v in q[3:])) for q in pts],n,k,m,noise)
    def arc(b,c,p,q,w,f=1,m='hide',n=12):
        stripe(b,c,point(*p),point(*q),w*S,f,m,n)
    def fang(b,p,v,w,color,n=11,bend=(0,0,-.16)):
        spur(b,point(*p),S*A(v),w*S,color,n,'bone',bend)
    bull=name=='MoorlandBull';cat=name=='ThornbackCat';boar=name=='BriarBoar';toad=name=='HornedToad'
    monitor=name=='IronhideMonitor'
    skull=name in ('SkullCrawler','OssuaryHound','SkullHound')
    tooth=(213,191,146);dark=(29,21,18);gum=(103,43,42);wet=(55,22,29)
    cranium=(179,154,117) if skull else skin
    width=.254 if toad else .199 if bull or monitor else .183 if cat else .166
    snout=.168 if bull else .192 if toad else .126 if monitor else .102 if cat or boar else .093
    reach=.195+.264*L-(.069 if bull or toad else -.006 if cat else 0)
    drop=.04 if toad else .079 if monitor else .113 if boar else .218
    if skull:drop=.234
    if bull:drop=.146
    if cat:drop=.195
    if name=='AshenRidgeback':drop=.135
    if not toad:trace(h,cranium,[(0,.015,-.153,0),(0,.041,-.046,width*.861,.143),(0,.021,.081,width,.18),(0,.004,.171,width*.965,.137),(0,-.023,.229,width*.796,.097),(0,-.045,reach-.052,snout,.074),(0,-.057,reach,.831*snout,.061),(0,-.054,reach+.019,0)],34,5,'hide',.016)
    if not toad:trace(j,cranium,[(0,-.02,.021,0),(0,-.081,.124,width*.864,.087),(0,-.111-drop*.641,.196,width*.753,.066),(0,-.111-drop,reach-.089,snout*.993,.049),(0,-.113-drop,reach-.049,.741*snout,.041),(0,-.096-drop,reach-.031,0)],23,4)
    if not (toad or cat):arc(h,dark,(0,-.056,.104),(0,-.116-drop,.141),width*.537,.631,'wet')
    if not (toad or skull or cat):arc(j,gum,(0,-.092,.171),(0,-.083-drop,reach-.057),snout*.677,.411,'wet')
    if not (toad or monitor or skull or bull):
        F=(109,67,61) if boar else (62,41,39) if cat else (41,34,32)
        trace(h,F,[(0,-.053,reach-.063,0),(0,-.026,reach-.022,snout*.912,.066),(0,-.037,reach+.019,snout*.912,.046),(0,-.043,reach+.032,snout*.721,.032),(0,-.051,reach+.037,0)],22,4,'wet')
    if bull:
        trace(h,(76,57,49),[(0,-.009,reach-.113,0),(0,-.031,reach-.067,.139,.072),(0,-.037,reach+.014,.163,.079),(0,-.057,reach+.046,.128,.062),(0,-.068,reach+.055,0)],30,5,'hide')
        for a in [-1,1]:
            arc(h,(27,19,19),(.044*a,-.058,reach+.056),(.114*a,-.021,reach+.038),.031,.774,'hide')
            for k in range(4):
                arc(h,skin,(.104*a,-.031,reach-.146-k*.021),(.153*a,-.069,reach-.038-k*.021),.033,.814)
    from snarl import snarl
    snarl(name,trace,arc,fang,reach,drop,snout,width,skin,cranium,r)
    from jaws import details
    details(name,trace,arc,fang,reach,drop,snout,width,skin,cranium,r)
    if toad:
        trace(h,(121,106,73),[(0,-.061,-.109,0),(0,-.159,.01,.188,.114),(0,-.151,.181,.219,.106),(0,-.144,.268,.173,.082),(0,-.109,.331,.103,.026),(0,-.099,.351,0)],24,4)
    for s in [-1,1]:
        # Oriented corneal surface uses its own iris texture across the entire dish.
        center=point((width*.767 if not toad else .184)*s,.109 if toad else .065,.191 if not cat else .203)
        radius=S*(.041 if toad else .039 if cat else .033)
        Z=unit(A([s*(1.234 if monitor else .471),.094,1]))
        X=unit(np.cross([0,1,0],Z));Y=np.cross(Z,X)
        def eye(x,y,z):return center+radius*(X*x+Y*(y+.236*s*x)+Z*z)
        stripe(h,dark,eye(-1.63,-.179,-.201),eye(1.63,.028,-.201),radius*1.07,.813,'wet',18)
        P=[];N=[];UV=[];faces=[];steps=48
        for k in range(10):
            for i in range(steps+1):
                t=i*2*pi/steps;rad=(k+.003)/9
                x=1.182*rad*cos(t);y=rad*sin(t)*(.936 if toad else .796)
                P.append(eye(x,y,.939-.568*rad**2))
                N.append(unit(Z+X*x*.772+Y*y*.945));UV.append([.5+.49*rad*cos(t),.5+.49*rad*sin(t)])
                if k and i:
                    z=len(P)-1
                    faces.extend([(z-steps-2,z-1,z),(z-steps-2,z,z-steps-1)])
        v=len(P)
        parts.setdefault('eye',[]).append(([A(P),A(N),A(UV),np.ones((v,3)),np.tile([list(bones).index(h),0,0,0],(v,1)),np.tile([1.,0,0,0],(v,1))],A(faces)))
        for d in [-1,1]:
            pts=[]
            for t in np.linspace(-1,1,13):
                arc_y=(1-t*t)**.734
                yy=(.657 if toad else .471)*d*arc_y
                pts.append((*eye(1.229*t,yy,.344+.21*arc_y),radius*(.176+.073*arc_y)))
            loft(h,cranium if d==1 else skin,pts,10,2)
        stripe(h,plate if boar or monitor or toad else cranium,eye(-1.21*s,.62,.48),eye(1.872*s,1.624,-1.179),radius*1.15,.859,'hide',18)
        # Jugal arch and lip fold follow the tooth rows
        arc(h,cranium,(.062*s,-.067,.221),(.183*s,.003,.058),.049,.783)
        if not toad:
            trace(h,(58,28,28) if not monitor else hide_color(skin),[(.094*s,-.036,.128,0),(.138*s,-.061,.19,.027),(.102*s,-.111,reach-.117,.017),(.061*s,-.112,reach-.028,.013),(.003*s,-.117,reach-.004,.006)],12,3,'wet')
            count=16 if monitor else 13
            for k in range(count):
                u=(k+.5)/count
                z=reach-.006-(reach-.158)*u**1.4
                x=s*(snout*.85*sin(min(u*4,1.57))+.036*u)
                for b,d in [(h,-1),(j,1)]:
                    length=r(.039,.068)
                    if k==4 and not monitor:length=.134 if cat else .113
                    if b==h: y=-.091+.041*u
                    else: y=-.099-drop+u**1.78*drop+.014
                    fang(b,(x*(.89 if b==j else 1),y,z-(.061 if b==j else .009)),(.005*s,d*length,-.012 if d<0 else .008),.018 if length>.085 else .009,tooth)
        else:
            trace(h,(145,124,78),[(.111*s,-.111,.108,0),(.208*s,-.099,.157,.019),(.183*s,-.111,.256,.017),(.129*s,-.099,.319,.017),(0,-.099,.347,.011)],16,4)
            fang(h,(.148*s,.124,.059),(.124*s,.174,-.125),.072,plate,16)
        if monitor or toad:
            for k in range(6):
                fang(h,(s*(.154+.008*k),.067-k*.015,.122-k*.044),(.089*s,.047,-.103),.031,plate)
            arc(h,dark,(.078*s,.023,reach-.047),(.061*s,.031,reach-.018),.016,.62,'wet')
        elif skull:
            arc(h,dark,(.024*s,-.046,reach+.013),(.037*s,.007,reach-.038),.024,.632,'wet')
            for i in range(3):
                arc(h,(128,104,79),(.031*s,.031+i*.018,reach-.059-i*.037),(.081*s,-.016+i*.011,reach-.042-i*.041),.009,.76)
        else:
            if boar:arc(h,(28,15,16),(.031*s,-.058,reach+.041),(.062*s,-.017,reach+.033),.025 if boar else .019,.727,'wet')
            for i in range(4):
                arc(h,skin,(.006*s,.016+i*.011,reach-.072-.027*i),(.091*s,-.023+i*.014,reach-.067-i*.027),.012,.791)
        if not (monitor or toad or name=='SkullHound'):
            ear=.274 if bull or boar or cat else .319
            trace(h,skin,[(.097*s,.039,.011,0),(.164*s,.104,.036,.081,.049),(.218*s,.19,.025,.073,.043),(ear*s,.392 if not bull else .177,-.107,0)],16,4)
            arc(h,(74,41,38),(.143*s,.073,.076),(ear*.936*s,.312 if not bull else .16,-.065),.043,.521)
        if skull:
            for k in range(4):
                fang(h,(.123*s,.011+.034*k,.119),(.138*s,.013+k*.013,-.168),.041,cranium)
        if bull:
            trace(h,(132,105,82),[(.086*s,.091,.109,0),(.164*s,.158,.096,.088),(.294*s,.193,.115,.078),(.376*s,.282,.128,.059),(.393*s,.39,.095,.042),(.357*s,.493,.051,.022),(.262*s,.604,.037,0)],24,5,'bone',.028)
        if boar:
            trace(h,tooth,[(.053*s,-.154,reach-.117,0),(.116*s,-.101,reach-.082,.044),(.189*s,-.058,reach-.053,.036),(.217*s,.021,reach-.041,.027),(.202*s,.121,reach-.081,.016),(.157*s,.174,reach-.119,0)],17,4,'bone')
            for i in range(4):
                arc(h,plate,(.021*s,.15-i*.036,.114+.061*i),(.141*s,.111-i*.039,.117+.067*i),.046,.699,'bone')
        if name in ('CoalWhelp','SkullCrawler'):
            fang(h,(.102*s,.111,.078),(.094*s,.233,-.142),.049,plate,13,bend=(.151*s,0,.167))
        if cat:
            for i in range(14):
                v=r(-.093,.076)
                trace(h,(187,178,147),[(s*.076,-.069,reach-.069,0),(s*.109,-.061,reach-.046,.0017),(.201*s,-.051+v*.3,reach-.033,.0012),(s*r(.234,.348),-.087+v,reach-r(.057,.169),0)],6,2,'hair')
def hide_color(s):return tuple(v*.621 for v in s)


