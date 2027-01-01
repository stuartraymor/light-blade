"""Extra geometry and material treatments for the second sculpt pass."""
def iris(b,p,w):
    x,y,z=p;w*=.92
    pod(b,(32,21,15),p,(1.43*w,1.29*w,1.23*w),'hide',15)
    pod(b,(10,9,8),(x,y,z+.48*w),(w,w,w),'wet',16)
    pod(b,tone(glow,.85),(x,y,z+1.09*w),(.71*w,.72*w,.46*w),'wet',15)
    pod(b,(22,15,9),(x,y,z+1.47*w),(.21*w,.46*w,.131*w),'wet',12)
    pod(b,(247,228,174),(x-w*.296,y+w*.326,z+w*1.52),(.109*w,)*3,'wet',8)
    tend(b,tone(shell,1.23),[vec(p)+w*vec((1.38*cos(t),1.29*sin(t),.44+.41*sin(t))) for t in np.linspace(-.11,3.25,6)],[0,.34*w,.54*w,.43*w,.31*w,0],'bone',9)
def lamina(b,c,p,n,w,l,rise):
    # Two-sided wedge with a scalloped free edge and radial fluting.
    n=unit(vec(n));p=vec(p)
    across=unit(np.cross([0,0,1],n));along=np.cross(n,across)
    lean=r(-.17,.17)
    def surf(u,t):
        return p+across*w*(u+.19*t*lean)+along*l*(.61*abs(u)**2-t)+n*(rise*t-.21*w*u*u+.037*w*sin(u*16+t))
    tend(b,c,[surf(0,t) for t in [-.37,-.19,.35,.73,.89]],[0,w*.24,w*.28,w*.123,0],'bone',11)
    tend(b,c,[surf(u,.542-.2*abs(u)) for u in np.linspace(-1,1,9)],[0,.112*w,.178*w,.185*w,.185*w,.19*w,.177*w,.11*w,0],'bone',10)
    for i in range(-2,3):
        u=.308*i
        tend(b,tone(c,r(.75,1.22)),[surf(u*t,t) for t in np.linspace(-.33,.91,6)],[0,.211*w,.274*w,.267*w,.187*w,0],'bone',8)
    tend(b,tone(c,1.41),[surf(u,.816-.153*u*u) for u in np.linspace(-.756,.756,8)],[0]+[.061*w]*6+[0],'bone',7)
def chitin(larva,i,x,y,z,w,b):
    c=(94,75,56) if larva else (69,53,46)
    for s in [-1,1]:
        for j in range(2 if larva else 1):
            d=vec([s*(.779+.169*j),.661-.325*j,0])
            p=vec([x,y,z])+d*w
            if larva: p[1]-=.05
            lamina(b,tone(c,r(.74,1.35)),p,d,w*(.486 if larva else .714),.22,.064)
            if larva:
                for k in range(4):
                    pod(b,tone((182,193,84),r(.74,1.17)),vec((x,y,z))+[s*w*r(.37,.76),w*r(1.066,1.314),r(-.097,.104)],(.027,.034,.031),'wet',8)
            else:spur(b,p,(s*.18,.121,-.277),.072,tone(shell,1.31))
    if not larva:lamina(b,tone(c,r(.92,1.38)),vec([x,y+w*1.019,z]),[0,1,0],w*.89,.247,.081)
def crest(b,p,w):
    for i in range(-2,3):
        d=vec((sin(.52*i),cos(.52*i),0))
        lamina(b,tone(shell,r(.67,1.06)),p+d*w*.74+[0,0,.051],d,w*.45,.21,.089)
        u=p+d*w*.63+[0,0,w*.56]
        spur(b,u,d*w*.73+[0,0,-.236],w*.116,edge,8)
    for s in (-1,1):
        for i in range(3):
            u=p+[-.031*s,-.035,w*.85]+[i*.063*s,-i*.041,-.042*i]
            tend(b,tone(shell,r(.71,1.1)),[u,u+[.015*s,-.059,.043],u+[.038*s,-.127,.052],u+[-.019*s,-.178,.09]],[0,.039,.028,0],'bone',11)
def oral(h,big):
    # Multiple connective gum folds framing an asymmetric tooth band.
    def lip(a):return vec((.266*cos(a)*(1+.095*sin(3*a)),.81+(.256 if big else .216)*sin(a),1.081+.016*cos(7*a)))
    for i in range(9):
        a=i*.69813
        tend(h,tone((116,58,41),r(.57,1.05)),[lip(t) for t in np.linspace(a-.24,a+.97,9)],[0,.042,.062,.077,.064,.06,.051,.027,0],'hide',11)
    for i in range(43 if big else 35):
        a=i*pi*2/(43 if big else 35)+r(-.057,.057)
        d=vec((cos(a),sin(a),0))
        p=lip(a)
        for j in range(2):
            spur(h,p-.055*j*d+[0,0,.033],-d*r(.058,.169)+[r(-.021,.019),0,r(.051,.127)-.052*j],r(.012,.026),tone((172,128,93),r(.81,1.23)),9,bend=(.085,0,-.53))
        u=p+d*.058
        tend(h,tone((99,59,38),r(.72,1.36)),[u+[0,0,-.202],u+[0,0,-.083],u+[0,0,.021],u-d*.038+[0,0,.076]],[0,.047,.03,0],'hide',9)
        if i%3==0:spur(h,u+[0,0,-.101],d*.138+[0,0,-.143],.033,shell,9)
    for i in range(11):
        a=r(3.56,5.89);p=lip(a)+[0,0,.071];f=r(.058,.184)
        tend(h,(168,149,115),[p,p+[0,-.02,0],p+[0,-f,.008],p+[0,-f-.009,0]],[0,.003,.004,0],'wet',6,2)
def shelf(b,p,w):
    for i in range(4):
        u=p+[r(-.053,.048),-.087+.035*i,.03-.055*i]
        f=r(.69,1.04)*w
        loft(b,tone(shell,r(.74,1.2)),[(*u,0),(*(u+[0,.062,-.151]),f,.058),(*(u+[0,.108,-.251]),f*.85,.029),(*(u+[0,.147,-.339]),0)],16,3,'bone',.107)
        tend(b,tone(edge,r(.71,1.06)),[u+[f*.871*sin(t),.119-.056*abs(sin(t)),-.209-.119*cos(t)] for t in np.linspace(-1.5,1.5,8)],[0,.014,.012,.014,.012,.011,.013,0],'hide',8,2)
def finish():
    for m,sections in parts.items():
        for attrs,faces in sections:
            xyz,n,uv,col,j,w=attrs
            x,y,z=xyz.T
            field=.6*np.sin(17*x+7*z)*np.cos(19*y-6*z)+.3*np.sin(44*x+24*z+3*y)+.15*np.sin(102*y+52*x+39*z)
            col*=np.clip(.83+.34*field,.46,1.17)[:,None]
            np.clip(col,0,1,out=col)
            if m not in ['wet','glow']:
                xyz[:,1]+=.006*np.sin(23*x+10*z)*np.sin(24*y)
                xyz[:,0]+=.004*np.cos(20*y+11*z)*np.sin(15*x)
                xyz[:,2]+=.005*np.cos(22*x+31*z)*np.sin(15*y)

def knee(b,k,s,p,q,t,w,idx):
    for j in range(6):
        a=pi*j/3
        d=vec([cos(a),.16,sin(a)])
        u=q+d*w*.68
        tend(k,tone(shell if idx!=1 else raw,r(.71,1.17)),[q+[0,.123,0],u+d*w*.51+vec([0,.037,0]),mix(q,t,.113)+d*w*1.17,mix(q,t,.192)+d*w*.9,mix(q,t,.29)],[0,.061,.046,.023,0],'bone',8)
        if j%3==1:spur(k,u,(.07*s,.143,-.102),w*.46,tone(edge,.72),8)
    for a,u,v,f in [(b,p,q,1.),(k,q,t,.757)]:
        axis=unit(v-u)
        n=unit(np.cross(axis,[0,0,1]));rgt=np.cross(axis,n)
        for j in range(6):
            th=pi*j/3
            d=n*cos(th)+rgt*sin(th)
            pts=[mix(u,v,h)+d*w*f*(.93-.59*h if a==k else .91) for h in np.linspace(.05,.875,6)]
            tend(a,tone(raw if j%2 else (shell if idx!=1 else raw),r(.73,1.41)),pts,w*vec([0,.311,.231,.173,.114,0]),'bone',7,2)
            for l in range(3):
                h=r(.15,.727)
                pos=mix(u,v,h)+d*w*f*(.77-.43*h if a==k else .8)
                spur(a,pos,d*r(.053,.127)-axis*r(.041,.152),r(.004,.012),tone(edge,r(.49,.93)),5,'hair')
def skull(h,base,idx):
    c=raw if idx in [1,3] else shell
    for s in (-1,1):
        for j in range(5):
            x=.038+.054*j
            p=vec((s*x,base+.212-.022*j,.666-.023*j))
            tend(h,tone(c,r(.83,1.38)),[p+[0,-.093,.085],p+[0,0,.018],p+[.013*s,.066,-.115],p+[.027*s,.074,-.172],p+[.016*s,.087,-.256]],[0,.047,.066,.047,0],'bone',12,3)
            if idx in (0,6,7):spur(h,p,(.082*s,.128,-.145),.04,tone(edge,.79),9)
        for j in range(18):
            a=j*.31
            p=vec((s*(.17+.09*cos(a)),base-.14-.061*sin(a),.674))
            spur(side(s)+'Fang',p,(s*r(-.09,.109),r(-.18,-.091),r(.061,.136)),.014,tone(c,r(.78,1.29)),6,'hair')
        for j in range(15):
            u=vec((s*.238,base+r(-.063,.093),r(.422,.567)))
            spur(h,u,(s*r(.131,.186),r(-.02,.148),-.051),r(.01,.019),tone(edge,r(.54,.84)),6,'hair')
def abdomen(b,idx,surface):
    if idx in (2,3,4,5):
        for i in range(360):
            p,v=surface(r(-.52,3.68),r(.43,2.86))
            spur(b,p-v*.042,v*r(.087,.148)+[r(-.053,.053),r(-.031,.056),r(-.243,-.101)],r(.009,.021),tone(shell,r(.51,1.66)),5,'hair')
    if idx in (0,6,7):
        for a in np.linspace(-.28,3.45,7):
            for t in np.linspace(.62,2.51,4):
                p,v=surface(a,t)
                lamina(b,tone(shell,r(.71,1.27)),p+.058*v,v,.214,.247,.075)
    if idx==1:
        for j in range(11):
            for k in range(6):
                p,v=surface(j*.541,.61+k*.35)
                pod(b,tone(raw,r(.64,1.28)),p-v*.041,(.06,.056,.061),'hide',9)
    if idx==4:
        for j in range(4):
            ps=[surface(t,.67+j*.49+.117*sin(3*t))[0]*1.034 for t in np.linspace(-.21,3.29,17)]
            tend(b,tone(edge,.72),ps,[0]+[.021]*15+[0],'bone',7)

def bark(b,p,q,w,golem):
    axis=unit(q-p)
    tangent=unit(np.cross(axis,[0,0,1] if abs(axis[2])<.91 else [1,0,0]))
    up=np.cross(axis,tangent)
    for j in range(21 if golem else 15):
        phi=r(0,2*pi);f=r(.051,.249)
        paths=[]
        for i in range(7):
            t=f+i*.112
            theta=phi+t*(.811 if golem else 1.947)+r(-.11,.11)
            d=tangent*cos(theta)+up*sin(theta)
            paths.append(mix(p,q,t)+d*w*r(.813,1.136))
        c=tone(moss if j%4==0 else shell,r(.49,1.19))
        tend(b,c,paths,w*vec([0,.082,.108,.091,.117,.072,0])*(1.28 if golem else .87),'bone',7,2)
        if j%3==0:
            for k in range(5):
                u=paths[3]+w*vec([r(-.156,.156),r(-.14,.14),r(-.125,.125)])
                spur(b,u,[r(-.041,.038),-r(.038,.174),r(-.036,.058)],r(.005,.013),tone(moss,r(.53,1.24)),5,'hair')
        elif j%3==1 and golem:
            spur(b,paths[2],d*w*.64+(p-q)*.4,.047,tone(shell,r(.84,1.33)),9)
def facial(h,chest,golem,f):
    for s in (-1,1):
        for i in range(8):
            u=vec((s*(.014+i*.021),2.253,.48-.014*i))
            tend(h,tone(shell,r(.49,1.35)),[u,u+[.018*s,-.042,.059],u+[s*.017,-.168,.076],u+[s*r(-.046,.064),-r(.194,.371),r(.081,.171)]],[0,.017,.023,0],'bone',7,3)
            v=vec((s*(.011+i*.023),2.341,.458-.012*i))
            tend(h,tone(shell,r(.63,1.24)),[v,v+[s*.021,.033,.049],v+[s*.042,.139,.029],v+[s*r(.051,.114),r(.16,.28),-.096]],[0,.034,.022,0],'bone',8,3)
        for i in range(26):
            u=vec((s*r(.034,.159),r(2.033,2.19),r(.426,.518)))
            tend(h,tone(moss if i%3==0 else raw,r(.56,1.32)),[u,u+[0,-.053,.042],u+[s*.046,-.16,.071],u+[s*r(-.043,.058),r(-.342,-.192),.066]],[0,.009,.007,0],'hair',6)
        for i in range(21):
            p=vec((s*r(.139,.38)*f,2.03,r(-.048,.109)))
            d=vec((s*r(.073,.31),r(.088,.339),r(-.188,.237)))
            spur(chest,p,d,r(.028,.072),tone(shell,r(.62,1.11)),8,bend=(0,-.261,-.08))
            if i%3==0:
                for k in range(6):
                    u=p+d*.44+[r(-.036,.036),0,r(-.034,.034)]
                    spur(chest,u,[.013*s,r(-.292,-.046),.032],r(.009,.022),tone(moss,r(.72,1.32)),6,'hair')
        for i in range(5):
            y=1.583+.108*i
            tend(chest,tone(raw,r(.5,1.11)),[(0,y-.084,.167*f),(.133*s*f,y-.061,.29*f),(.269*s*f,y+.025,.211*f),(.324*s*f,y+.15,-.054)],[0,.024,.021,0],'bone',9,3)

