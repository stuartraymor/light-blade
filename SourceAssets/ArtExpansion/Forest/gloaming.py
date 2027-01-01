"""Gloaming midground trees. Run beside grove.py with NumPy and Pillow."""
import grove as G
from grove import np,Y,d,pi,sin,cos,tau,u,R,emit,material,tube,finish,norm
from PIL import Image, ImageDraw
import math
G.scene()
R.seed(7429)

def fir_atlas():
    # Compound sprays with a wide, shadowed core to preserve the silhouette in mips.
    out=Image.new('RGBA',(2048,2048),(77,97,61,0))
    for i in range(4):
        tile=Image.new('RGBA',(1024,1024),(77,97,61,0))
        draw=ImageDraw.Draw(tile)
        drift=u(-61,61)
        def stalk(t):return (512+drift*t+24*sin(5*t+i),1000-891*t)
        for k in range(20):
            draw.line([stalk(k/20),stalk((k+1)/20)],(88,65,46),22-k)
        for k in range(33):
            t=(k+1)/36
            x,y=stalk(t)
            width=u(248,375)*(.66+.34*sin(t*5))*(1-.53*t**3)
            side=(-1)**k
            dy=u(74,206)*(1-.7*t*t)
            def ray(z):return (x+side*width*z,y-dy*z*z-z*44)
            tint=u(.62,1.09)
            for j in range(29):
                z=j/29
                p=ray(z)
                draw.line([p,ray((j+1)/29)],(72,81,44),max(6,int(21*(1-z))))
                for sign in [-1,1]:
                    a=math.atan2(-dy*2*z-44,width*side)+sign*u(.46,1.53)
                    L=u(43,105)*(.63+.37*sin(pi*z))
                    w=u(3,8)
                    color=tint*u(.65,1.23)*(.89+.32*z)
                    rgb=tuple(int(c*color) for c in [84,114,73])
                    q=(p[0]+cos(a)*L,p[1]+sin(a)*L)
                    draw.polygon([(p[0]-w*sin(a),p[1]+w*cos(a)),(p[0]+w*sin(a),p[1]-w*cos(a)),q],rgb)
                    draw.line([p,q],rgb,3)
        out.paste(tile,(1024*(i%2),1024*(i//2)))
    return out

pine=material('DuskyRind',bark='pine_bark')
oak=material('VaultRind',bark='bark_brown_02')
needle=material('DuskSpray',spr=fir_atlas())
leaf=material('VaultSpray',spr=G.spray(False))
for key in ['images','textures']:
    for ob in G.g[key]:
        if 'bark' in ob['name']:ob['name']=ob['name'].replace('WF_','WF_Gloaming_')

def spray(p,v,w,roll,mat):
    k=R.randrange(4)
    a=norm(v)
    h=norm(np.cross(a,Y)) if abs(a[1])<.995 else d(0)
    h=(h*cos(roll)+np.cross(a,h)*sin(roll))*w*.5
    bend=u(-.27,.23)
    tint=np.array([u(.72,1),u(.81,1),u(.73,1)])
    pts=[];uv=[];col=[];f=[]
    # Four bent, scalloped rows. The trailing end is a narrow point.
    for j,(t,width) in enumerate([(0,.27),(.34,1),(.71,.79),(1,.095)]):
        for s in [-1,1]:
            pts.append(p+v*t+h*(width*s*(1+.13*sin(j*5+k+s))+.09*sin(t*5+k))+Y*w*(bend*sin(t*pi)+s*.09*sin(t*3.4)))
            uv.append([(k%2+.5+.495*s)/2,(k//2+.996-.992*t)/2])
            col.append([*(tint*(.72+.28*t)),.12+.88*t])
        if j:
            b=2*j
            f.extend([b-2,b-1,b,b,b-1,b+1])
    emit(mat,pts,uv,f,col)

def trunk(height,r,lean,curve):
    t=np.linspace(0,1,54)
    path=np.outer(t*height,Y)+np.outer(t*t*lean+curve*np.sin(t*6),d(0))+np.outer(.48*curve*np.sin(t*11),d(1.57))
    path[0]-=.39*Y
    rad=r*(1+.58*np.exp(-t*16)-.982*t**1.22)
    tube(path,rad,32,moss=1)
    for i in range(9):
        a=i*2.4
        dist=u(2.8,4.9)
        q=[r*(d(a+.19*sin(t*7+i))*(.54+t*dist)+Y*(1.74*(1-t)**6-.39*t+.12*sin(9*t))) for t in np.linspace(0,1,12)]
        tube(q,r*np.linspace(.47,.016,12),11,moss=1)
    return path,rad

def fir(name,h,r,lean,curve,base,width,count,drop):
    G.wood=pine
    path,rad=trunk(h,r,lean,curve)
    for j in range(count):
        z=(j+u(.05,.95))/count
        t=base+(1-base)*z
        i=int(52*t)
        p=path[i]+(path[i+1]-path[i])*(52*t-i)
        a=j*2.4+u(-.46,.46)
        L=width*(1.05-z)**.74*u(.76,1.17)
        swing=u(-.15,.15)
        pitch=drop*(1-z)+.21*z+u(-.18,.12)
        q=[p+L*(d(a+swing*x)*x+Y*(pitch*x+.21*x**3-.077*sin(3*x))) for x in np.linspace(0,1,9)]
        tube(q,rad[i]*np.linspace(.25,.012,9),6)
        for k in range(1,9):
            for sign in [-1,1]:
                length=L*(.66-.046*k)*u(.75,1.25)+.18
                v=d(a+sign*u(.59,1.38))+Y*(pitch+u(-.49,.24))
                spray(q[k],v*length,length*u(.74,1.09),u(-.98,.98),needle)
            if k%2:
                spray(q[k],(d(a)+Y*(pitch+u(.06,.58)))*L*.57,.51*L,u(-1.3,1.3),needle)
        spray(q[-1],(d(a)+Y*u(.08,.61))*(.28*L+.22),L*.31+.18,u(-.7,.7),needle)
    for j in range(19):
        spray(path[51+j%3],(d(j*2.4)*.41+Y*.94)*u(.45,1.16),.51,j*1.8,needle)
    finish(name)

def oak_limb(p,a,L,slope,r,depth):
    swing=u(-.43,.43)
    lift=u(.14,.5)
    q=[p+L*(d(a+swing*x)*x+Y*(x*slope+x*x*lift-.12*sin(4*x))+d(a+pi/2)*.068*sin(7*x)) for x in np.linspace(0,1,9)]
    tube(q,np.linspace(1,.087,9)*r,[4,6,11][depth])
    if depth:
        for j in range(4):
            oak_limb(q[8-j*2],a+(-1)**j*u(.32,1.19)+swing,L*u(.49,.78),u(-.29,.59),r*.46,depth-1)
    else:
        for k in range(10):
            b=a+k*2.4
            W=L*u(.85,1.79)
            spray(q[8-k//2],(d(b)+Y*u(-.52,.9))*W,W*1.14,u(-1.49,1.49),leaf)

fir('DuskFir',23,.64,.95,.27,.18,4.4,96,-.46)
fir('SkeldPine',29,.71,-2.1,.53,.43,4.13,82,-.22)
fir('FellSpruce',19,.51,1.72,.38,.11,3.45,83,-.62)
G.wood=oak
path,rad=trunk(20,1.24,4,1.22)
for j in range(15):
    i=12+int(j*2.62)
    oak_limb(path[i],j*2.4+.14,u(4.8,6.72)*(1-i/54)**.39,u(-.09,.46),rad[i]*.55,2)
finish('VaultOak')
G.save('Gloaming')
