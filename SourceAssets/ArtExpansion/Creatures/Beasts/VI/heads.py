"""Continuous facial sculpt with orbital cavities, folded eyelids and paired nasal passages."""
from surface import *
from math import pi,cos,sin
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
    monitor=name=='IronhideMonitor';crawler=name=='SkullCrawler'
    skull=name in ('SkullCrawler','OssuaryHound','SkullHound')
    rept=toad or monitor
    tooth=(174,151,113);dark=(26,18,19);gum=(87,37,35);wet=(55,22,29)
    cranium=(148,129,103) if skull else skin
    # width, projection, snout radius, jaw opening, eye width, angle of socket
    width,reach,snout,drop,er,theta={
      'MoorlandBull':(.216,.355,.142,.101,.024,.55),
      'ThornbackCat':(.186,.252,.109,.128,.029,.351),
      'BriarBoar':(.183,.438,.097,.079,.023,.694),
      'HornedToad':(.275,.329,.222,.023,.029,.753),
      'IronhideMonitor':(.186,.501,.118,.065,.022,.949),
      'SkullCrawler':(.207,.272,.082,.172,.021,.552),
      'OssuaryHound':(.171,.357,.081,.225,.021,.433),
      'SkullHound':(.144,.445,.067,.156,.020,.724),
      'CoalWhelp':(.158,.311,.085,.146,.023,.418),
      'AshenRidgeback':(.147,.344,.081,.063,.020,.451),
      'BrambleHound':(.174,.392,.091,.151,.022,.506)}[name]
    cx=width*(.716 if not monitor else .811)
    cy=.091 if toad else .061 if not monitor else .042
    cz=.167 if not cat else .171
    nt=snout*(.511 if boar or bull or skull else .447)
    ny=.029 if rept else -.019
    nz=reach-.046 if rept else reach+.021
    ca=cos(theta);sa=sin(theta)
    def orbit(x,y,z):
        u=(x-cx)*ca-(z-cz)*sa
        v=y-cy-u*(.314 if not toad else .23)
        w=(x-cx)*sa+(z-cz)*ca
        return u,v,w
    def bore(x,y,z):
        return ell(x,y-.252*(x-nt),z,(nt,ny,nz),(.033 if bull else .022 if skull or boar else .017,.024 if bull else .033 if skull else .011,.059))
    def emit(gridp,d,b):
        v,n,f=nets(gridp,d)
        X,y,z=v.T;x=abs(X)
        tint=.847+.117*np.sin(44*x+31*z)*np.cos(y*83+9*x)+.118*n[:,1]+.072*np.sin(122*y-47*z)*np.cos(94*x)
        col=tint[:,None]*(A(cranium)/255)**2.2
        if b==h:
            u,a,w=orbit(x,y,z)
            line=np.hypot(u/(er*1.216),a/(er*.851))
            socket=np.clip(2.42-line,0,1)*np.clip((w+.06)*19,0,1)
            col*=1-.836*socket[:,None]
            ridge=np.clip((z-reach+.052)*36,0,1)*np.clip((y+.126)*21,0,1)
            if not rept and not skull:
                pigment=A((92,52,45) if boar else (67,39,37) if cat else (27,21,22))/255
                col=col*(1-ridge[:,None])+pigment**2.2*tint[:,None]*ridge[:,None]
            if rept:
                hole=np.clip(1-((x-nt)/.022)**2-((z-reach+.019)/.029)**2,0,1)
                col*=1-.936*hole[:,None]
            elif not boar:
                # Compress the nasal leather and pull a central philtrum down under the pad.
                q=np.clip((z-reach+.071)*11,0,1)**1.5
                v[:,1]+=q*(.024-.34*(v[:,1]+.026))-.013*np.exp(-(X/.017)**2)*q
                v[:,0]*=1-q*(.012 if bull else .119 if skull else .42 if cat else .249)
            hole=np.clip((.016-bore(x,y,z))*63,0,1)
            col*=1-.976*hole[:,None]
            shadow=np.exp(-((y-cy-.235*(x-cx))/.031)**2)*np.clip((cz-z+.02)*19,0,1)*np.clip((x-.064)*14,0,1)
            col*=1-.641*shadow[:,None]
            if skull:
                pores=np.maximum(0.,np.sin(x*114+y*38)*np.cos(z*153-x*51))**4
                col*=(.858-.386*pores)[:,None]
                mottled=np.exp(-((y+.054+.023*np.sin(z*33))/.041)**2)
                col*=1-mottled[:,None]*[.45,.61,.73]
                crease=np.clip(.95-abs(X-.014*np.sin(y*91+z*37)+.005*np.sin(z*161))*117,0,1)
                col*=1-.711*crease[:,None]
            elif not rept:
                scar=np.exp(-((X+.147+.488*(y-.051)+.005*np.sin(y*126))/.005)**2)*np.clip((z-.084)*17,0,1)
                col+=scar[:,None]*[.063,.012,.008]
        else:
            col*=1-.72*np.clip(n[:,1:2]*1.6,0,1)
        if b==h:
            tip=np.clip((z-.227)*14,0,1)
            q=np.clip((-y-.06)*24,0,1)
            v[:,1]+=(.031 if not rept else .018)*q*tip
            if skull:
                v[:,0]*=1-.224*tip*np.clip((y+.041)*19,0,1)
            if toad:
                v[:,1]-=.037*np.clip((z-.187)*7,0,1)*np.clip((y+.031)*14,0,1)
                v[:,2]-=.037*np.clip((z-.209)*9,0,1)
        else:
            v[:,1]-=.019*np.clip((z-.124)*9,0,1)
        # Continuous cylindrical UV about the muzzle, split at ventral seam.
        uv=np.column_stack([np.arctan2(X,y+.027+(drop+.08 if b==j else 0))/(2*pi)+.5,z*1.69])
        seam=f[np.ptp(uv[f,0],axis=1)>.5]
        if len(seam):
            mask=np.ptp(uv[f,0],axis=1)>.5
            neg=uv[seam,0]<.5
            dup=np.unique(seam[neg]);ix=np.arange(len(v))
            ix[dup]=np.arange(len(dup))+len(v)
            seam[neg]=ix[seam[neg]]
            f[mask]=seam
            v,n,col=[np.concatenate((arr,arr[dup])) for arr in (v,n,col)]
            uv=np.concatenate((uv,uv[dup]+[1,0]))
        mapped(parts,'hide',origin+S*v,n,f,col,uv,list(bones).index(b))
    def upper():
        g=grid((-(width+.094),-.279,-.226),(width+.097,.331,reach+.143),.0065 if rept else .00582)
        X,y,z=g;x=abs(X)
        # Widest across the temporal crest. Toad has a lower, broader vault.
        d=ell(x,y,z,(0,.026,.037),(width,.133 if toad or monitor else .167,.201))
        cheek=ell(x,y,z,(width*.64,-.022,.112),(width*.488,.082 if skull else .108,.114))
        d=union(d,cheek,.044)
        f=np.clip((z-.104)/(reach-.104),0,1)
        radius=width*.846*(1-f)+snout*f
        if skull:radius*=1-.224*np.sin(f*pi)
        lift=(.008-.052*f)+(.024*f**4 if boar or monitor else 0)
        if toad:lift=-.027
        cross=(np.sqrt((x/radius)**2+((y-lift)/(.129-.066*f))**2)-1)*.079
        d=union(d,np.maximum(cross,abs(z-(reach+.041)/2)-(reach-.041)/2),.032)
        # Downturned nasal pad and flared wings, cut with true openings.
        pad=ell(x,y,z,(0,ny-.008,reach-.025),(snout*.939,.062 if not bull else .076,.051))
        d=union(d,pad,.021)
        if not rept:
            d=union(d,ell(x,y,z,(snout*.419,ny,reach-.006),(.039 if not bull else .069,.034,.044)),.019)
        else:
            d=cut(d,ell(x,y,z,(0,.066,reach+.082),(.286,.084,.113)),.012)
        if rept:
            d=cut(d,ell(x,y,z,(nt,.052,reach-.019),(.018,.057,.023)),.006)
        else:d=cut(d,bore(x,y,z),.009)
        if bull:
            d=union(d,ell(x,y,z,(0,.082,.156),(.119,.119,.088)),.029)
            for i in range(3):
                d=union(d,ell(x,y,z,(0,.045+i*.029,.254-i*.024),(.106,.024,.029)),.009)
        if cat:
            d=union(d,ell(x,y,z,(.066,-.066,.219),(.067,.049,.051)),.014)
            d=cut(d,ell(x,y,z,(0,-.082,.282),(.007,.042,.037)),.005)
        # Separate each zygomatic bridge from the temple, arching behind the orbit.
        if skull:
            d=cut(d,ell(x,y,z,(.88*width,.008,.059),(.068,.049,.068)),.009)
            d=union(d,rod(x,y,z,(width*.97,.078,.069),(width*.76,.012,.147),.017,.022),.009)
            d=union(d,rod(x,y,z,(width*.97,.078,.069),(width*.77,.012,-.042),.019,.024),.013)
            if crawler:
                for j in range(3):
                    d=union(d,rod(x,y,z,(.032+j*.031,.113,.156),(.054+j*.026,.22-.018*j,-.014),.021,.011),.011)
            elif name=="SkullHound":
                d=cut(d,ell(x,y,z,(0.,.021,.389),(.028,.072,.045)),.004)
            else:
                d=union(d,rod(x,y,z,(0,.154,-.056),(0,.166,.117),.049,.023),.007)
        elif rept:
            for k in range(4):
                d=union(d,ell(x,y,z,(width*(.63+.072*k),.094-.006*k,.112-.024*k),(.035,.049,.059)),.014)
        else:
            for k in range(3):
                d=union(d,rod(x,y,z,(.021,.134-.014*k,.134+.032*k),(.093,.115-.018*k,.139+.023*k),.016,.009),.007)
        # Arch, lower rim and a sharply creased socket.
        u,a,w=orbit(x,y,z)
        d=union(d,ell(u,a,w,(0,.02,.001),(er*2.1,er*1.56,er*1.45)),.023)
        brow=rod(x,y,z,(cx*.366,cy+.016,cz+.047),(cx+.055,cy+.087,cz-.089),.029,.018 if not bull else .042)
        d=union(d,brow,.031)
        d=union(d,rod(x,y,z,(cx*.861,cy-.048,cz+.041),(width*.959,.004,.077),.018,.042),.024)
        if not skull:
            d=union(d,ell(x,y,z,(snout*.671,-.061,reach-.086),(.046 if not cat else .064,.049,.083)),.026)
        else:
            d=cut(d,ell(x,y,z,(width*.927,-.021,.091),(.057,.04,.069)),.011)
        d=cut(d,ell(u,a,w,(0,0,er*1.08),(er*1.39,er*(1.17 if skull else .907),er*1.94)),.008)
        # A shallow asymmetric snarl, reducing toward the nose.
        k=np.clip((z-.161)*11,0,1)*np.clip((reach-z-.015)*13,0,1)
        d+=k*(.0046*np.sin(154*z+np.sin(y*53)+x*33)+.0021*np.cos(97*y+117*z))
        d+=.0014*np.sin(72*X+34*y)*np.sin(114*z-77*y)
        if toad:
            d=union(d,ell(x,y,z,(0,-.126,.131),(.227,.098,.179)),.044)
            d=cut(d,ell(x,y,z,(0,-.093,.324),(.231,.011,.067)),.006)
        emit(g,d,h)
    def mandible():
        g=grid((-(width+.071),-.463,-.083),(width+.071,.085,reach+.054),.0074)
        X,y,z=g;x=abs(X)
        cy0=-.12-drop
        end=reach-.049
        # Split rami, broad jaw angles and the anterior symphysis.
        d=ell(x,y,z,(width*.623,-.079,.078),(.062,.078,.079))
        d=union(d,rod(x,y,z,(width*.662,-.096,.081),(snout*.888,cy0+.009,end-.033),.061,.033 if skull else .046),.036)
        d=union(d,ell(x,y,z,(0,cy0,end-.023),(snout*1.174,.043 if not monitor else .03,.058)),.028)
        if not skull:d=union(d,rod(x,y,z,(0,-.131,.074),(0,cy0-.006,end-.04),.061,.033),.031)
        d+=.00125*np.cos(157*z+28*x)*np.cos(81*y)
        emit(g,d,j)
    upper()
    if not toad:mandible()

    for s in [-1,1]:
        center=point(cx*s,cy,cz)
        X=A([ca,0,-s*sa]);Y=A([0,1,0]);Z=A([s*sa,0,ca])
        def eye(x,y,z):return center+S*er*(X*x+Y*(y+(.23 if toad else .314)*s*x)+Z*z)
        # Convex cornea under an almond-shaped fold with distinct wet inner rims.
        P=[];N=[];UV=[];F=[];steps=48
        for m in range(11):
            for q in range(steps+1):
                ang=q*2*pi/steps;rad=(m+.002)/10
                x=rad*cos(ang);y=rad*sin(ang)
                P.append(eye(1.277*x,(.886 if toad else .806)*y,1.026-.71*rad**2))
                N.append(unit(Z+X*x*.921+Y*y*1.03))
                UV.append([.5+x*.49,.5+y*.49])
                if m and q:
                    i=len(P)-1;F.extend([(i-steps-2,i-1,i),(i-steps-2,i,i-steps-1)])
        mapped(parts,'eye',A(P),A(N),A(F),np.ones((len(P),3)),A(UV),list(bones).index(h))
        stripe(h,(18,13,14),eye(-1.57,0,-.231),eye(1.57,0,-.231),er*S*1.035,.66,'wet',16)
        for side in [-1,1]:
            for layer in range(3):
                pts=[]
                for t in np.linspace(-1,1,19):
                    bow=(1-t*t)**.67
                    adjust=.096*s*t if side==1 else -.049*s*t
                    yy=(.69 if toad else .494 if side==1 else .59)*side*bow+adjust+.13*layer*side
                    depth=.271+.589*bow-.139*layer
                    if layer==2:depth-=.084
                    pts.append((*eye(1.37*t,yy,depth),er*S*(.071+.054*layer)*(.69+.68*bow)))
                c=(42,27,23) if not layer else np.array(cranium)*(.72 if layer==1 else 1)
                loft(h,c,pts,9,2,'wet' if not layer else 'hide')
        if not toad:
            # Two independent gum lines following the upper maxilla and the moving lower jaw.
            for b in (h,j):
                lower=b==j
                def socket(t):
                    if lower:
                        x=snout*.839*min(1,t*4)+(.65*width-snout*.84)*max(0,(t-.282)/.718)
                        return A([x*s,-.103-drop+(drop+.015)*t,reach-.057-(reach-.146)*t])
                    x=snout*.839*min(1,t*4)+(.717*width-snout*.839)*max(0,(t-.297)/.703)
                    return A([x*s,-.091-.008*sin(pi*t)+.012*t,reach-.015-(reach-.141)*t])
                rings=[]
                for i in range(28):
                    t=i/27;q=socket(t)
                    rings.append((*q,.015+.0034*cos(t*63)+.005*t))
                trace(b,(74,33,30) if not skull else (55,28,27),rings,12,2,'wet')
                # Small incisors transition into canines, premolars and uneven molars.
                for i in range(15 if monitor else 12):
                    t=(i+r(.17,.72))/(15 if monitor else 12)
                    v=socket(t)
                    length=(r(.044,.067) if i>3 else r(.047,.064))*(.761 if monitor else 1)
                    if i==(4 if lower else 3) and not monitor:length=.074 if lower else .107 if not cat else .128
                    w=.018 if length>.069 else r(.009,.012)
                    tint=A(tooth)*r(.838,1.113)
                    if s>0 and i==2 and lower:length*=.49
                    direction=1 if lower else -1
                    v[1]-=.006*direction
                    fang(b,v,(s*(.012 if not lower else -.004),direction*length,-.017 if not lower else .009),w,tint,11,bend=(0,0,-.175))
                    a=v+[0,-.007*direction,0];e=v+[0,.016*direction,0]
                    arc(b,gum,a,e,w*1.267,.976,'wet',8)
                # Buttress tooth sockets with a continuous alveolar ridge between gum and bone.
                for layer in [0,1,2]:
                    wall=[]
                    for q in np.linspace(0,1,28):
                        base=socket(q)
                        base[1]+=(-1 if lower else 1)*(.013+layer*.013)
                        base[0]*=1-.054*layer
                        base[2]-=.003*layer
                        wall.append((*base,.018+.004*layer))
                    trace(b,cranium if skull else A(skin)*(.82 if layer==0 else 1),wall,12,2,'hide')
            for i in range(5):
                x,jz=.122-.006*i,.151-.018*i
                trace([h,h,j,j],(78,36,32),[(s*x,-.049,jz,0),(s*x,-.085,jz,.018),(s*(x-.011),-.111-.19*drop,jz-.014,.019),(s*(x-.029),-.127-.37*drop,jz+.015,.024),(s*.045,-.126-.41*drop,jz+.029,0)],8,3,'wet')
            if not skull:
                trace(j,(112,49,46),[(0,-.126,.095,0),(.034*s,-.121-.361*drop,.154,.038,.019),(.027*s,-.119-.733*drop,(reach-.096)*.841,.043,.024),(.021*s,-.091-drop,reach-.099,.029,.012),(0,-.091-drop,reach-.082,0)],12,4,'wet')
        # Planar auricle with a recessed, pigmented inner bowl, crest and tragus.
        if not (rept or name=='SkullHound' or crawler):
            length=.127 if bull or name=="CoalWhelp" else .183 if cat else .211
            ear=.306 if not bull else .371
            def pinna(t,v):
                x=width*.717*(1-t)+ear*t
                y=.053+t*length
                z=.039-.079*t-.031*t*t+.029*v*v+.021*sin(t*pi)
                w=(.084 if cat or boar else .067)*sin((.183+.817*t)*pi)**.851
                return A([s*(x-v*w),y+v*w*.68,z+.017*v])
            trace(h,np.array(skin)*.824,[(*pinna(t,0),.062*sin(t*pi)**.71,.034*sin(t*pi)**.83) for t in np.linspace(0,1,12)],13,3)
            for v in [-1,1]:
                trace(h,skin,[(*pinna(t,v*.84),.019*sin(t*pi)**.694) for t in np.linspace(0,1,10)],11,3)
            for q in range(14):
                u=(q-6.5)/7
                trace(h,(52,35,35),[(*(pinna(t,u)+[0,0,.017+.012*sin(t*pi)]),.009*sin(t*pi)**.816) for t in np.linspace(0,1,8)],7,2)
        if rept or boar:
            for k in range(6):
                x=.133+.009*k;z=.141-.039*k
                fang(h,(s*x,.027,z),(s*.101,.071,-.114),.041,plate,11)
            if toad:
                path=[(s*.222*t,-.087-.031*t*t,.284-.142*t**2,.006+.003*t) for t in np.linspace(0,1,13)]
                trace(h,(33,23,17),path,11,3,'wet')
                trace(h,skin,[(x,y-.016,z-.004,.013) for x,y,z,_ in path],13,3)
            for k in range(1 if toad else 5):
                t=k/5
                z=.141+.196*t
                y=.126-.091*t
                if toad:y-=.072
                # Tapered crown scales.
                trace(h,plate,[(.022*s,y-.046,z+.059,0),(.034*s,y-.011,z+.02,.041,.019),(.051*s,y+.013,z-.019,.058,.022),(.082*s,y+.064,z-.093,0)],12,3,'bone')
        if skull:
            for k in range(3):
                fang(h,(s*.128,.014+.031*k,.089),(s*.093,.027,-.093),.032,cranium)
        elif not rept:
            # Broken fringe around the jowl and upper-lip follicles.
            for i in range(9):
                v=r(-.044,.041)
                trace(h,(139,126,107),[(s*snout*.62,-.054,reach-.079,0),(s*snout*1.06,-.061,reach-.089,.00116),(s*snout*1.51,-.069+v*.47,reach-.091,.00082),(s*snout*r(1.74,2.18),-.081+v,reach-.159,0)],6,2,'hair')
            for k in range(118):
                y=r(-.067,.082);x=r(.126,.169);z=r(.036,.151)
                arc(h,A(skin)*r(.636,1.23),(s*x,y,z),(s*(x+r(.037,.087)),y-r(.039,.097),z-r(.041,.126)),r(.0018,.006),.448,'hair',6)
            for k in range(37):
                z=r(.114,reach-.053)
                t=(z-.093)/(reach-.141)
                x=width*.642*(1-t)+snout*.847*t
                y=-.13-drop*t
                arc(j,A(skin)*r(.536,1.03),(s*x,y,z),(s*(x+.039),y-r(.035,.086),z-r(.04,.089)),r(.003,.008),.594,'hair',5)
            for k in range(21):
                x=snout*r(.65,.909)
                arc(h,(37,24,24),(s*x,-.064,reach-r(.09,.063)),(s*(x+.016),-.057,reach-r(.076,.039)),.0043,.694,'hide',6)

        
        if bull:
            trace(h,(132,105,82),[(.086*s,.091,.109,0),(.164*s,.158,.096,.088),(.294*s,.193,.115,.078),(.376*s,.282,.128,.059),(.393*s,.39,.095,.042),(.357*s,.493,.051,.022),(.262*s,.604,.037,0)],24,5,'bone',.028)
        if boar:
            trace(h,tooth,[(.053*s,-.154,reach-.117,0),(.116*s,-.101,reach-.082,.044),(.189*s,-.058,reach-.053,.036),(.249*s,.011,reach-.041,.027),(.236*s,.084,reach-.081,.016),(.178*s,.139,reach-.119,0)],17,4,'bone')
            for i in range(4):
                arc(h,plate,(.021*s,.15-i*.036,.114+.061*i),(.141*s,.111-i*.039,.117+.067*i),.046,.699,'bone')
            for i in range(6):
                q=i/5;z=.124+q*.265;y=.163-.125*q
                trace(h,A(plate)*(.81+.16*(i%2)),[(0,y-.044,z+.059,0),(.024*s,y-.017,z+.018,.046,.021),((.101-.052*q)*s,y,z-.015,.042,.031),((.16-.088*q)*s,y+.037,z-.062,0)],14,4,'bone')
        if name=='CoalWhelp':
            path=[]
            for t in np.linspace(0,1,41):
                w=.073*(1-t)**.78*(.938+.104*cos(2*pi*9*t))
                path.append((s*(.077+.118*t+.023*sin(t*pi)),.095+.399*t-.064*t*t,.139-.361*t*t,w))
            trace(h,(121,92,63),path,18,2,'bone')
        if name=='SkullCrawler':
            fang(h,(.102*s,.111,.078),(.094*s,.233,-.142),.049,plate,13,bend=(.151*s,0,.167))
        if cat:
            for i in range(14):
                v=r(-.093,.076)
                trace(h,(187,178,147),[(s*.076,-.069,reach-.069,0),(s*.109,-.061,reach-.046,.0017),(.201*s,-.051+v*.3,reach-.033,.0012),(s*r(.234,.348),-.087+v,reach-r(.057,.169),0)],6,2,'hair')
def hide_color(s):return tuple(v*.621 for v in s)




