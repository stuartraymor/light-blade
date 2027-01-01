from botany import *
material('Sunfield_Botanical')
material('Sunfield_Granite','mossy_rock')
material('Sunfield_Trail','stony_dirt_path')
material('Sunfield_Loam','mud_forest')
for k,(name,H,color) in enumerate([('Oat',.73,(.52,.287,.077)),('Fescue',.46,(.32,.22,.067)),('Sedge',.32,(.186,.192,.044)),('Bent',.86,(.49,.32,.132))]):
 for lod in (0,1):
  R.seed(481+k)
  for i in range(9):
   a=i*2.4;p=dir2(a)*(.105*sqrt(i))-Z*.023
   h=H*(1.14-.036*i);c=V(*color)*U(.68,1.19)
   for j in range(9 if lod else 36):
    q=p+dir2(j*2.4)*U(.008,.083)
    blade(q,U(0,tau),h*U(.42,1.21),U(.009,.016)*(2 if lod else 1),c*U(.62,1.32),1.6 if k==3 else .76,3 if lod else 6)
   if k!=2:
    for j in range(1 if lod else 3):seed(p+dir2(j)*.04,h*U(.98,1.25),U(0,tau),lod)
  finish('SF_'+name+('_Far' if lod else '_Near'))

def twig(p,q,r,c):
 d=q-p;u=np.cross(d,V(.4,.8,0));u/=np.linalg.norm(u);v=np.cross(d,u)/np.linalg.norm(d)
 for j in range(6):
  a=j*tau/5;b=len(P)
  for t in (0,1):vertex(p+d*t+(u*cos(a)+v*sin(a))*r*(1-.55*t),c,[j/5,t],max(0,p[2]))
  if j:F.extend([(b-2,b,b+1),(b-2,b+1,b-1)])
for k,name in enumerate(('Heather','RoseHeather','Yarrow','Blackthorn','Bilberry')):
 for i in range(24 if k!=2 else 9):
  a=i*2.4;d=dir2(a);p=d*U(0,.18);h=U(.23,.53)*(1.5 if k>=3 else 1)
  fn=lambda t:p+h*(Z*(t-.21*t**3)+d*t*t*.58)
  for j in range(3):twig(fn(j/3),fn((j+1)/3),.004 if k<3 else .011,V(.13,.078,.031))
  for j in range(16):
   t=.14+.85*j/16;q=fn(t);v=dir2(j*2.4+a)
   if k>=3:
    e=q+v*U(.055,.19)+Z*U(.01,.13);twig(q,e,.0037,V(.12,.068,.02))
    if k==3 and j%3:continue
    q=e
   if t<.59 or k>=2:
    strip([q,q+v*.026+Z*.021,q+v*.049+Z*.026],[.002,.024 if k>=3 else .013,.0003],a+j*2.4+1.57,V(.113,.154,.029)*U(.62,1.48))
   else:
    col=(V(.53,.176,.48) if k==0 else V(.79,.338,.4))*U(.72,1.35)
    for m in range(3):
     x=q+v*.009+dir2(m*2.1)*.005
     strip([q,x+Z*.006,x+Z*.015,x+Z*.019],[.004,.012,.008,.003],m*2.1+1.57,col)
  if k==2:
   for j in range(12):
    q=fn(1)+dir2(j*2.4)*.01*sqrt(j)+Z*U(-.005,.005)
    for l in range(5):
     v=dir2(l*1.257);strip([q,q+v*.007+Z*.003,q+v*.01+Z*.004],[.004,.007,.002],l*1.257+1.57,V(.94,.81,.56))
 finish('SF_'+name)
def rock(p,scale,detail):
 mesh=trimesh.creation.icosphere(subdivisions=detail)
 x=mesh.vertices.copy();x/=np.sum(abs(x)**4,axis=1)[:,None]**.25
 for _ in range(9):
  v=dir2(U(0,tau))+Z*U(-1,1);v/=np.linalg.norm(v)
  x-=np.maximum(0,x@v-U(.67,1.1))[:,None]*v*.95
 a,b,c=x.T
 x*= (1+.055*np.sin(6*a+5*b)*np.cos(6*c-4*a)+.024*np.cos(a*18+9*c)*np.sin(13*b)-.085*np.exp(-((a+b*.36-c*.21-.1)*22)**2))[:,None]
 x[:,0]+=x[:,2]*.24;x=x*scale+p
 # Relax only pinched creases where fractured planes crowd one another.
 if detail>=3:
  f=mesh.faces
  for _ in range(6):
   a,b,c=x[f].transpose(1,0,2)
   fn=np.cross(b-a,c-a)
   nn=np.zeros_like(x)
   for j in range(3):np.add.at(nn,f[:,j],fn)
   nn/=np.maximum(np.linalg.norm(nn,axis=1)[:,None],1e-14)
   bad=(fn*nn[f].mean(1)).sum(axis=1)<.15*np.linalg.norm(fn,axis=1)
   if not bad.any():break
   affected=np.unique(f[bad])
   avg=np.zeros_like(x)
   for j in range(3):np.add.at(avg,f[:,j],x[f[:,(j+1)%3]])
   avg[affected]/=np.bincount(f.ravel())[affected,None]
   x[affected]=.35*x[affected]+.65*avg[affected]
 # Per-face dominant axis projection avoids polar stretch.
 ids={}
 for f in mesh.faces:
  v,w,z=x[f];n=np.cross(w-v,z-v);ax=np.argmax(abs(n));face=[]
  for i in f:
   if (i,ax) not in ids:
    ids[i,ax]=len(P);q=x[i]
    vertex(q,V(.79,.81,.77)*(.8+.22*(q[2]-p[2])/scale[2]),np.delete(q,ax)/1.24)
   face.append(ids[i,ax])
  F.append(face)
for i in range(4):
 for j in range(1 if i<2 else 5):
  rock(V(j*.62,U(-.24,.24),.14),V(U(.45,1.04),U(.39,.79),U(.44,.9)*(1.78 if i==3 else 1)),4)
 finish('SF_'+['Erratic','SplitStone','Crag','Tor'][i],1)
for i in range(86):
 s=U(.009,.082);rock(V(U(-.68,.68),U(-.52,.52),.003),V(s,s*.73,s*.46),1)
finish('SF_Scree',1)
for i in range(24):
 p=dir2(i)*U(.07,.6);d=dir2(4*i)
 if i%3:
  strip([p,p+d*.05+Z*.016,p+d*.084+Z*.003],[.003,.056,.001],4*i+1.57,V(.28,.112,.027)*U(.5,1.43),0)
 else:
  q=p+d*.2+Z*.02;twig(p,q,.009,V(.14,.08,.03));twig(q,q+dir2(i)*.097,.004,V(.17,.112,.06))
finish('SF_Windfall')
for k in range(2):
 for j in range(113):
  y=j/14
  for i in range(65):
   x=(i-32)/20;u=x-.08*sin(y*pi/2)
   rut=exp(-((abs(u)-.65)/.19)**2)
   z=-.081*rut+.012*sin(16*x+3*pi*y/4)*cos(7*x-6*pi*y/4)+.005*sin(31*x+pi*y)
   c=1-.48*rut
   b=len(P);vertex(V(x,y,z),V(c,c,c),[x/2,y/2])
   if i*j:F.extend([(b-66,b-65,b),(b-66,b,b-1)])
 finish(['SF_Cartway','SF_Mire'][k],2+k)
save('Sunfield.glb')
