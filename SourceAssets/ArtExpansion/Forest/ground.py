"""Generate forest-floor models. Run from this directory beside grove.py."""
import grove as G
from grove import np,Y,d,pi,sin,cos,tau,u,R,emit,material,tube,finish,norm
G.scene()
R.seed(7752)
wood=G.wood=material('Snag',bark='bark_brown_02')
plant=material('Blade')
G.g['materials'][plant]['doubleSided']=True
fungi=material('Ochre')
def blade(o,v,w,tint,ivy=False):
    n=norm(np.cross(v,Y))
    P=[];C=[];U=[];F=[]
    for i,h in enumerate([.09,.57,1,.73,.98,.59,.5,.3,.01] if ivy else [.06,.83,1,.76,.02]):
        t=i/(8 if ivy else 4)
        for j in [-1,0,1]:
            P.append(o+v*t+w*(n*h*j+Y*(.35*sin(pi*t)+.19*abs(j)*h)))
            C.append([*(np.array(tint)*(.85+j*.15 if j else 1.25)),.48+.52*t])
            U.append([(j+1)*.5,t])
            a=len(P)-1
            if j<1 and t<1:F.extend([a,a+1,a+3,a+3,a+1,a+4])
    if G.FAR:
        ix=[1,len(P)//2-1,len(P)-2,len(P)//2+1]
        emit(plant,np.array(P)[ix],np.array(U)[ix],[0,3,2,0,2,1],np.array(C)[ix])
    else:
        emit(plant,P,U,F,C)

for num in [9,15]:
    for i in range(num):
        a=i*2.4
        w=u(.29,.75)
        h=u(.37,.68)
        curve=np.array([d(a)*(.025+w*t**1.5)+Y*(h*(1.75*t-1.07*t*t)-.027) for t in np.linspace(0,1,26)])
        tube(curve,np.linspace(.004,.0008,len(curve)),4,plant,(.18,.24,.045))
        for j in range(4,26):
            for k in [-1,1]:
                L=(.11+.04*sin(j/6))*(1-((j-3)/24)**2)
                blade(curve[j],L*(d(a+k*u(.89,1.42))+Y*u(-.16,.28)),.007+L*.037,(u(.055,.115),u(.12,.22),.021))
    finish('Bracken'+str(num))
for i in range(135):
    a=u(0,tau)
    p=d(a)*u(.04,1.05)+Y*u(.004,.022)
    blade(p,d(u(0,tau))*u(.056,.18),u(.018,.051),(u(.14,.46),u(.058,.16),.024),True)
finish('CopperLitter')
for i in range(13):
    a=i*2.4
    r=u(.023,.092)
    p=d(a)*u(.06,.3)-Y*.015
    q=p+Y*r*u(1.3,2.9)+d(a)*r*.39
    tube([p,p+Y*r*.67,q],np.array([.34,.18,.24])*r,9,fungi,(.52,.39,.21))
    tube([q+Y*z*r for z in [-.04,.08,.19,.42,.55,.58]],np.array([.27,.97,1,.82,.45,.1])*r,23,fungi,(u(.27,.59),u(.06,.17),.025))
    for j in range(23):
        tube([q+d(j*tau/23)*.2*r-Y*r*.05,q+d(j*tau/23)*.92*r+Y*r*.066],[.024*r,.035*r],3,fungi,(.59,.39,.19))
finish('Rustcaps')
for i in range(11):
    a=i*2.4
    trail=[Y*(2.6-2.6*t)+d(a+sin(t*6+a))*.18+d(a+t*24)*t*.05 for t in np.linspace(0,u(.42,1),30)]
    tube(trail,np.linspace(.012,.002,30),5)
    for j,q in enumerate(trail):
        blade(q,d(a+1.1*(-1)**j)*.093-Y*u(.039,.125),u(.035,.072),(.045,u(.085,.18),.018),True)
finish('TrailingIvy')
for i in range(14):
    a=i*2.4
    v=d(a)*u(.24,.95)+Y*u(.61,1.56)
    stem=[v*t+d(a+t*7)*t*.092-Y*.056 for t in np.linspace(0,1,11)]
    tube(stem,np.linspace(.022,.004,11),6)
    for j,o in enumerate(stem[4:]):
        b=a+1.2*(-1)**j
        twig=[o+(d(b)+Y*.5)*x for x in np.linspace(0,u(.14,.38),7)]
        tube(twig,np.linspace(.006,.001,7),4)
        for k,q in enumerate(twig[1:]):
            blade(q,(d(b+1.1*(-1)**k)+Y*u(-.22,.74))*u(.078,.17),u(.036,.054),(.081,u(.14,.22),.023),True)
finish('HazelBrake')
for name,v,r in [('SplitStump',Y*1.2,.72),('NurseLog',d(.12)*5.8,.44),('ShedBough',d(1.4)*2.15,.095)]:
    path=[v*t+d(t*8)*.17*r+Y*(.58*r if not v[1] else -.2) for t in np.linspace(0,1,19)]
    tube(path,np.linspace(1.24,.74,19)*r,48,moss=1,split=r*.32)
    for j in range(13):
        a=j*tau/13
        if v[1]:
            q=[d(a+t*.26)*r*(.64+t*2.53)+Y*r*(.84*(1-t)**3-.19*t) for t in np.linspace(0,1,11)]
        else:
            q=[path[2+j]+r*(Y*u(.88,1.19)*t+d(.2+j*2)*t) for t in np.linspace(0,1.46,11)]
        tube(q,np.linspace(.29,.05,11)*r,10,moss=1,split=.05*r)
    finish(name)
G.save('Understory')
