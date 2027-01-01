"""Large foreground oak variants for the roadside. Each reaches toward local +X."""
import grove as G
from grove import np,Y,d,pi,sin,cos,tau,u,R,emit,material,tube,finish,norm,frond
from PIL import Image,ImageEnhance
G.scene()
R.seed(2028)
G.TEX=G.HERE/'Bark4k'
oak=G.wood=material('GateBark',bark='bark_brown_02')
# Fill holes with a second, displaced, darker leaf layer.
spr=G.spray(False)
under=ImageEnhance.Brightness(G.spray(False)).enhance(.66)
for x in (0,1024):
    for y in (0,1024):
        tile=under.crop((x,y,x+1024,y+1024)).transpose(Image.Transpose.FLIP_LEFT_RIGHT)
        spr.alpha_composite(tile.resize((852,842)),(x+91,y+73))
print('Atlas occupancy',spr.getchannel('A').histogram()[255]/2048**2)
G.leaf=material('Canopy',spr=spr)
ivy=material('Aralia')
G.g['materials'][ivy]['doubleSided']=True
X=d(0)
Z=d(pi*.5)

def vine(q,L):
    tube(q,np.linspace(.034,.009,len(q)),6,tint=(.5,.7,.39))
    for i,o in enumerate(q):
        if i==0:continue
        t=norm(o-q[i-1])
        side=norm(np.cross(t,L[i]))
        a=side*(-1)**i
        v=norm(a*.74-t*.57+L[i]*.34)
        b=norm(np.cross(v,L[i]))
        w=u(.11,.26)
        p=o+L[i]*.024
        hue=np.array([u(.034,.065),u(.078,.15),u(.019,.041)])
        pts=[p+v*.4*w+L[i]*w*.17]
        uv=[[.5,.5]]
        col=[[*hue*1.52,.48]]
        f=[]
        for j,(h,k) in enumerate([(-.07,.31),(.23,.29),(.48,.56),(.54,.23),(1,0),(.54,-.23),(.48,-.56),(.23,-.29),(-.07,-.31),(0,0)]):
            pts.append(p+w*(v*h+b*k))
            col.append([*hue*u(.64,1.28),.94])
            uv.append([.5+k,h])
            f.extend([0,j+1,(j+1)%10+1])
        emit(ivy,pts,uv,f,col)

def arch(name,h,r,lean,bend,density,level):
    G.density=density
    def center(y):
        t=y/h
        return y*Y+X*(lean*t+sin(8*t)*bend)+Z*(sin(14*t)*bend*.38)
    def radius(y):
        return r*(1+.52*np.exp(-max(0,y)*1.34)-.97*max(0,y/h)**1.38)
    def surface(y,b):
        w=1+.09*sin(7*b+.34*y)+.037*cos(13*b-.6*y)+.018*cos(29*b+1.2*y)
        return center(y)+radius(y)*d(b)*w
    angles=np.linspace(0,tau,97 if not G.FAR else 25)
    heights=np.r_[np.linspace(-.46,5,47 if not G.FAR else 11),np.linspace(5.22,h,42 if not G.FAR else 14)]
    P=[];C=[];U=[];F=[]
    for i,y in enumerate(heights):
        for j,a in enumerate(angles):
            p=surface(y,a)
            moss=np.clip(.85-y*.35+.29*cos(a*7+.5*y)+.11*sin(a*13-y*4),0,1)
            color=np.array([.83,.78,.72])*(1-np.array([.65,-.11,.83])*moss)
            k=len(P)
            P.append(p);C.append([*color,1]);U.append([a/tau*6,-y/1.55])
            n=len(angles)
            if i and j:F.extend([k-n-1,k-1,k,k-n-1,k,k-n])
    emit(oak,P,U,F,C)
    for i in range(14):
        a=i*tau/14+u(-.13,.13)
        z=u(.8,2.4)
        length=u(1.9,4.7)*r
        roots=[]
        for t in np.linspace(0,1,26):
            b=a+.23*t*sin(8*t+a)
            y=z*(1-t)**7+.13*sin(11*t+a)*t-.41*t*t
            roots.append(center(y)+d(b)*(.75*r+t*length)+Y*.13*sin(t*12))
        rad=r*(.45*(1-np.linspace(0,1,26))**2+.029)
        tube(roots,rad,16,moss=1)
        for sign in [-1,1]:
            q=[]
            for j,p in enumerate(roots):
                t=j/25
                q.append(p+rad[j]*(Y*cos(t*9+i)+d(a+pi/2)*sin(t*9+i))*sign*1.03)
            tube(q,rad*.24,7,moss=1)
            k=10+sign*2
            q=[roots[k]+d(a+sign*.92+.43*sin(5*x))*x*r+Y*(.13*sin(6*x)-.21*x) for x in np.linspace(0,1.21,8)]
            tube(q,np.linspace(.16,.015,8)*r,7,moss=1)
    # Occluded tear scars and bark lips.
    for i in range(8):
        a=i*2.4
        z=u(1.29,6.8)
        width=u(.12,.36)
        loop=[surface(z+1.45*width*sin(t),a+width*cos(t)/max(radius(z),.1)) for t in np.linspace(0,tau,25)]
        tube(loop,width*np.linspace(.26,.27,25),8,tint=(.59,.47,.33))
    for j in range(9):
        k=j*tau/9
        l=u(3.4,8.3)
        a=[k+.061*y+.12*sin(y*2.1+k) for y in np.linspace(0,l,56)]
        q=[surface(y,b)+.022*d(b) for y,b in zip(np.linspace(0,l,56),a)]
        vine(q,[d(b) for b in a])
    # Road-facing arch, maintaining a clear space beneath it.
    for j in range(2):
        p=center(level+j*1.9)
        a=(-1)**j*.29
        q=[p+d(a)*(8+j)*t+Y*(2.95*t+sin(5*t)*.86)+Z*sin(t*8)*.47 for t in np.linspace(0,1,17)]
        tube(q,np.linspace(.49,.036,17)*r,21,moss=.5)
        for k in [4,7,10,13,16]:
            G.limb(q[k],a+(-1)**k*.91,2.15,.18,2,u(.1,.7))
        for k in [5,8,9,12]:
            l=u(.65,2.8)
            trail=[q[k]-Y*t*l+X*.09*sin(t*7+k)+Z*.053*cos(t*13) for t in np.linspace(0,1,24)]
            vine(trail,[d(4*t+k) for t in np.linspace(0,1,24)])
    for i in range(14):
        z=level+1.5+i*(h-level-2)/14
        G.limb(center(z),i*2.4+1.4,h*.29*(1-z/h)**.42,radius(z)*.64,3 if i<9 else 2,u(.05,.62))
    finish(name)

arch('LanternArch',21,1.34,2.8,.94,.94,5.7)
arch('PilgrimGate',26,1.65,-2.1,.77,1,6.4)
arch('WitheredGate',17,1.17,4.9,-.99,.48,5.2)
G.save('RoadWardens')
