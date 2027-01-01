"""Haunted portrait workshop. Coordinates in metres. All additions in Revenant bind space."""
import numpy as np
from math import sin,cos,pi
A=np.array
ice=[.24,.71,1];fire=[1,.32,.047];pearl=[.79,.88,1]
roster={
'ForestSorcerer':('Shroud',(.68,.81,.72),[.59,.064,1]),
'LanternImp':('Griever',(.537,.533,.54),fire),
'RuinSkulker':('Griever',(.654,.611,.679),[1,.73,.27]),
'AntleredForestHorror':('Hart',(.973,1.04,.92),pearl),
'AntleredLord':('Hart',(1.352,1.288,1.213),ice),
'AntleredHorror':('Hart',(1.17,1.131,1.063),pearl),
'MossboundElkHorror':('Hart',(1.29,1.441,1.259),ice),
'SpinebackCorpseCrawler':('Griever',(.897,.712,1.11),pearl),
'ChainedPaleGhoul':('Griever',(.988,.869,.981),[1,.54,.29]),
'GraveyardRevenant':('Griever',(.854,.82,.87),pearl),
'HoodedScytheRevenant':('Griever',(.865,.986,.901),[1,.56,.33]),
'CorruptedKnight':('Blackthorn',(.859,.902,.814),[.732,.026,1]),
'LanternWarden':('Blackthorn',(.85,.83,.772),fire),
'MarchingAxeman':('Blackthorn',(.982,.885,.873),ice),
'VeiledRuinWraith':('Shroud',(.783,.953,.883),pearl),
'WingedGargoyle':('Vesper',(1.043,.823,.989),[1,.56,.13]),
'VesperFlight':('Vesper',(1.211,.701,.889),ice)}
def finish(role,kin,parts,bones,bone,loft,stripe,spur,r,scale):
    names=list(bones)
    C='chest';P='hips';H='head';J='jaw';S='spine';K='neck'
    iron=(89,86,98);gold=(185,137,82);dark=(32,27,35);leather=(93,67,58)
    pearl=(186,171,148);glow=(238,237,255)
    def ring(b,c,x,y,z,rx,rz,w,m='steel'):
        loft(b,c,[(x+rx*cos(t),y,z+rz*sin(t),w) for t in np.linspace(0,2*pi,33)],8,1,m,0)
    def tube(b,c,x,z,y1,y2,w,m='steel'):
        loft(b,c,[(x,y1,z,0),(x,y1+.01,z,w),(x,y2-.01,z,w),(x,y2,z,0)],13,2,m,0)
    def strip(filt):
        for m in list(parts):
            parts[m]=[(d,f) for d,f in parts[m] if not filt(m,names[d[4][0,0]],d[0])]
    def color(m,tint):
        for d,_ in parts.get(m,[]):d[3][:]=np.clip(d[3]*tint,0,1)
    def tail(c,spiky):
        prev=P
        for i in range(5):
            xyz=lambda u:(.681*sin(2.5*u)-.201*u,.995-.451*sin(3.84*u),-.064-1.689*u)
            b=bone('tail_'+str(i),prev,*xyz(i/5))
            pts=[]
            for t in [-.14,.11,.46,.86,1.14]:
                u=(i+t)/5
                pts.append((*xyz(u),.105*(1.07-u)))
            loft([prev,b,b],c,pts,14,4)
            if spiky:spur(b,xyz((i+.46)/5),(.041,.17,-.104),.045,iron)
            prev=b
    def cape(c,short=False):
        for i in range(50):
            u=i/49*2-1
            x=.599*u
            y=r(.097,.407)+(.563 if short else 0)+.139*abs(u)
            z=-.27-.192*cos(u*1.61)+.056*sin(u*42)
            loft([C,C,S,P,P],c,[(x*.34,2.335,.196,0),(x,2.216,.016,.092),(x*.976,1.864,z*.64,.063),(x*1.047,1.404,z,.062),(x*1.222,y+.242,z-.181,.089),(x*1.372+.163,y,z-.33,0)],8,3,'hair')
    if role in ('LanternImp','RuinSkulker'):
        imp=role=='LanternImp'
        skin=(104,77,68) if imp else (81,79,96)
        strip(lambda m,b,v: m in ('hair','steel') or b in (H,J) and m not in ('wet','bone') or b==C and m=='wet')
        color('hide',[.68,.531,.481] if imp else [.486,.547,.94])
        color('bone',[.49,.47,.53])
        loft(H,skin,[(0,2.199,.707,0),(0,2.232,.778,.147,.164),(0,2.326,.737,.194,.227),(0,2.473,.64,.202,.24),(0,2.582,.57,.151,.186),(0,2.658,.514,0)],28,5)
        loft(J,skin,[(0,1.954,.81,0),(0,2.017,.803,.116,.132),(0,2.128,.729,.129,.105),(0,2.32,.666,0)],21,4)
        for s in [-1,1]:
            stripe(H,dark,(.039*s,2.359,.973),(.183*s,2.451,.822),.069,.853,'wet')
            stripe(H,glow,(.053*s,2.368,.998),(.16*s,2.429,.901),.034,.895,'glow',20)
            stripe(H,skin,(.001*s,2.384,.997),(.24*s,2.563,.641),.068,.817)
            stripe(H,dark,(.01*s,2.279,.974),(.062*s,2.312,.969),.028,.471,'wet')
            for i in range(6):
                stripe(H,skin,(.052*s,2.301+i*.018,.962),(.201*s,2.346+i*.024,.746),.016,.697)
            ear=.498 if imp else .352
            loft(H,skin,[(.105*s,2.414,.655,0),(.217*s,2.416,.632,.091,.07),(.303*s,2.508,.551,.065,.045),(ear*s,2.736,.314,0)],16,4)
            stripe(H,(139,77,69),(.168*s,2.421,.723),((ear-.029)*s,2.693,.353),.045,.633)
            for i in range(18 if imp else 7):
                t=r(.031,.26)
                spur(H,(s*r(.01,.17),2.55-t*.47,.642),(.069*s,r(.151,.399) if imp else .191,-r(.226,.363)),r(.019,.051),leather if imp else iron,9)
            for i in range(7):
                spur(C,(s*.046,2.22-.107*i,-.002),(.071*s,r(.09,.244),-.292),.056,skin)
            stripe(C,skin,(0,1.907,.314),(.428*s,2.229,.187),.142,.778)
        tail(skin,imp)
    elif role=='ForestSorcerer':
        purple=(73,43,103);robe=(55,34,77);skin=(178,135,116);gem=(175,76,254)
        strip(lambda m,b,v:b in (H,J) or b.startswith('digit') or m=='bone' and b.startswith('f'))
        color('hair',[1.41,.65,2.23])
        cape(robe)
        loft(H,skin,[(0,2.127,.767,0),(0,2.156,.762,.096,.124),(0,2.246,.74,.148,.146),(0,2.345,.692,.169,.209),(0,2.452,.674,.172,.211),(0,2.561,.657,.143,.178),(0,2.622,.635,0)],35,5)
        loft(H,skin,[(0,2.478,.842,0),(0,2.373,.893,.027), (0,2.319,.93,.036),(0,2.293,.884,.034),(0,2.289,.865,0)],16)
        ring(H,gold,0,2.505,.673,.183,.202,.019)
        for s,l in [(-1,'l'),(1,'r')]:
            a='f'+l+'_upper';b='f'+l+'_lower';f='f'+l+'_foot'
            stripe(H,dark,(.021*s,2.375,.909),(.142*s,2.421,.825),.033,.559,'wet')
            stripe(H,gem,(.038*s,2.384,.917),(.113*s,2.408,.864),.012,.66,'glow')
            stripe(H,dark,(.017*s,2.407,.911),(.161*s,2.446,.809),.024,.61,'hair')
            for i in range(36):
                x=r(.002,.141)
                loft(H,(52+i%9*5,43+i%8*4,54+i%7*5),[(x*s,2.337-.064*cos(12*x),.885-.51*x,0),(x*s,2.21,.903-.32*x,.022),(x*.92*s,2.143,.891-.33*x,.017),(x*.57*s,r(1.912,2.085),.851-.313*x,0)],7,3,'hair')
                spur(H,(x*.91*s,2.547,.689),(.168*s,-r(.263,.563),-.174),.049,dark,7,'hair')
            for i in range(4):
                x=(i+.45)*.043
                spur(H,(s*x,2.467,.874-x*.59),(s*x*.41,.227-.039*i,-.024),.022,gold,9,'steel')
                stripe(C,gold,(.002*s,1.81-.108*i,.569),(.396*s,2.184-.108*i,.382),.025,.742,'steel')
            loft([a,a,b,b],purple,[(.274*s,2.222,.138,0),(.483*s,2.187,.167,.221),(.788*s,1.784,.053,.162),(.914*s,1.299,.259,.172),(.968*s,1.051,.329,.132),(.978*s,1.023,.334,0)],22,4,'hair',.072)
            for i in range(3):
                ring(b,gold,.953*s,1.097+.049*i,.323-.022*i,.152,.143,.013)
                stripe(a,iron,((.181+i*.061)*s,2.403-i*.096,.158),((.691+i*.062)*s,2.165-i*.087,.119),.174,1.46,'steel',16)
                spur(a,((.376+.061*i)*s,2.271,.133),(.104*s,.415-.057*i,-.182),.061,gold,11,'steel')
            for i in range(5):
                x=s*(.966+(i-2)*.038)
                loft('digit_'+l+str(i),skin,[(x,1.071,.341,0),(x,.996,.388,.029),(x,.921,.445,.021),(x-s*.061,.93,.512,.018),(x-.094*s,.976,.52,0)],10,3)
        tube('fl_foot',leather,-.968,.452,.036,2.64,.04,'hide')
        for i in range(9):ring('fl_foot',gold,-.968,.88+.249*i,.452,.057,.057,.018)
        for i in range(5):
            u=2*pi*i/5
            loft('fl_foot',gold,[(-.968,2.416,.452,0),(-.968+.074*sin(u),2.628,.452+.074*cos(u),.042),(-.968+.178*sin(u),2.838,.452+.178*cos(u),.034),(-.968+.062*sin(u),3.096,.452+.062*cos(u),0)],11,4,'steel')
        for b,x,y,z,w in [('fl_foot',-.968,2.827,.452,.137),('fr_foot',.963,1.006,.58,.109),(C,0,1.866,.575,.079),(H,0,2.509,.899,.027)]:
            stripe(b,gem,(x,y-w*1.59,z),(x,y+w*1.59,z),w,1,'glow',9)
            for i in range(8):
                t=i*pi*.25
                spur(b,(x+w*sin(t),y,z+w*cos(t)),(.027,w*r(1,2.2),-.031),w*.112,gem,7,'glow')

    else:
        costume(role,kin,parts,bones,bone,loft,stripe,spur,r,ring,tube,strip,color,tail,cape)
    def reshape(v):
        x,y,z=v.T
        if role in ('LanternImp','RuinSkulker','SpinebackCorpseCrawler','ChainedPaleGhoul'):
            k={'LanternImp':.55,'RuinSkulker':.86,'SpinebackCorpseCrawler':1.22,'ChainedPaleGhoul':1.05}[role]
            t=np.clip((y-1.12)/1.19,0,1)
            z+=.286*t*k
            y-=k*(.41*t+.163*np.clip(z,0,1)*t+.42*np.clip((abs(x)-.491)*2,0,1)*np.clip(1.71-y,0,1)*np.clip(y/.594,0,1))
        if kin in ('Blackthorn','Shroud'):
            z-=.323*np.clip((y-1.962)*2,0,1)*np.clip(1.62-1.63*abs(x),0,1)
        return v*scale
    for m in list(parts):
        if not parts[m]: del parts[m];continue
        for d,f in parts[m]:
            d[0]=reshape(d[0])
            d[1]/=scale
            d[1]/=np.linalg.norm(d[1],axis=1,keepdims=True)
    for n,(par,p) in bones.items():bones[n]=(par,reshape(p[None,:])[0])


def costume(role,kin,parts,bones,bone,loft,stripe,spur,r,ring,tube,strip,color,tail,cape):
    C='chest';P='hips';H='head';J='jaw';S='spine';K='neck'
    iron=(89,86,98);gold=(185,137,82);dark=(32,27,35);leather=(93,67,58)
    ivory=(186,171,148);glow=(238,237,255);moss=(83,92,52)
    left='fl_foot';right='fr_foot'
    sides=[(-1,'l'),(1,'r')]
    def cowl(c,veil):
        for i in range(60):
            a=i/59*pi
            x=.241*cos(a);u=sin(a)
            z=.782+.162*u
            y=2.152+.551*u**.61
            loft(H,c,[(x*.87,y-.056,.302,0),(x*1.03,y+.028,.618,.049),(x,y,z,.039),(x*.93,y-.067,z-.083,0)],8,4,'hair')
            if i%3==0:stripe(H,(114,103,96),(x,y,z-.02),(x*1.19,y+.014,.53),.016,.753,'hair')
        for s,l in sides:
            for i in range(27):
                y=r(2.27,2.462);z=r(.513,.834);x=s*r(.204,.262)
                loft(H,c,[(x*.89,y+.163,z-.037,0),(x,y,z,.041),(x*1.16,y-.226,z+.017,.036),(x*1.45,y-.366,z-.069,.029),(x*r(1.14,2.91),r(.926,1.33) if veil else r(1.426,1.869),z-.366,0)],7,3,'hair')
    if kin=='Hart':
        mossy=role=='MossboundElkHorror'
        lord=role=='AntleredLord'
        thin=role=='AntleredForestHorror'
        if thin:strip(lambda m,b,v:m=='hair' and b in (H,C,P,K) and np.ptp(v[:,1])<.38)
        if lord:color('hide',[1.216,1.139,1.09])
        if mossy:color('hide',[1.08,1.27,1.11])
        for s,l in sides:
            a='f'+l+'_upper';b='f'+l+'_lower';ft='b'+l+'_foot'
            # Hollow cloven hooves and fluted fetlocks.
            for i in [-1,1]:
                x=s*.448+i*.069
                loft(ft,(61,49,42),[(x,.002,.156,0),(x,.023,.152,.067,.171),(x,.104,.123,.073,.155),(x,.167,.027,.046,.076),(x,.19,-.03,0)],15,3,'bone')
            if mossy or lord:
                for i in range(4):
                    x=.236+.162*i;y=2.659+.073*i;z=.616-.082*i
                    loft(H,ivory,[(s*x,y-.071,z,0),(s*x,y,z,.029),(s*(x+.141),y+.159,z-.027,.018),(s*(x+.206),y+.357,z+.111,0)],10,4,'bone')
                    if mossy:
                        for j in range(7):
                            u=x+r(-.051,.042)
                            loft(H,moss,[(s*u,y+.034,z,0),(s*u,y-.022,z,.016),(s*(u+.011),y-.087,z+.018,.011),(s*(u+.036),y-r(.154,.384),z+.037,0)],7,2,'hair')
                        t=y-r(.153,.299)
                        tube(H,leather,s*x,z+.016,t,y,.006,'hide')
                        stripe(H,ivory,(s*(x-.039),t-.069,z+.028),(s*(x+.041),t+.061,z+.013),.014,.941,'bone')
                        for j in [-1,1]:stripe(H,ivory,(s*(x+j*.034),t+.052*j-.021,z+.017),(s*(x+j*.034),t+.052*j+.023,z+.017),.022,1,'bone')
            if thin or mossy:
                for i in range(7):
                    x=.361+.029*i;y=2.264-.012*i;z=.107+.018*i
                    tip=(s*(x+.304),y+r(.223,.479),z-.345)
                    loft(a,leather,[(s*x,y-.11,z,0),(s*x,y,z,.036),(s*(x+.174),y+.176,z-.169,.019),(*tip,0)],9,3,'bone')
                    spur(a,(s*(x+.137),y+.147,z-.148),(.247*s,.046,-.142),.016,leather)
                for i in range(10):
                    loft(b,leather,[(s*.783,1.807,.072,0),(s*r(.778,.893),1.619,.159,.021),(s*r(.873,.966),1.361,.254,.019),(s*.984,1.083,.374,0)],7,3,'hide')
            if not thin:
                for i in range(86 if lord else 47):
                    x=r(.14,.484);y=2.258-.159*x;z=r(.109,.294)
                    loft(C,(r(42,76),46,43),[(s*x,y+.038,z,0),(s*x,y,z,.037),(s*x*1.09,y-.144,z+.083,.029),(s*x*1.179,y-r(.299,.621),z+.122,0)],7,3,'hair')
            stripe(H,glow,(s*.052,2.389,.909),(s*.116,2.429,.871),.024 if mossy else .014,1,'glow')
    elif kin=='Griever':
        crawler=role=='SpinebackCorpseCrawler'
        chained=role=='ChainedPaleGhoul'
        reaper=role=='HoodedScytheRevenant'
        if not chained:strip(lambda m,b,v:m=='steel')
        if crawler or chained:strip(lambda m,b,v:m=='hair' and b in (P,H))
        if not chained:color('hide',[.687,.64,.72] if crawler else [.755,.748,.716])
        else:color('hide',[1.621,1.421,1.647])
        if crawler or chained:
            for i in range(11):
                y=1.312+.087*i
                spur(C if i>=4 else S,(0,y,.021),(r(-.058,.058),.211,-.237-.216*i/10),.059,ivory if crawler else leather)
            for s,l in sides:
                for i in range(5):
                    x=.22+.052*i
                    spur(C,(s*x,2.147,.132),(s*.134,.218,-.398),.057,ivory)
                if crawler:
                    a=bone('aux_'+l,C,s*.257,1.838,.125)
                    loft(a,(92,79,79),[(s*.161,1.898,.17,0),(s*.341,1.791,.14,.097),(s*.692,1.456,-.485,.073),(s*.716,.627,-.449,.051),(s*.81,.019,-.228,.063),(s*.852,.006,-.121,0)],17,4)
                    for i in range(4):spur(a,(s*(.748+.031*i),.046,-.26),(s*.045,-.039,.326-.024*i),.029,ivory)
                else:
                    # Alternating links seat against the neck, then trail down each arm.
                    for i in range(24):
                        t=i/23
                        x=s*(.036+.723*t);y=2.092+.204*sin(pi*t)-.35*t*t;z=.471-.378*t
                        loft(C if t<.45 else 'f'+l+'_upper',iron,[(x+.047*cos(u),y+.027*sin(u)*(.251 if i%2 else 1),z+.028*sin(u)*(1 if i%2 else .22),.009) for u in np.linspace(0,2*pi,15)],7,1,'steel',0)
                    stripe('f'+l+'_upper',(165,126,131),(.296*s,2.264,.196),(.778*s,1.738,.077),.178,.938)
        if reaper:
            cowl((111,93,71),False)
            tube(left,leather,-.976,.437,.571,1.747,.049,'hide')
            for i in range(6):ring(left,iron,-.976,.623+i*.214,.437,.058,.058,.017)
            loft(left,(163,153,137),[(-.923,.713,.437,0),(-1.024,.687,.437,.021,.088),(-1.309,.521,.437,.022,.102),(-1.442,.294,.437,.018,.074),(-1.457,.087,.437,.012,.042),(-1.411,.008,.439,0)],13,5,'steel')
            for i in range(13):
                u=i/12
                spur(left,(-1.025-.413*sin(u*1.46),.674-.574*u*u,.449),(-.064,.051,.008),.019,iron,8,'steel')
        if role=='GraveyardRevenant':
            for s,l in sides:
                for i in range(32):
                    x=s*r(.042,.233)
                    loft(P,(67,65,58),[(x,1.254,.057,0),(x,1.164,.191,.029),(x*1.31,.979,.269,.022),(x*1.44,r(.517,.9),.33,0)],7,3,'hair')
                for i in range(7):spur('f'+l+'_upper',(s*.407,2.195,r(.01,.239)),(.337*s,.124,-.189),.033,leather)
    else:
        court(role,kin,parts,bones,bone,loft,stripe,spur,r,ring,tube,strip,color,tail,cape,cowl)


def court(role,kin,parts,bones,bone,loft,stripe,spur,r,ring,tube,strip,color,tail,cape,cowl):
    C='chest';P='hips';H='head';J='jaw';S='spine';K='neck'
    iron=(89,86,98);gold=(185,137,82);dark=(32,27,35);leather=(93,67,58)
    ivory=(186,171,148);glow=(238,237,255)
    left='fl_foot';right='fr_foot'
    if kin=='Blackthorn':
        warden=role=='LanternWarden';knight=role=='CorruptedKnight'
        cloth=(55,29,72) if knight else (49,42,41) if warden else (40,46,61)
        strip(lambda m,b,v:b==left and (np.ptp(v[:,1])>.394 or np.ptp(v[:,0])>.29) or b.startswith('digit'))
        color('steel',[.856,.713,1.11] if knight else [.81,.854,1.09])
        color('hair',[.842,.734,1.87] if knight else [.421,.72,1.496])
        cape(cloth,not knight)
        for s,l in [(-1,'l'),(1,'r')]:
            a='f'+l+'_upper';b='f'+l+'_lower';w='f'+l+'_foot'
            for i in range(5):
                x=(.964+.041*(i-2))*s
                loft('digit_'+l+str(i),iron,[(x,1.044,.309,0),(x,1.007,.402,.032),(x,.953,.484,.03),(x-.046*s,.928,.508,.031),(x-.096*s,.973,.47,0)],10,3,'steel')
                stripe(w,gold,(x,.931,.509),(x,.962,.52),.013,.688,'steel')
            for i in range(4):
                y=1.131+.129*i;x=s*(.952-.036*i);z=.299-.049*i
                loft(b,iron,[(x,y-.056,z,0),(x,y,z,.114),(x-s*.031,y+.119,z-.043,.131),(x-s*.04,y+.158,z-.053,0)],18,3,'steel',.009)
                ring(b,gold if knight else iron,x,z=z,y=y,rx=.124,rz=.121,w=.009)
            for i in range(4):
                x=.257+.094*i
                loft(a,cloth,[(s*x,2.33,.081,0),(s*x,2.344,.248,.048),(s*x,2.223,.346,.049),(s*x,2.11,.372,0)],9,3,'hair')
            if knight:
                for i in range(38):
                    x=r(.033,.116);y=r(2.811,2.956)
                    loft(H,(79,48,85),[(s*.02,2.594,.604,0),(s*x,2.782,.588,.029),(s*x,y,.341,.031),(s*x,y-.115,.06,.018),(s*x,r(2.347,2.739),-.266,0)],7,3,'hair')
                for i in range(5):
                    stripe(C,(186,107,255),(s*.135,1.843+.046*i,.552),(s*.316,1.967+.051*i,.431),.008,.73,'glow')
            else:
                spur(H,(s*.205,2.403,.563),(.294*s,.272,-.179),.082,iron)
                for i in range(4):spur(a,(s*(.42+.068*i),2.279-.044*i,.126),(.231*s,.295-.032*i,-.069),.069,iron,12,'steel')
        if warden:
            tube(left,leather,-.969,.435,.014,2.537,.038,'hide')
            for i in range(8):ring(left,gold,-.969,.177+.311*i,.435,.051,.051,.016)
            loft(left,(139,139,152),[(-.969,2.369,.435,0),(-.969,2.552,.435,.067,.03),(-.969,2.684,.435,.092,.031),(-.969,3.039,.435,0)],8,4,'steel',0)
            x=.969;z=.443
            for i in range(2):
                y=.368+i*.349
                tube(right,iron,x,z,y-.037,y+.033,.208)
                ring(right,gold,x,y,z,.208,.208,.014)
            for i in range(6):
                u=i*pi/3
                tube(right,iron,x+.187*sin(u),z+.187*cos(u),.37,.731,.019)
            loft(right,gold,[(x+.132*cos(u),.727+.281*sin(u),z,.013) for u in np.linspace(-.22,pi+.22,22)],8,2,'steel')
            stripe(right,(255,171,48),(x,.321,z),(x,.766,z),.153,1,'glow')
        elif knight:
            tube(left,leather,-.971,.437,.757,1.491,.052,'hide')
            for i in range(12):ring(left,gold,-.971,.772+.061*i,.437,.058,.058,.009)
            for s in [-1,1]:
                spur(left,(-.971,1.423,.437),(.358*s,.164,-.013),.061,gold,11,'steel')
                stripe(left,(188,83,222),(-.971+.039*s,1.463,.468),(-.971+.009*s,2.899,.461),.014,.656,'glow')
            loft(left,(168,157,183),[(-.971,1.342,.437,0),(-.971,1.513,.437,.137,.028),(-.971,1.724,.437,.082,.027),(-.971,2.759,.437,.064,.021),(-.971,3.068,.437,0)],8,4,'steel',0)
        else:
            tube(left,leather,-.971,.437,.102,1.669,.049,'hide')
            for i in range(5):ring(left,iron,-.971,.227+.321*i,.437,.061,.061,.021)
            for s in [-1,1]:
                for i in range(3):
                    c=[iron,(132,128,131),(173,166,153)][i]
                    x=-.971+s*.02*i
                    loft(left,c,[(-.971,1.536,.437,0),(x+.162*s,1.552,.437,.039,.116),(x+.336*s,1.563,.437,.031,.212),(x+.409*s,1.538,.437,.024,.33),(x+.459*s,1.533,.437,.011,.333)],12,4,'steel',.013)
                spur(left,(-.971,1.598,.437),(.044*s,.314,0),.063,iron,11,'steel')
    elif kin=='Shroud':
        strip(lambda m,b,v:b.startswith(('bl_','br_')) or b.startswith('digit') and m=='bone')
        color('hair',[.756,.813,1.111])
        cowl((44,43,52),True)
        cape((46,44,54))
        for s,l in [(-1,'l'),(1,'r')]:
            a='f'+l+'_upper';b='f'+l+'_lower'
            for i in range(21):
                x=s*r(.031,.462);z=r(-.237,.264)
                loft(P,(47,42,57),[(x*.71,1.086,z,0),(x,.672,z,.078),(x*1.09,.361,z-.024,.055),(x*1.41,r(.032,.237),z-.266,.036),(x*1.79,.011,z-.535,0)],9,3,'hair')
            for i in range(14):
                x=s*r(.373,.574);y=r(2.122,2.3);z=r(.081,.273)
                loft([a,a,b,b],(52,47,57),[(x,y,z,0),(x+s*.216,y-.276,z-.084,.086),(x+s*.397,1.663,z-.116,.071),(x+s*.494,1.261,z-.166,.061),(x+s*.682,r(.709,1.105),z-.693,0)],8,3,'hair')
            for i in range(11):
                x=.061+.009*i
                stripe(H,(83,71,72),(s*x,2.386,.898-i*.004),(s*(x+.021),2.237,.899-i*.006),.007,.61,'wet')
    else:
        flight=role=='VesperFlight'
        skin=(72,67,72) if flight else (102,91,78)
        color('hide',[.862,.953,1.101] if flight else [1.182,1.049,.943])
        tail(skin,not flight)
        for s,l in [(-1,'l'),(1,'r')]:
            wing='wing_'+l
            for i in range(7):
                t=i/7
                x=.273+.77*t;y=2.148+.821*t;z=.061-.484*t
                spur(wing,(x*s,y,z),(.044*s,.162-.071*t,-.063),.047,leather)
            for i in range(6):
                stripe(C,skin,(.037*s,1.76+.047*i,.403),(.396*s,2.086+.026*i,.218),.063,.827)
            for i in range(39 if flight else 15):
                x=r(.117,.349);y=r(2.123,2.329)
                spur(C,(s*x,y,.112),(.156*s,.216,-.346),r(.027,.059),skin,7,'hair')
            for i in range(6):
                spur(H,(s*.146,2.376+i*.027,.693),(.214*s,.103,-.194),.044,skin)
            stripe(H,glow,(s*.049,2.381,.906),(s*.121,2.434,.863),.017,.772,'glow')
            stripe(H,skin,(s*.022,2.428,.916),(s*.219,2.507,.679),.047,.97)
            if not flight:
                spur(H,(s*.151,2.513,.636),(.346*s,.246,-.283),.084,iron)
                for i in range(5):spur('f'+l+'_lower',(s*(.814+.023*i),1.671-.108*i,.116+.023*i),(.161*s,.141,-.172),.042,leather)

