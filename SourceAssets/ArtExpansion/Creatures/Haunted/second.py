"""Second pass from first in-engine review. Operate on fresh generated buffers, never exported files."""
import numpy as np
from math import sin,cos,pi
def revise_mesh(role,parts,bones,bone,loft,stripe,spur,r,scale,light):
    names=list(bones)
    C='chest';P='hips';H='head';J='jaw';S='spine';K='neck'
    iron=(99,91,101);gold=(181,146,92);dark=(32,24,25);leather=(88,65,53)
    ivory=(212,181,128)
    def strip(func):
        for m in parts:
            parts[m]=[(d,f) for d,f in parts[m] if not func(m,names[d[4][0,0]],d[0])]
    def each():
        for m in parts:
            for d,f in parts[m]:yield m,names[d[4][0,0]],d
    for m,b,d in each():d[0]/=scale
    if role=='ForestSorcerer':
        light=[.37,.008,.84]
        strip(lambda m,b,v:b.startswith(('bl_','br_')) and not b.endswith('foot') or b==H and m=='glow' or b==H and m=='wet')
        for m,b,d in each():
            x,y,z=d[0].T
            if b=='fl_foot':y-=.248*np.maximum(0,y-1.05)/2.05
            if b==H and m=='hair' and y.min()<2.17 and z.max()>.48:
                y+=np.maximum(0,2.301-y)*.34
                z-=.019
            if b==H and m=='hide' and np.ptp(x)<.108:z-=.021
            if m=='glow':d[3]*=[.51,.053,.736]
        skin=(176,131,108)
        for s,l in [(-1,'l'),(1,'r')]:
            ft='b'+l+'_foot'
            stripe(ft,leather,(s*.443,.124,-.107),(s*.449,.071,.382),.149,.73,'hide',18)
            stripe(ft,iron,(s*.437,.046,.039),(s*.426,.429,.062),.128,1,'steel')
            stripe(ft,iron,(s*.449,.09,.166),(s*.453,.072,.386),.135,.592,'steel')
            for i in range(4):
                stripe(ft,gold,(s*.319,.148+.051*i,.124),(s*.562,.148+.051*i,.124),.014,.61,'steel')
            for i in range(26):
                a=(i+.5)*pi/26
                x=s*sin(a);z=cos(a)
                cloth=(62,38,72) if i%5 else (93,69,89)
                loft([S,P,P,P],cloth,[(.278*x,1.641,.118+.283*z,0),(.316*x,1.283,.072+.334*z,.071),(.491*x,.826,.091+.391*z,.086),(.586*x,.386,.047+.411*z,.081),(.663*x,.143+.099*cos(7*a),-.042+.468*z,0)],10,4,'hair')
            for i in range(3):
                x=.39+.117*i
                y=2.243-i*.103
                loft('f'+l+'_upper',iron,[(x*s,y-.069,.13,0),(x*s,y,.128,.231,.285),(x*s,y+.092,.125,.204,.264),(x*s,y+.141,.122,.142,.172),(x*s,y+.169,.121,0)],23,3,'steel')
                loft('f'+l+'_upper',gold,[(s*(x+.237*cos(a)),y+.015,.125+.291*sin(a),.014) for a in np.linspace(0,2*pi,28)],8,1,'steel')
            # Face is already offset in the bind-space posture pass.
            stripe(H,dark,(.022*s,2.371,.631),(.134*s,2.413,.547),.031,.738,'wet')
            stripe(H,(209,121,245),(.042*s,2.383,.65),(.096*s,2.399,.618),.011,.96,'glow')
            stripe(H,skin,(.025*s,2.406,.632),(.154*s,2.436,.503),.032,.773)
            stripe(H,(52,41,47),(.017*s,2.413,.658),(.16*s,2.468,.516),.021,.862,'hair')
            stripe(H,skin,(.039*s,2.33,.658),(.162*s,2.359,.539),.042,.752)
            stripe(H,(112,61,54),(.003*s,2.244,.679),(.061*s,2.245,.639),.017,.616,'wet')
            for i in range(8):
                x=.021*i
                stripe(H,(48+i*3,42+i*3,44+i*3),(s*x*.398,2.271,.688),(s*(x*.46+.036),2.221,.665-.071*x),.014,.682,'hair')
            for i in range(4):
                loft(C,gold,[(s*.006,1.582+.109*i,.504,0),(s*.152,1.697+.093*i,.549,.016),(s*.334,1.788+.094*i,.464,.019),(s*.46,1.9+.096*i,.253,0)],10,3,'steel')
    elif role in ('LanternImp','RuinSkulker'):
        imp=role=='LanternImp';k=.55 if imp else .86
        light=[.92,.179,.012] if imp else [.924,.59,.091]
        skin=(90,65,61) if imp else (81,76,85)
        strip(lambda m,b,v:b in (H,J) or b.startswith('tail_'))
        origin=np.array([0,-k*.56,k*.286])
        keep=set(id(d) for m,b,d in each())
        # Long maxilla, defined muzzle planes, independently animated lower teeth.
        loft(H,skin,[(0,2.212,.862,0),(0,2.238,.839,.114,.143),(0,2.273,.804,.137,.184),(0,2.311,.754,.161,.208),(0,2.418,.668,.181,.233),(0,2.523,.59,.136,.193),(0,2.579,.493,0)],32,4)
        stripe(H,(34,13,17),(0,2.029,.721),(0,2.288,.831),.111,.779,'wet',20)
        stripe(J,(118,42,49),(0,2.107,.717),(0,2.027,.943),.069,.403,'wet')
        for s in [-1,1]:
            loft(J,skin,[(.146*s,2.34,.654,0),(.144*s,2.197,.691,.058),(.108*s,2.064,.764,.041),(.072*s,2.016,.896,.039),(0,2.013,.931,.044),(-.043*s,2.018,.912,0)],16,4)
            for i in range(12):
                u=(i+.41)*1.55/12
                x=s*.121*sin(u)
                for j in range(2):
                    v=-1 if not j else 1
                    z=.967-.191*(1-cos(u))-.034*j
                    y=2.252+.022*(i/11) if not j else 2.032+.041*(i/11)
                    length=r(.037,.065)+(.068 if i==5 else 0)
                    loft(H if not j else J,ivory,[(x,y-.014*v,z,0),(x,y,z,.016),(x,y+.411*v*length,z+.008,.011),(x-.011*s,y+length*v,z-.014,0)],9,3,'bone')
            stripe(H,(92,31,32),(.004*s,2.243,.967),(.119*s,2.24,.844),.022,.755,'wet')
            stripe(H,dark,(.009*s,2.271,.997),(.063*s,2.328,.964),.024,.813,'wet')
            stripe(H,(25,18,19),(.034*s,2.351,.952),(.147*s,2.421,.822),.051,.851,'wet',18)
            stripe(H,(255,94,16) if imp else (255,194,58),(.057*s,2.368,.965),(.105*s,2.404,.916),.019,.783,'glow',15)
            stripe(H,skin,(.015*s,2.368,.967),(.209*s,2.502,.631),.053,.737)
            stripe(H,skin,(.045*s,2.324,.941),(.182*s,2.372,.752),.038,.878)
            for i in range(6):
                stripe(H,skin,(.042*s,2.405+.014*i,.929-.016*i),(.185*s,2.467+.012*i,.673),.013,.626)
                loft([H,J],(92,55,56),[(.142*s,2.299,.704+i*.016,0),(.139*s,2.187,.712+i*.015,.01),(.112*s,2.097,.758+i*.016,.009),(.098*s,2.044,.804+i*.013,0)],8,3)
            ear=.387 if imp else .294
            loft(H,skin,[(.098*s,2.359,.62,0),(.197*s,2.422,.605,.076,.069),(.236*s,2.524,.546,.058,.031),(ear*s,2.701,.353,0)],17,5)
            stripe(H,(123,73,65),(.165*s,2.418,.691),((ear-.03)*s,2.682,.395),.044,.593)
            for i in range(3 if imp else 1):
                spur(H,(s*(.051+i*.038),2.477,.617),(.024*s,.183-.017*i,-.211),.032,leather)
        for m,b,d in each():
            if id(d) not in keep:d[0]+=origin
        for s,l in [(-1,'l'),(1,'r')]:
            stripe(C,skin,(s*.019,1.684-.33*k,.343+.16*k),(s*.423,2.292-.48*k,.151+.291*k),.173,.786)
            stripe('f'+l+'_upper',skin,(s*.317,2.299-.45*k,.19+.289*k),(s*.799,1.781-.29*k,.052+.179*k),.138,.81)
        loft([P]+['tail_'+str(i) for i in range(5)],skin,[(.681*sin(2.5*u)-.201*u,.995-.451*sin(3.84*u),-.064-1.689*u,.083*(1.07-u)) for u in np.linspace(0,1,16)],16,3)
    else:
        light=elder(role,parts,each,strip,bones,loft,stripe,spur,r,light)
    for m in list(parts):
        if not parts[m]:del parts[m]
    for m,b,d in each():d[0]*=scale
    return light


def elder(role,parts,each,strip,bones,loft,stripe,spur,r,light):
    C='chest';P='hips';H='head';J='jaw';S='spine';K='neck'
    iron=(123,107,89);gold=(183,146,91);dark=(39,32,29);ivory=(186,169,134)
    moss=(83,91,42);bark=(101,71,52);sides=[(-1,'l'),(1,'r')]
    def link(b,x,y,z,a,width=.043,height=.064,c=iron):
        loft(b,c,[(x+width*cos(t)*cos(a),y+height*sin(t),z+width*cos(t)*sin(a),.013) for t in np.linspace(0,2*pi,18)],7,1,'steel',.02)
    if 'Antlered' in role or 'Mossbound' in role:
        thin=role=='AntleredForestHorror';lord=role=='AntleredLord';elk=role=='MossboundElkHorror'
        strip(lambda m,b,v:b==H and (v[:,1].max()>2.652 or m=='hair' and v[:,1].max()>2.581 or m=='glow') or b.startswith('f') and m=='bone' and v[:,1].max()>2.381)
        for m,b,d in each():
            x,y,z=d[0].T
            if b in (H,J):
                x*=.811 if thin else 1.164 if lord else 1.014
                t=np.maximum(z-.807,0)
                y-=t*(.522 if elk else .271 if thin else .059)
                z+=t*(.476 if elk else .34 if thin else -.226 if not lord else .06)
                if thin:d[3]*=[.68,.594,.433]
                if lord:d[3]*=[.871,.88,.925]
            if m=='bone' and b==C and thin:d[3]*=.475
        for s,l in sides:
            a='f'+l+'_upper';b='f'+l+'_lower'
            if thin:
                shaft=[(.058,2.438,.664,0),(.157,2.591,.59,.058),(.233,2.782,.55,.043),(.465,2.891,.52,.039),(.537,3.065,.45,.031),(.473,3.292,.231,.017),(.561,3.481,.216,0)]
                hue=(126,103,78)
            elif lord:
                shaft=[(.065,2.458,.667,0),(.191,2.622,.589,.092),(.334,2.719,.53,.077),(.625,2.703,.51,.076),(.927,2.742,.462,.057),(1.118,2.957,.399,.037),(1.156,3.184,.528,.022),(1.062,3.364,.706,0)]
                hue=(153,130,97)
            elif elk:
                shaft=[(.046,2.439,.644,0),(.156,2.586,.619,.081),(.328,2.857,.544,.066),(.731,2.977,.418,.062),(.978,2.94,.433,.048),(1.177,3.159,.472,.035),(1.226,3.366,.658,.017),(1.114,3.586,.781,0)]
                hue=ivory
            else:
                shaft=[(.061,2.432,.674,0),(.174,2.602,.524,.067),(.432,2.659,.367,.058),(.729,2.608,.403,.051),(.896,2.689,.527,.037),(.953,2.851,.71,.021),(.933,2.993,.871,0)]
                hue=(171,143,106)
            loft(H,hue,[(s*x,y,z,w) for x,y,z,w in shaft],16,4,'bone')
            for i,(x,y,z,w) in enumerate(shaft[1:-2]):
                q=(-1 if i%2 else 1)
                height=r(.243,.564) if elk or lord else r(.159,.298)
                if thin and s==1 and i==2:height*=.41
                loft(H,hue,[(x*s,y-.038,z,0),(x*s,y+.014,z,w*.749),((x+.078*q)*s,y+.141,z+.062,w*.563),((x+.119*q)*s,y+height*.76,z+.159,w*.353),((x+.173*q)*s,y+height,z+.302,0)],12,4,'bone')
                if lord or elk or thin:
                    spur(H,(x*s,y,z),(.16*s,.171,-.251),w*.711,hue)
                if elk or lord:
                    drop=r(.216,.46)
                    if elk:
                        for j in range(12):
                            xx=x+r(-.051,.069)
                            loft(H,moss,[(xx*s,y+.039,z,0),(xx*s,y,z,.024),((xx+.012)*s,y-.126,z+.039,.017),((xx+.061)*s,y-r(.22,.48),z+.057,0)],7,2,'hair')
                    else:
                        for j in range(3):link(H,x*s,y-.104*j,z,.867*(j%2),.034,.066,gold)
                        drop=.271
                    stripe(H,bark,(s*x,y,z),(s*x,y-drop,z+.05),.011,.87,'hide')
                    stripe(H,ivory,(s*(x-.056),y-drop-.092,z+.05),(s*(x+.056),y-drop+.092,z+.05),.023,.911,'bone')
                    for q in [-1,1]:stripe(H,ivory,(s*(x+.052*q),y-drop+.092*q-.037,z+.05),(s*(x+.052*q),y-drop+.092*q+.037,z+.05),.034,.992,'bone')
            if not thin:
                x=.093 if lord else .079
                stripe(H,(94,178,255) if elk else (174,193,226),(s*(x-.019),2.388,.909),(s*(x+.017),2.417,.883),.015,.88,'glow')
            if lord or not (elk or thin):
                for i in range(88 if lord else 51):
                    x=r(.116,.541);y=2.336-.411*(x-.247)**2;z=r(.182,.371)
                    loft(C,(r(43,87),48,44),[(s*x*.65,y-.017,z-.121,0),(s*x,y,z,.052),((x+.076)*s,y-.133,z+.053,.04),((x+.167)*s,y-r(.261,.577),z+.124,0)],8,3,'hair')
                for i in range(26):
                    x=r(.09,.212)
                    spur(H,(s*x,r(2.434,2.551),.626),(.171*s,-r(.281,.693),-.084),.035,dark,7,'hair')
            if thin or elk:
                for i in range(9):
                    x=r(.298,.503);y=2.244;z=r(.093,.224)
                    loft(a,bark,[(s*x,y-.09,z,0),(s*x,y,z,.036),(s*(x+.216),y+.136,z-.093,.027),(s*(x+.291),y+.158,z-.227,.022),(s*(x+.453),y+r(.227,.54),z-.338,0)],9,3,'bone')
                    spur(a,(s*(x+.216),y+.136,z-.093),(.021*s,.229,-.186),.022,bark)
                for i in range(17):
                    x=r(.787,.921)
                    loft(b,bark,[(s*.784,1.786,.052,0),(s*x,1.542,.197,.026),(s*(x+.11),1.339,.287,.021),(s*.983,1.059,.371,0)],8,3)
            if lord:
                for i in range(5):
                    x=.968-.019*i
                    loft(b,gold,[(s*x+.109*sin(t),1.112+.059*i,.312-.023*i+.113*cos(t),.012) for t in np.linspace(0,2*pi,24)],7,1,'steel')
        if thin:light=[.091,.108,.16]
    elif role in ('SpinebackCorpseCrawler','ChainedPaleGhoul','HoodedScytheRevenant'):
        reaper=role=='HoodedScytheRevenant';crawler=role=='SpinebackCorpseCrawler'
        if reaper:
            strip(lambda m,b,v:b=='fl_foot' and m in ('steel','hide') and (m=='steel' or np.ptp(v[:,1])>.55))
            w='fl_foot'
            loft(w,bark,[(-.67,1.549,.494,0),(-.721,1.433,.473,.052),(-.967,.987,.425,.051),(-1.313,.687,.378,.061),(-1.559,.621,.431,.057),(-1.759,.611,.478,0)],15,4,'hide')
            loft(w,(199,174,146),[(-1.415,.688,.426,0),(-1.569,.717,.45,.028,.12),(-1.839,.614,.49,.029,.129),(-2.013,.416,.493,.026,.111),(-2.071,.208,.461,.019,.077),(-2.036,.094,.43,.014,.038),(-1.955,.019,.369,0)],14,5,'steel')
            for i in range(10):
                u=i/9
                spur(w,(-1.572-.496*sin(u*1.49),.736-.542*u*u,.484),(-.076,.059,.031),.031,iron,9,'steel')
            for s,l in sides:
                for i in range(28):
                    x=r(.189,.277)
                    loft(H,(139,117,85),[(s*.143,2.663,.745,0),(s*x,2.547,.813,.044),(s*(x+.061),2.288,.799,.038),(s*(x+.166),2.138,.546,.035),(s*(x+.336),r(1.306,1.886),.219,0)],7,3,'hair')
        else:
            k=1.22 if crawler else 1.05
            for m,b,d in each():
                x,y,z=d[0].T
                if b in (H,J):
                    y+=.206*(z-.986)
                    y[:]=1.713+(y-1.713)*1.385
                    x*=.924
                if b==C and m=='steel':d[3]*=1.71
            for s,l in sides:
                for i in range(7):
                    y=1.871-.072*i;z=.213-.038*i
                    spur(C,(s*.066,y,z),(.134*s,.272,-.218),.064,ivory)
                if not crawler:
                    for i in range(10):
                        u=i/9
                        link(C,s*(.067+.479*u),1.204+.484*u*u,.591-.073*u,1.143*(i%2),.051,.074)
                    for i in range(7):link('f'+l+'_lower',s*(.804+.031*i),1.477-.117*i,.325+.017*i,.957*(i%2),.059,.081)
                    for i in range(5):link('f'+l+'_foot',s*(1.064+.025*i),.719-.103*i,.391,1.268*(i%2),.05,.077)
            if crawler:light=[.109,.14,.218]
    else:
        light=last(role,parts,each,strip,bones,loft,stripe,spur,r,light)
    return light


def last(role,parts,each,strip,bones,loft,stripe,spur,r,light):
    C='chest';P='hips';H='head';J='jaw';S='spine';K='neck'
    iron=(142,129,117);gold=(198,157,96);dark=(39,32,29);ivory=(186,169,134)
    bark=(101,71,52);sides=[(-1,'l'),(1,'r')]
    if role in ('MarchingAxeman','CorruptedKnight','LanternWarden'):
        axe=role=='MarchingAxeman';knight=role=='CorruptedKnight'
        if not knight:strip(lambda m,b,v:m=='hair' and b==H)
        for m,b,d in each():
            if m=='steel':d[3][:]=np.clip(d[3]*([1.87,1.63,1.81] if knight else [1.74,1.98,2.14]),0,1)
            if m=='hair' and b==P:d[3]*=[.521,.753,.91] if axe else [1.32,1.19,1.61]
        for s,l in sides:
            a='f'+l+'_upper';g='b'+l+'_lower'
            for i in range(8):
                x=s*(.017+.02*i)
                stripe(H,gold if knight else iron,(x,2.146,.939-.317*abs(x)),(x,2.308,.837-.28*abs(x)),.012,.674,'steel')
            for i in range(4):
                y=1.671+i*.098
                loft(C,gold if knight else iron,[(0,y,.593,0),(s*.17,y+.093,.568,.022),(s*.32,y+.156,.467,.019),(s*.462,y+.211,.249,0)],12,4,'steel')
                loft(g,iron,[(s*.428,.206+i*.104,.012+i*.069,0),(s*.439,.254+i*.104,.021+i*.062,.133),(s*.416,.304+i*.104,.047+i*.061,.13),(s*.406,.352+i*.104,.056+i*.071,0)],18,3,'steel')
            if knight:
                for i in range(35):
                    x=.074+.021*i
                    y=r(.089,.354)+.067*sin(i*3)
                    loft([C,S,P,P],(51,33,68),[(s*.229,2.273,.119,0),(s*x*.862,1.929,-.316,.07),(s*x,1.194,-.54,.058),(s*x*1.25,.62,-.724,.074),(s*(x*1.51+.071),y,-.926,0)],7,3,'hair')
                for i in range(7):
                    x=.096+.041*i
                    stripe(P,gold,(s*(x+.045),.558+.059*i,.384),(s*x,1.277,.326),.013,.652,'steel')
            elif axe:
                for i in range(45):
                    x=r(.289,.659);z=r(.121,.371)
                    spur(a,(s*x,2.336,z),(.263*s,-r(.265,.444),.051),.056,(82,75,61),7,'hair')
                for i in range(6):spur(a,(s*(.411+.067*i),2.317,.186),(.276*s,.359-.033*i,-.177),.057,iron,12,'steel')
            else:
                for i in range(12):
                    x=.034*i
                    loft(S,iron,[(x*s,1.578,.227,0),(x*s,1.408,.356,.023),((x+.044)*s,1.125,.383,.024),((x+.089)*s,.889,.413,0)],8,3,'steel')
                for i in range(3):
                    loft(H,iron,[(s*.17,2.437,.513,0),(s*.21,2.528,.497,.041),(s*(.221+.054*i),2.681,.356,.037),(s*(.266+.087*i),2.88,.343,0)],10,4,'steel')
    elif role in ('WingedGargoyle','VesperFlight'):
        flight=role=='VesperFlight'
        strip(lambda m,b,v:b.startswith('tail_'))
        for m,b,d in each():
            if b.startswith('wing_'):
                x,y,z=d[0].T
                y+=(.414 if flight else -.114)*np.clip(abs(x)-.25,0,1.24)
                if np.ptp(x)>.314 and len(x)==588:d[3]*=[.9,1.036,.84] if flight else [1.24,1.29,.87]
            if b in (H,J):
                x,y,z=d[0].T
                z+=np.clip(z-.741,0,1)*.462
                x*=.884 if flight else 1.029
        loft([P]+['tail_'+str(i) for i in range(5)],dark,[(.681*sin(2.5*u)-.201*u,.995-.451*sin(3.84*u),-.064-1.689*u,.083*(1.07-u)) for u in np.linspace(0,1,16)],16,3)
        for s,l in sides:
            for i in range(48 if flight else 18):
                x=r(.138,.417)
                loft(C,(64,59,61),[(s*x,2.178,.176,0),(s*x,2.191,.281,.039),(s*(x+.036),2.046,.358,.031),(s*(x+.099),r(1.73,1.91),.389,0)],7,3,'hair')
            for i in range(5):
                stripe(H,(74,68,73),(s*.035,2.311+.019*i,1.051-.022*i),(s*.166,2.378+.019*i,.864-.023*i),.029,.692)
                spur('b'+l+'_lower',(s*.421,.621-.066*i,.121-.059*i),(.084*s,.052,-.219),.032,iron)
            if not flight:
                loft(H,iron,[(s*.089,2.481,.643,0),(s*.196,2.553,.627,.079),(s*.364,2.677,.567,.061),(s*.454,2.811,.648,.031),(s*.426,2.947,.729,0)],18,4,'bone')
    elif role=='VeiledRuinWraith':
        strip(lambda m,b,v:m=='glow')
        for m,b,d in each():
            if b in (H,J):
                x,y,z=d[0].T
                if m=='hide':d[3][:]=np.clip(d[3]*[1.37,1.43,1.762],0,1)
                if b==J:y-=.081
            if m=='hair':d[3]*=[.734,.751,.872]
        for s,l in sides:
            for i in range(36):
                x=r(.168,.293);z=r(.437,.654)
                loft(H,(57,53,57),[(s*.079,2.611,z-.116,0),(s*x,2.519,z,.032),(s*(x+.051),2.218,z+.039,.042),(s*(x+.213),1.828,z-.089,.029),(s*(x+.613),r(.89,1.616),z-.551,0)],7,3,'hair')
            for i in range(44):
                x=r(.036,.521);y=r(.124,.971)
                loft([C,S,P,P],(58,59,67),[(s*.266,2.212,.096,0),(s*x,1.628,.031,.058),(s*x*1.271,1.101,-.19,.049),(s*(x*1.49+.116),y,-.528,.041),(s*(x*1.999+.36),y*.73,-.822,0)],7,3,'hair')
            for i in range(8):
                x=s*(.112+i*.007)
                stripe(H,(177,163,143),(x,2.302,.696-i*.012),(x*.676,1.934,.655-i*.006),.016,.761)
    elif role=='GraveyardRevenant':
        strip(lambda m,b,v:m=='glow')
        for m,b,d in each():
            if b in (H,J):
                x,y,z=d[0].T
                y+=.116*x
                x*=.862
                if b==J:y-=.064
            if b==C and m=='bone':d[3]*=[.517,.589,.553]
        for s,l in sides:
            for i in range(49):
                x=r(.102,.19)
                loft(H,(52,49,43),[(s*x*.413,2.632,.607,0),(s*x,2.522,.663,.024),(s*(x+.041),2.296,.734,.017),(s*(x+.117),r(1.564,2.117),.821,0)],6,3,'hair')
            for i in range(9):
                x=s*(.021+.029*i)
                loft([C,S,P],(71,61,49),[(x,1.981,.34,0),(x,1.643,.314,.024),(x*1.069,1.248,.211,.026),(x*1.242,r(.561,1.058),.317,0)],8,3,'hair')
    return light
