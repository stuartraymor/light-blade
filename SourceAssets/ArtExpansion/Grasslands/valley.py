"""Separate vista mesh, clustered blade field and distance bands. In metres."""
from botany import *
material('Ridge_Hairgrass')
material('Ridge_DryThatch','withered_grass')
R.seed(36)
for variety in range(3):
 for near in (True,False):
  for i in range(31):
   a=i*2.4
   p=dir2(a)*sqrt(i)*.183-Z*.043
   height=U(.43,.84)*[1,.64,.84][variety]
   shade=V(*[(.5,.29,.102),(.204,.176,.048),(.59,.401,.193)][variety])*U(.62,1.14)
   for j in range(48 if near else 10):
    q=p+dir2(j*2.4)*U(.012,.133)
    h=height*U(.48,1.11)
    curve=U(.23,1.31)
    angle=U(0,tau)
    d=dir2(angle)
    w=U(.004,.009) if near else U(.012,.028)
    wind=V(.52+.16*sin(p[1]*5),.07,0)
    def point(t):
     return q+h*(Z*(t-curve*.38*t**2.8)+d*(.04*t+.32*curve*t**1.6)+wind*t**1.72)
    ts=np.linspace(0,1,8 if near else 4)
    strip([point(t) for t in ts],[.0001+w*(1-t**2.4) for t in ts],angle+pi/2,shade*U(.55,1.42),1,U(-1.1,1.1))
   if near and variety!=1:
    for j in range(3):seed(p+dir2(j)*.085,height*U(.83,1.24),U(-.61,.61),False)
  finish('SF_'+['Copper','Olive','Barley'][variety]+('_Near' if near else '_Far'))
def elevation(x,y):
 fade=min(1,max(0,(hypot(x,y)-1.7)/18))
 return fade*(.039*y+2.84*sin(x*.077+y*.043)*sin(.123*y)+.88*cos(y*.24+x*.142)+.25*sin(.54*x+.3*y)+.22*cos(y*.78)) + .028*sin(x*2.37)*cos(y*1.79)
# Concentrate ground samples along the first 20 metres of the viewing axis.
X=np.sinh(np.linspace(-3.4,3.4,251))*8
Y=np.sinh(np.linspace(-1.4,3.62,217))*10
for j,y in enumerate(Y):
 for i,x in enumerate(X):
  t=.72+.16*sin(.37*x+.52*y)+.13*cos(.64*x-.25*y)
  b=len(P);vertex(V(x,y,elevation(x,y)),V(1,.86,.59)*t,[x/3.15,y/3.15])
  if i*j:F.extend([(b-252,b-251,b),(b-252,b,b-1)])
finish('SF_RollingDowns',1)
save('HighVale.glb')
