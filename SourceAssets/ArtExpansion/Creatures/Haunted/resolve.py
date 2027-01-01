"""Fourth pass, built only in memory over generated Haunt II and III bind meshes."""
from math import sin,cos,pi
import numpy as np
A=np.array
def polish(role,kin,parts,bones,loft,stripe,spur,r,scale):
    names=list(bones)
    def stream():
        for m in parts:
            for d,f in parts[m]:yield m,names[d[4][0,0]],d
    def remove(test):
        for m in list(parts):
            parts[m]=[(d,f) for d,f in parts[m] if not test(m,names[d[4][0,0]],d[0])]
            if not parts[m]:del parts[m]
    old=set()
    for m,b,d in stream():
        old.add(id(d));d[0]/=scale
    H='head';J='jaw';C='chest';P='hips';K='neck'
    bat=kin=='Vesper';hart=kin=='Hart';knight=kin=='Blackthorn'
    imp=role in ('LanternImp','RuinSkulker')
    dead=kin=='Griever' and not imp
    reaper=role=='HoodedScytheRevenant';ghoul=role=='ChainedPaleGhoul'
    crawler=role=='SpinebackCorpseCrawler';grave=role=='GraveyardRevenant'
    wizard=role=='ForestSorcerer';wraith=role=='VeiledRuinWraith'
    wood=(89,62,47);iron=(98,91,93);gilt=(163,124,78);bone=(165,144,116)
    skin=(133,94,89) if ghoul else (79,65,56) if grave or reaper else (69,54,49) if hart else (74,65,74)
    tendon=(109,68,61) if ghoul else (91,77,65)
    ink=(35,25,26);sides=[(-1,'l'),(1,'r')]
    pos=lambda b:bones[b][1]/scale
    head=pos(H)
    # Darken creases and weather exposed edges with coarse, medium and fine irregularity.
    for m,b,d in stream():
        if m=='glow':continue
        x,y,z=d[0].T
        nx,ny,nz=d[1].T
        stain=np.sin(31*x-43*y+5*np.cos(17*z))*np.sin(28*z+27*x)
        pore=np.sin(157*y+62*z+7*np.cos(36*x))
        ridge=np.sin(49*y+71*z+5*np.sin(31*x))
        light=np.clip(.918+.123*stain+.067*pore+.069*ridge+.125*ny,.52,1.22)
        d[3][:]=np.clip(d[3]*light[:,None],0,1)
        if m in ('bone','hair','hide'):
            d[0]+=d[1]*(.0022*ridge+.0014*pore)[:,None]
        if m=='bone' and b.startswith(('b','f')):d[3]*=.516
        if b==H and m in ('hide','bone') and (hart or dead):
            stain=np.clip(.851+.162*np.sin(63*y+18*z)*np.cos(44*x)+.128*pore,.465,1)
            d[3][:,1:]*=stain[:,None]
    if not knight and not wizard:
        # Remove cylindrical neck cords, straight hand rakes and repeated shoulder spikes.
        remove(lambda m,b,v:b.startswith('digit_') or b==K and m=='hide' and np.ptp(v[:,0])<.34 or
           (dead or imp) and m=='bone' and b.startswith(('fl_','fr_')) or
           dead and b in (K,C) and m=='bone' and v[:,1].max()>pos(K)[1]+.077 and np.ptp(v[:,0])<.212 or
           ghoul and m=='steel' and b in (C,'fl_upper','fr_upper'))
        for s,l in sides:
            a='f'+l+'_upper';b='f'+l+'_lower';w='f'+l+'_foot'
            elbow=pos(b);palm=pos(w);shoulder=pos(a);across=pos('digit_'+l+'2')
            if not wraith:
                # Sternocleidomastoid, rear deltoid and collar attachment.
                for j in range(6):
                    f=j/5
                    loft([a,C,K,H],skin if j%3 else tendon,[(*(shoulder+[.103*s,-.107,.029]),0),(*(shoulder+[.011*s,.031,.063*f]),.05-.019*f),(*(pos(K)+[s*(.138+.071*f),.076*f,.011]),.061-.034*f),(*(head+[s*.116,-.081+.055*f,-.094]),.038),(*(head+[s*.063,-.042,-.027]),0)],10,3)
                # Braided tendons and extensor sheaths wrap around the elbow.
                for k in range(7):
                    u=k*.828
                    off=A([s*cos(u),.19*sin(2*u),sin(u)])
                    loft([a,a,b,b,w],skin if k%3 else tendon,[(*(shoulder+off*.072),0),(*(shoulder*.81+elbow*.19+off*.126),.04),(*(shoulder*.31+elbow*.69+off*.08),.025),(*(elbow+off*.077),.017),(*(elbow*.66+palm*.34+off*.088),.024),(*(elbow*.27+palm*.73+off*.061),.012),(*(palm+off*.045),0)],7,3)
                if ghoul or imp or bat:
                    stripe(a,skin,shoulder+[-s*.088,.098,-.067],elbow+[s*.01,-.041,.015],.152 if ghoul else .131,.829,'hide',17)
                    stripe(b,skin,elbow-[s*.008,-.083,.051],palm+[0,-.025,.022],.108,.862,'hide',15)
            # Arched metacarpals with an opposed thumb and staggered finger pads.
            grip=reaper and s<0
            loft(w,skin,[(*(palm+[0,.107,-.039]),0),(*palm,.081,.058),(*(across+[0,-.022,.014]),.115,.068),(*(across+[0,-.073,.039]),.079,.049),(*(across+[0,-.091,.037]),0)],15,4)
            for i in range(5):
                bn='digit_'+l+str(i)
                start=pos(bn);u=i-2;thumb=i==0
                if thumb:start=across+[-s*.094,.052,.017]
                else:start=across+[s*(u-.23)*.053,-.009*u*u,.007*cos(i)]
                bones[bn]=(w,start*scale)
                L=(.175 if thumb else [.21,.252,.277,.241,.178][i])*(1.12 if hart else .887 if wraith else 1)
                spread=s*(-.122 if thumb else (u-.38)*.041)
                if grip:
                    mid=start+[spread*.43,-.053,.083];end=start+[.071*s,-.018,.153]
                    tip=end+[.043*s,.087,-.036]
                else:
                    mid=start+[spread*.86,-.478*L,.044+.036*sin(i)]
                    end=start+[spread,-.872*L,.113+.021*cos(i)]
                    tip=end+[-s*.031,L*.028-.041,.054]
                knuckle=mid+[s*.011,-.016,.023]
                loft(bn,skin,[(*(start+[0,.054,-.032]),0),(*start,.035),(*(start*.57+mid*.43),.024),(*mid,.029),(*knuckle,.027),(*(knuckle*.43+end*.57),.019),(*end,.023),(*tip,0)],10,3)
                stripe(w,tendon,palm+[.027*u*s,.077,.024],start+[0,-.03,.038],.013,.79,'hide',7)
                if grip:continue
                vec=A([-.059*s,-.118,.136]) if not thumb else A([s*.082,-.077,.141])
                vec*=r(.66,1.096) if not wraith else .702
                loft(bn,(122,98,73) if dead or hart else (82,72,67),[(*(end-[0,0,.022]),0),(*end,.025),(*tip,.018),(*(end+vec*.74+[0,.029,.043]),.011),(*(end+vec),0)],9,3,'bone')
    if dead:
        # Shape the upper lip, temple sutures, scalp and detached lower cheek.
        for m,b,d in stream():
            if b not in (H,J) or m=='hair':continue
            x,y,z=(d[0]-head).T
            if b==J:
                d[0][:,0]+=np.clip(-y-.094,0,.22)*(.082 if not ghoul else -.046)
                d[0][:,1]-=np.clip(-y-.071,0,.24)*(.222 if reaper else .111)
            if b==H and m=='hide':
                d[0][:,0]*=.934 if reaper else 1.061 if ghoul else 1
        for s,l in sides:
            for i in range(14):
                x=r(.072,.144);z=r(.012,.149)
                loft([H,H,J],(122,84,76) if ghoul else (85,66,52),[(*(head+[s*x,.114,z-.059]),0),(*(head+[s*.142,.016,z-.01]),.012),(*(head+[s*.133,-.079,z+.011]),.01),(*(head+[s*.107,-.171,z+.009]),.007),(*(head+[s*.079,-.274,z+.061]),0)],7,3,'hide')
            for i in range(9):
                p=head+[s*(.056+i*.007),.047,.173-i*.006]
                stripe(H,(81,48,48) if ghoul else (79,62,49),p+[.011*s,-.106,.002],p+[.069*s,-.062,-.097],.006,.721,'wet',6)
            if grave:
                for i in range(62):
                    a=r(.21,2.52)
                    x=s*.148*sin(a)
                    loft(H,(r(41,77),44,38),[(*(head+[x*.37,.239,.036*cos(a)]),0),(*(head+[x*.82,.183,.143*cos(a)]),.008),(*(head+[x+.035*s,.038,.175*cos(a)]),.012),(*(head+[x+.047*s,-.187,.189*cos(a)]),.007),(*(head+[x+.098*s,-r(.268,.786),.13*cos(a)]),0)],6,2,'hair')
            if reaper:
                for i in range(29):
                    a=r(.044,1.55);x=.247*cos(a);y=.332*sin(a)
                    loft(H,(101,85,62),[(*(head+[x*.68*s,y-.076,-.061]),0),(*(head+[x*s,y+.027,.104]),.021),(*(head+[s*x,y-.023,.211]),.016),(*(head+[s*(x+.066),y-r(.119,.329),.188]),0)],6,2,'hair')
            if ghoul or crawler:
                for i in range(8):
                    t=i/7
                    base=pos(C)+[s*.105,.091+t*.127,-.146+t*.171]
                    spur(C,base,[s*r(.024,.179),.221+.164*t,-r(.159,.298)],.052 if ghoul else .068,(139,112,94),11)
            if ghoul:
                for i in range(16):
                    u=i/15
                    center=pos(C)+[s*(.011+.426*u),-.133+.328*u**2,.332-.103*u]
                    a=pi/2*(i%2)+.238
                    loft(C,iron,[(*(center+[.022*cos(t)*sin(a)+.038*sin(t),.024*cos(t)+.042*u*sin(t),.024*cos(t)*cos(a)]),.008) for t in np.linspace(0,2*pi,18)],6,1,'steel')
    elif hart or imp or bat:
        feral(role,kin,stream,remove,head,pos,loft,stripe,spur,r)
    else:
        regalia(role,kin,stream,remove,head,pos,loft,stripe,spur,r)
    for m,b,d in stream():
        d[0]*=scale
        if id(d) not in old:
            d[1]/=scale
            d[1]/=np.linalg.norm(d[1],axis=1,keepdims=True)


def feral(role,kin,stream,remove,head,pos,loft,stripe,spur,r):
    H='head';J='jaw';C='chest';K='neck'
    hart=kin=='Hart';bat=kin=='Vesper'
    elk=role=='MossboundElkHorror';lord=role=='AntleredLord'
    thin=role=='AntleredForestHorror'
    imp=role=='LanternImp';flight=role=='VesperFlight'
    skin=(94,72,59) if hart else (86,64,56) if imp else (77,70,76)
    bone=(166,149,117);ink=(42,24,21);gum=(102,61,54) if hart else (92,43,44)
    Hx=.096 if lord else .072 if thin else .086
    if hart:
        # Replace white orbital rings, long straight mane clumps and the top-heavy teeth.
        remove(lambda m,b,v:b==H and m=='hide' and .092<np.ptp(v[:,0])<.179 and 2.313<v[:,1].min()<2.391 and v[:,1].max()<2.497 and v[:,2].min()>.736 or
          m=='hair' and b in (C,K) and np.ptp(v[:,1])>.264 or
          m=='hair' and b==H and v[:,1].max()<2.605 and np.ptp(v[:,1])>.31)
    else:
        remove(lambda m,b,v:m=='bone' and b==H and np.ptp(v[:,1])>.124 and v[:,1].min()>head[1]+.07 and v[:,0].max()<.13 and v[:,0].min()>-.13)
    for m,b,d in stream():
        if b not in (H,J):continue
        v=d[0];x,y,z=(v-head).T
        if m=='glow':
            ctr=v.mean(axis=0)
            v[:]=ctr+(v-ctr)*[.72,.68,.74]+[0,0,.004]
            d[3]*=[.366,.737,.82] if hart else [.862,.348,.096]
        if m=='bone' and np.ptp(y)<.151 and z.max()>.128:
            d[3]*=[.694,.625,.457]
            v[:,1]+=r(-.014,.012)
            v[:,0]+=r(-.005,.005)
        if m=='wet' and np.ptp(x)<.19 and y.mean()>-.028:
            v[:,1]=head[1]+(y-y.mean())*.76+y.mean()
        if hart:
            # Carve a sagittal rim and a narrower nasal bridge. Preserve the antler grafts.
            t=np.clip((z-.218)*5.1,0,1)
            v[:,0]*=1-.188*t
            v[:,1]-=.069*t if lord else .018*t
            if b==J:v[:,1]-=.026*(t+.36)
            if m=='hide' and y.max()<.31:
                value=np.exp(-((abs(x)-Hx)/.061)**2-((y-.05)/.047)**2)
                d[3][:]*=1-.724*value[:,None]
        else:
            t=np.clip((z-.127)*5.1,0,1)
            v[:,0]*=1-.067*t
            v[:,1]-=.031*t
            if b==J:v[:,1]-=.019*t
            if m=='hide' and b==H:
                crease=np.exp(-((abs(x)-.084)/.053)**2-((y-.022)/.044)**2)
                d[3][:]*=1-.58*crease[:,None]
    for s,l in [(-1,'l'),(1,'r')]:
        if hart:
            # Orbital crest, asymmetric nasal cleft and layered cheekbone.
            tip=1.219 if elk else 1.179 if thin else 1.106 if lord else 1.023
            drop=.175 if elk else .115 if thin or lord else .029
            stripe(H,bone,(s*.029,2.425,.892),(s*.184,2.489,.738),.027,.68,'hide')
            loft(H,(143,123,94),[(s*.025,2.35,.887,0),(s*.092,2.326,.869,.016),(s*.141,2.329,.823,.024),(s*.182,2.351,.699,.021),(s*.156,2.321,.607,0)],11,4)
            loft(H,bone,[(s*.029,2.418,.881,0),(s*.038,2.337,.922,.016),(s*.047,2.292-drop*.51,tip-.073,.011),(s*.068,2.254-drop,tip-.027,.013),(s*.079,2.23-drop,tip-.076,0)],9,4,'hide')
            stripe(H,ink,(s*.011,2.246-drop,tip+.008),(s*.03,2.313-drop*.626,tip-.043),.017,.833,'wet')
            for i in range(6):
                x=.027+.019*i
                loft(H,(88,65,45),[(s*x,2.433,.874-i*.012,0),(s*(x+.008),2.484,.876-i*.017,.003),(s*(x-.009),2.526,.854-i*.017,.002),(s*(x+.011),2.562,.796-i*.016,0)],6,2)
            for i in range(16):
                z=.728+.01*i
                loft([H,H,J,J],gum if i%3 else skin,[(s*.121,2.343,z-.064,0),(s*.119,2.24,z,.008),(s*.101,2.151,z+.021,.006),(s*.088,2.066-drop*.56,z+.047,.005),(s*.056,2.021-drop*.76,z+.111,0)],6,2,'wet')
            if elk:
                for i in range(9):
                    x=.396+.069*i
                    loft(H,(77,87,48),[(s*x,2.935,.466,0),(s*x,2.879,.472,.017),(s*(x+.042),2.701,.478,.011),(s*(x+.092),r(2.368,2.604),.527,0)],7,2,'hair')
            # Layer interlocking, tapered guard locks over the short undercoat.
            count=56 if thin else 143 if lord else 94
            for i in range(count):
                u=r(.029,2.984);v=r(.063,1)
                x=.119+.381*v;z=.152+.207*cos(u);y=2.354-.087*v+.051*sin(u)
                end=r(.206,.44)*(.73 if thin else 1.35 if lord else 1)
                col=(r(49,77),r(39,53),r(32,44))
                loft(C,col,[(s*x*.73,y-.046,z*.72,0),(s*x,y,z,.034),((x+.067)*s,y-.078,z+.059*cos(u),.027),((x+.157)*s,y-end*.611,z+.137*cos(u),.016),((x+.219)*s,y-end,z+.179*cos(u),0)],6,2,'hair',.071)
            for i in range(36 if not thin else 15):
                x=r(.111,.174);y=r(2.359,2.542)
                loft(H,(58+i%25,44,38),[(s*x*.842,y+.029,.623,0),(s*x,y,.674,.018),(s*(x+.041),y-.093,.721,.012),(s*(x+.052),y-r(.174,.549),.747,0)],6,2,'hair')
        else:
            # Rictus, nose cartilage, folded bat ears and the brow shelf.
            center=head+A([0,-.009,.013])
            def q(x,y,z):return center+[s*x,y,z]
            zz=.394 if bat else .338
            loft(H,skin,[(*q(.007,.008,.285),0),(*q(.039,.063,.296),.035),(*q(.103,.099,.216),.041),(*q(.172,.109,.066),.031),(*q(.141,.077,-.067),0)],13,4)
            loft(H,skin,[(*q(.027,-.079,.293),0),(*q(.081,-.066,.252),.024),(*q(.156,-.038,.179),.031),(*q(.181,-.019,.047),.019),(*q(.136,-.052,-.062),0)],12,4)
            stripe(H,ink,q(.009,-.109,zz),q(.047,-.057,zz-.043),.017,.773,'wet')
            stripe(H,skin,q(.006,.026,.296),q(.014,-.116,zz),.026,.9)
            for i in range(8):
                loft([H,H,J],gum,[(*q(.124,-.048,.139+.009*i),0),(*q(.14,-.131,.11+.01*i),.009),(*q(.126,-.239,.104+.011*i),.006),(*q(.082,-.306,.172+.009*i),0)],7,3,'wet')
            for i in range(6):
                u=.033*i
                stripe(H,(112,83,72),q(.041+i*.012,.046+.017*i,.269-.021*i),q(.157,.138+.013*i,.027-u*.32),.009,.811)
            loft(H,skin,[(*q(.122,.044,-.044),0),(*q(.192,.022,-.026),.045),(*q(.237,.106,-.085),.042),(*q(.299,.166,-.143),.02),(*q(.374,.221,-.211),0)],13,4)
            for i in range(26):
                u=r(.034,1.11)
                p=head+[s*r(.057,.135),.108+.084*cos(u),-.081+.09*sin(u)]
                spur(H,p,[s*r(.047,.119),r(.041,.156),-r(.127,.244)],r(.013,.032),(58+i%26,49,46),7,'hair')
            for i in range(6):
                p=pos(K)+[.071*s,-.074*i+.055,-.13-.031*i]
                spur(K,p,[.033*s,.201-.009*i,-.129-.014*i],.041,(124,102,78),9)
            if bat:
                # Hair follows the wing root instead of the moving membrane.
                for i in range(33):
                    u=r(.071,.297)
                    p=pos(C)+[u*s,r(.229,.423),r(.058,.21)]
                    spur(C,p,[s*r(.02,.124),-.201,r(.021,.166)],.029,skin,7,'hair')


def regalia(role,kin,stream,remove,head,pos,loft,stripe,spur,r):
    H='head';C='chest';S='spine';P='hips'
    wizard=role=='ForestSorcerer';wraith=role=='VeiledRuinWraith'
    knight=role=='CorruptedKnight';warden=role=='LanternWarden';axe=role=='MarchingAxeman'
    purple=(75,45,88);dark=(38,34,42);gold=(189,144,91);iron=(119,112,114);brass=(139,99,71)
    trim=gold if knight or wizard else iron
    shell=(75,61,84) if knight else (73,76,85)
    skin=(173,124,97)
    if not wraith:
        remove(lambda m,b,v:b.startswith('digit_'))
    if kin=='Blackthorn':
        remove(lambda m,b,v:m=='steel' and b==H and v[:,2].min()>.663 and v[:,1].max()<2.395 and np.ptp(v[:,0])<.16 or
           m=='steel' and b==S and v[:,1].min()<1.08 or
           m=='hair' and axe and b.startswith('f') and np.ptp(v[:,1])>.192 or
           m=='hair' and b==P and np.ptp(v[:,1])>.271)
        # Faceplate sections lie against the jaw, with a rolled perimeter and sunken breaths.
        loft(H,shell,[(0,2.056,.798,0),(0,2.103,.78,.088,.148),(0,2.174,.683,.153,.191),(0,2.257,.604,.171,.212),(0,2.308,.549,.164,.209),(0,2.361,.482,.12,.172),(0,2.384,.444,0)],42,4,'steel',.006)
        stripe(H,trim,(0,2.073,.975),(0,2.36,.673),.016,.839,'steel')
        for s,l in [(-1,'l'),(1,'r')]:
            for i in range(6):
                x=s*(.019+.018*i)
                z=.907-.061*(i/5)**2
                stripe(H,(28,24,29),(x,2.128,z+.018),(x*.946,2.255,z-.072),.009,.7,'hide')
            loft(H,trim,[(0,2.072,.943,0),(s*.073,2.103,.928,.013),(s*.144,2.164,.783,.013),(s*.184,2.243,.591,.012),(s*.199,2.293,.403,0)],10,3,'steel')
            for i in range(6):
                x=.036+.026*i
                y=2.397+.031*i
                z=.707-.044*i
                loft(H,trim,[(s*x,y-.036,z,0),(s*x,y,z,.008),(s*x*.87,y+.042,z-.009,.008),(s*x*.56,y+.126,z-.084,0)],7,3,'steel')
            a='f'+l+'_upper'
            if axe:
                for i in range(57):
                    x=r(.287,.72);y=2.332-.261*(x-.271)
                    loft(a,(r(59,108),63,53),[(s*(x-.07),y+.021,.214,0),(s*x,y,.339,.044),(s*(x+.102),y-.116,.397,.032),(s*(x+.192),y-r(.231,.478),.368,0)],6,2,'hair')
            # Rivets and an articulated girdle.
            for j in range(10):
                u=j*.156
                x=.362*sin(u);z=.099+.32*cos(u)
                loft(S,brass,[(x*s,1.162,z,0),(x*s,1.191,z,.038,.022),(x*s,1.269,z,.039,.021),(x*s,1.294,z,0)],11,3,'steel')
                stripe(S,trim,(x*s,1.202,z+.031),(x*s,1.237,z+.031),.014,.751,'steel',9)
            for i in range(3):
                for j in range(5):
                    x=.358+.066*j+.054*i;y=2.244-.081*i-.03*j
                    stripe(a,trim,(s*x,y-.021,.376),(s*x,y+.013,.377),.014,.719,'steel',9)
            for i in range(26):
                u=i/25;x=.013+.0112*i
                fall=.563+.293*u+.042*sin(u*21) if knight else .71+.234*u+.079*sin(11*u)
                color=(72,32,51) if knight else (53,45,49) if axe else (50,43,59)
                loft(P,trim if i in [1,24] else color,[(s*x,1.289,.268,0),(s*x,1.221,.391,.019,.023),(s*x*1.02,1.039,.414+.021*sin(u*14),.018,.024),(s*x*1.103,fall+.068,.421+.032*sin(u*14),.022,.026),(s*x*1.19,fall,.418+.042*sin(u*14),0)],8,3,'steel' if i in [1,24] else 'hair')
    if wizard:
        # Replace the straight beard, dark eye bands and primary nose with smaller planes.
        remove(lambda m,b,v:b==H and ((m=='hair' and v[:,1].min()<2.28 and v[:,2].max()>.43) or m=='wet' or m=='glow' or (m=='hide' and np.ptp(v[:,0])<.104 and v[:,2].max()>.54)))
        for s,l in [(-1,'l'),(1,'r')]:
            stripe(H,(44,27,31),(s*.023,2.378,.639),(s*.134,2.399,.548),.019,.668,'wet')
            stripe(H,(221,178,242),(s*.039,2.381,.643),(s*.095,2.394,.611),.009,.637,'glow')
            stripe(H,skin,(s*.018,2.397,.643),(s*.143,2.428,.533),.028,.738)
            stripe(H,(54,36,38),(s*.014,2.393,.659),(s*.16,2.431,.518),.019,.784,'hair')
            stripe(H,skin,(s*.031,2.341,.661),(s*.141,2.361,.543),.023,.773)
            stripe(H,(85,49,43),(s*.016,2.278,.696),(s*.062,2.255,.673),.009,.644,'wet')
            for i in range(44):
                x=r(.004,.132);z=.688-.391*x
                col=(r(42,71),42+i%18,46+i%16)
                loft(H,col,[(s*x,2.299+.336*x,z-.034,0),(s*x,2.237+.391*x,z+.011,.013),(s*x*.991,2.173+.497*x,z+.075,.012),(s*x*.679,r(1.968,2.116)+.561*x,z+.121,0)],6,2,'hair')
            for i in range(19):
                x=r(.006,.053)
                loft(H,(53,41,41),[(s*x,2.287,.686,0),(s*(x+.024),2.26,.714,.009),(s*(x+.049),2.248,.697,.007),(s*(x+.066),r(2.166,2.237),.681,0)],6,2,'hair')
            for i in range(17):
                u=i*pi/8
                stripe(C,gold,((.314+.066*sin(u))*s,2.151+.064*cos(u),.468),((.314+.059*sin(u+.19))*s,2.151+.059*cos(u+.19),.483),.012,1,'steel')
            for i in range(3):
                x=.024+.048*i
                loft(P,gold,[(s*x,1.383,.313,0),(s*x,1.176,.438,.012),(s*x*1.31,.693,.492,.013),(s*x*1.73,.271,.487,.009),(s*x*2,.113,.432,0)],9,4,'steel')
        loft(H,skin,[(0,2.259,.696,0),(0,2.281,.709,.037,.032),(0,2.307,.702,.031,.034),(0,2.373,.645,.021,.027),(0,2.431,.601,0)],20,4)
    if wraith:
        # Hollow the mask and soften visible repeated loops at its edge.
        for m,b,d in stream():
            if b==H and m=='hide':
                x,y,z=d[0].T
                d[3]*=np.clip(.78-.613*np.exp(-((abs(x)-.082)/.054)**2-((y-2.392)/.057)**2)+.11*np.sin(82*y+31*x),.117,1.035)[:,None]
            if b==H and m=='hair':
                x,y,z=d[0].T
                y+=.032*np.sin(31*x+7*z)
                z+=.039*np.sin(66*x+14*y)
        for s,l in [(-1,'l'),(1,'r')]:
            for i in range(45):
                x=r(.116,.209);y=r(2.423,2.624)
                loft(H,(46,45,54),[(s*x*.51,2.645,.265,0),(s*x,y,.497,.015),(s*(x+.039),2.228,.622,.012),(s*(x+.123),1.981,.539,.009),(s*(x+.21),r(1.361,1.823),.372,0)],6,3,'hair')
            for i in range(11):
                x=.102+.003*i
                loft([H,H,'jaw'],(113,84,78),[(s*x,2.366,.594,0),(s*(x+.035),2.262,.682,.009),(s*x,2.118,.712,.006),(s*x*.716,1.972,.866,0)],7,3,'wet')
        return
    # Gripping hands use the original palm pivots, with individual wrapped fingers and thumb.
    for s,l in [(-1,'l'),(1,'r')]:
        w='f'+l+'_foot';p=pos(w)
        tint=skin if wizard else iron;mat='hide' if wizard else 'steel'
        stripe(w,tint,p+[0,.071,-.025],p+[0,-.171,.103],.11,.767,mat,15)
        for i in range(5):
            digit='digit_'+l+str(i)
            x=s*(.943+.023*(i-2));y=1.041-i*.036
            if i==0:
                loft(digit,tint,[(s*.864,1.112,.294,0),(s*.875,1.042,.386,.039),(s*.88,.99,.453,.034),(s*.932,.957,.493,.024),(s*.971,.949,.503,0)],10,4,mat)
                continue
            loft(digit,tint,[(x,y+.054,.319,0),(s*1.022,y,.397,.028),(s*1.041,y-.017,.468,.028),(s*.984,y-.029,.517,.024),(s*.934,y-.018,.516,.017),(s*.898,y+.016,.482,0)],12,3,mat)
            if not wizard:
                stripe(digit,trim,(s*1.033,y-.025,.451),(s*1.039,y-.018,.492),.031,.791,'steel',9)

