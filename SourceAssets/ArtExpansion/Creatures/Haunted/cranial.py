"""Haunted III human cranial anatomy, built relative to the animated head socket."""
import numpy as np
from math import sin, cos, pi
A=np.array
def carve(role,parts,bones,bone,loft,stripe,spur,r,scale):
    grave,ghoul,crawler,hood=[role==s for s in ('GraveyardRevenant','ChainedPaleGhoul','SpinebackCorpseCrawler','HoodedScytheRevenant')]
    assert grave or ghoul or crawler or hood
    H='head';J='jaw';C='chest'
    names=list(bones)
    for m in list(parts):
        parts[m]=[(d,f) for d,f in parts[m] if names[d[4][0,0]] not in (H,J) or (hood and m=='hair' and names[d[4][0,0]]==H)]
        if not parts[m]:del parts[m]
    previous={id(d) for entries in parts.values() for d,_ in entries}
    ivory=(159,136,106) if grave else (189,156,143) if ghoul else (151,135,120) if crawler else (170,149,112)
    dead=(89,45,43) if ghoul else (73,52,39);hole=(24,16,19);tooth=(194,167,120) if not ghoul else (198,168,134)
    # Rings beginning at the upper dental arch. Back seam. Eyes are hollowed in depth, not painted sockets.
    rings=A([[-.153,.028,.163,.044],[-.142,.09,.147,.096],[-.112,.098,.137,.116],[-.079,.108,.101,.144],[-.048,.146,.057,.173],[-.021,.151,.041,.186],[.026,.146,.029,.199],[.064,.149,.016,.212],[.108,.146,-.003,.208],[.158,.138,-.016,.192],[.202,.116,-.027,.166],[.237,.078,-.041,.112],[.253,.039,-.048,.051],[.257,.001,-.051,.001]])
    def face(a,y):
        rx,z0,rz=[np.interp(y,rings[:,0],q) for q in rings.T[1:]]
        x=rx*np.sin(a);z=z0+rz*np.cos(a)
        X=np.abs(x)
        view=np.clip(3*np.cos(a),0,1)
        def G(cx,cy,w,h):return view*np.exp(-((X-cx)/w)**2-((y-cy)/h)**2)
        socket=G(.071,.014+.11*X+.049*x,.046,.039)
        nose=G(.015,-.073,.014,.032)
        cheek=G(.116,-.032,.039,.027)
        temple=G(.133,.053,.026,.061)
        brow=G(.075,.055+.2*X-.046*x,.068,.026)
        torn=np.exp(-((x+.105)/.032)**2-((y-.044)/.058)**2)*view
        z+=-.089*socket-.037*nose+.027*cheek+.025*brow-.013*temple
        z+=.011*G(.007,.012,.019,.059)-.025*G(.097,-.085,.024,.034)
        fissure=np.exp(-((x-.064-.181*(y-.101)-.006*np.sin(y*127)-.002*np.sin(y*335))/.0031)**2)*view*np.clip((y-.026)*20,0,1)
        z-=.005*fissure
        relief=np.sin(86*x-40*y+np.cos(51*z))+.41*np.cos(191*x+91*y)+.31*np.sin(311*y+155*x)
        z+=.0026*relief*(1+1.54*torn)
        x+=.0031*np.sin(49*y+26*z)+.0037*np.cos(72*z+19*y)
        shade=np.clip(.89+.075*relief-.31*torn-.45*fissure-.47*temple+.146*brow+.174*cheek-1.97*socket-2.27*nose,.033,1.19)
        return np.stack([x,y,z],-1),shade
    a,y=np.meshgrid(np.linspace(-pi,pi,145),np.linspace(-.153,.257,87))
    p,v=face(a,y)
    dx=np.roll(p[:,:-1],-1,1)-np.roll(p[:,:-1],1,1)
    n=np.cross(dx,np.gradient(p[:,:-1],axis=0))
    n/=np.maximum(1e-9,np.linalg.norm(n,axis=2,keepdims=True))
    n=np.concatenate([n,n[:,:1]],1)
    c=(A(ivory)/255)**2.2*v[:,:,None]
    j=np.zeros((*v.shape,4),'H');j[:,:,0]=names.index(H)
    w=np.zeros_like(j,dtype='f');w[:,:,0]=1
    i=np.arange(a.size).reshape(a.shape)[:-1,:-1].reshape(-1,1)
    f=(i+A([0,1,145,145,1,146])).reshape(-1,3)
    parts.setdefault('hide',[]).append(([q.reshape(-1,q.shape[-1]) for q in [p,n,np.stack([a/pi,y*3],2),c,j,w]],f))
    stripe(H,hole,(0,-.318,.129),(0,-.107,.168),.088,.844,'wet',19)
    stripe(J,dead,(0,-.281,.115),(.009,-.266,.195),.045,.438,'wet')
    for s in [-1,1]:
        # Zygomatic arch, angled orbital vault, recessed nasal cavity and broken brow ridge.
        loft(H,ivory,[(s*.031,-.074,.228,0),(s*.074,-.051,.218,.019),(s*.126,-.023,.177,.024),(s*.152,-.015,.103,.016),(s*.137,-.043,.021,.024),(s*.106,-.061,.006,0)],12,4,'hide')
        loft(H,ivory,[(s*.013,.039,.233,0),(s*.037,.054,.245,.015),(s*.081,.077,.222,.016),(s*.126,.065,.156,.012),(s*.151,.034,.118,0)],12,4,'hide')
        stripe(H,hole,(s*.031,.015,.191),(s*.111,.034,.146),.041,.768,'wet',18)
        stripe(H,hole,(s*.01,-.042,.233),(s*.023,-.101,.258),.011,.94,'wet')
        loft(H,ivory,[(s*.009,.039,.215,0),(s*.016,.009,.242,.013),(s*.012,-.034,.249,.008),(s*.031,-.08,.245,.006),(s*.056,-.099,.224,0)],11,4,'hide')
        loft(J,ivory,[(s*.109,-.028,.041,0),(s*.121,-.071,.063,.029,.033),(s*.118,-.181,.085,.021,.024),(s*.093,-.263,.121,.022,.023),(s*.071,-.305,.164,.023,.026),(s*.028,-.321,.203,.024,.027),(-s*.021,-.316,.206,.016)],14,4,'hide')
        for k in range(10):
            x=s*(.101+.0029*k)
            loft([J,J,H],dead if k%3 else (103,72,56),[(s*.074,-.282,.148+.003*k,0),(x,-.216,.127+.004*k,.007),(s*.127,-.133,.1+.006*k,.005),(s*.133,-.04,.103+.005*k,0)],7,3,'wet')
        for b,sign in [(H,-1),(J,1)]:
            def arch(t):
                return (s*(.095 if b==H else .081)*sin(t),(-.134+.017*t if b==H else -.301+.041*t)+.0025*sin(18*t),(.241 if b==H else .211)-(.124 if b==H else .09)*(1-cos(t)))
            loft(b,dead,[(*arch(t),.015+.002*sin(26*t)) for t in np.linspace(-.15,1.61,26)],10,2,'wet')
            for i in range(8):
                if (s==1 and i==5 and b==H) or (grave and s<0 and i==1 and b==J):continue
                x,y,z=arch((i+.5)*.188)
                length=r(.031,.047)+(.021 if i==3 else 0)
                if s<0 and i==2:length*=.47
                width=.0096 if i<3 else .0108
                loft(b,tooth,[(x,y-.014*sign,z,0),(x,y,z,width),(x,y+length*sign*.49,z+.002,width*.91),(x+r(-.004,.004),y+length*sign*.91,z,width*(.26 if i==3 or ghoul else .68)),(x,y+length*sign,z-.004,0)],10,3,'bone',.044)
        # Irregular projecting fissures constrained to the cranial shell.
        for i in range(7 if ghoul else 4):
            values=[];u=r(.21,1.54);h=r(.049,.138)
            for t in np.linspace(0,1,11):
                u+=r(-.077,.064)
                v,_=face(s*u,h+t*.102)
                values.append((*v,r(.0011,.0027)))
            loft(H,dead,values,6,1,'wet')
        if grave or hood:
            for i in range(48 if grave else 12):
                t=r(.986,2.23)
                pt,_=face(s*t,.174)
                loft(H,(44+i%11,39,36),[(*pt,0),(s*.143,.106,.011+.162*cos(t),.008),(s*r(.157,.19),-.074,.013+.186*cos(t),.007),(s*r(.162,.238),-.279,.059+.167*cos(t),.005),(s*r(.122,.293),r(-.694,-.369),.063+.143*cos(t),0)],6,3,'hair')
        if ghoul:
            for i in range(16):
                x=r(.066,.135)
                loft([J,H,H],(125,76,68),[(s*.078,-.264,.139,0),(s*.115,-.179,.074+.004*i,.009),(s*x,-.067,.073+.006*i,.011),(s*.137,.015,.054+.006*i,0)],8,3,'wet')
            for i in range(4):
                x=s*r(.016,.067)
                stripe(J,(119,93,85),(x,-.311,.206),(x+.004,r(-.487,-.356),.203),.002,.938,'wet',6)
    # Local skull roll follows reference. Keep the original neck, hood and all equipment anchored.
    roll=.176 if grave else -.041 if ghoul else .103 if crawler else -.064
    mat=A([[cos(roll),-sin(roll),0],[sin(roll),cos(roll),0],[0,0,1]])
    ratio=scale*A([1.075 if ghoul else 1,1.107 if crawler else .96 if hood else 1,1.048 if ghoul else 1])
    center=bones[H][1]+scale*A([0,.012,.026 if not crawler else .045])
    for m,entries in parts.items():
        for d,_ in entries:
            if id(d) in previous:continue
            d[0]=center+(d[0]@mat.T)*ratio
            d[1]=(d[1]@mat.T)/ratio
            d[1]/=np.linalg.norm(d[1],axis=1,keepdims=True)
    bones[J]=(H,center+(A([0,-.061,.058])@mat.T)*ratio)
