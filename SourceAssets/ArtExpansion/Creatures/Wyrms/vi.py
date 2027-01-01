"""Sixth sculpt. Run python vi.py with NumPy, Pillow, SciPy and scikit-image."""
from pathlib import Path
import sys
from skimage.measure import marching_cubes
from scipy.ndimage import map_coordinates,gaussian_filter
from scipy.spatial import cKDTree
from actions import bake
import numpy as np
here=Path(__file__).resolve().parent
class Field:
 def __init__(self,lo,hi,step):
  self.lo=np.asarray(lo)
  self.s=step
  dim=np.ceil((np.asarray(hi)-self.lo)/step).astype(int)+1
  self.v=np.full(dim,1.,np.float32)
  self.xyz=[(np.arange(n,dtype='f')*step+p).astype('f') for n,p in zip(dim,lo)]
 def form(self,center,radius,k=.05,cut=False,slope=0,twist=0,mirror=False,ex=2):
  # locally bounded soft union with optional carved recesses
  center=np.asarray(center);radius=np.asarray(radius)
  for sign in ([-1,1] if mirror else [1]):
   c=center*[sign,1,1]
   span=radius+2*k+self.s*3
   span[1]+=abs(slope)*span[2]
   span[0]+=abs(twist)*span[2]
   sl=tuple(slice(max(0,int((p-b)/self.s)),max(0,int((p+b)/self.s)+2)) for p,b in zip(c-self.lo,span))
   x,y,z=np.ix_(*[t[i]-a for t,i,a in zip(self.xyz,sl,c)])
   x=x-twist*sign*z;y=y-slope*z
   d=((abs(x/radius[0])**ex+abs(y/radius[1])**ex+abs(z/radius[2])**ex)**(1/ex)-1)*min(radius)
   a=self.v[sl]
   if cut:d=-d
   h=np.maximum(0,k-abs(a-d))
   a[:]=np.maximum(a,d)+.25*h*h/k if cut else np.minimum(a,d)-.25*h*h/k
 def emit(self,b,c,origin,sz,paint,rough=.004,blend=None):
  grid=gaussian_filter(self.v,.52)
  v,f,n,_=marching_cubes(grid,0.,gradient_direction='ascent',allow_degenerate=False)
  v=v.astype(float)
  n=-n
  a,b1,c1=v[f].transpose(1,0,2)
  if np.sum(np.cross(b1-a,c1-a)*n[f[:,0]])<0:f=f[:,::-1]
  ao=np.ones(len(v))
  for radius in (2.5,6.,11.):
   tested=map_coordinates(grid,(v+n*radius).T,order=1,mode='nearest')
   ao-=.19*np.clip(1-tested/(self.s*radius),0,1)
  local=v*self.s+self.lo
  x,y,z=local.T
  broad=np.sin(14*x+7*z)*np.cos(17*z-8*y)
  grain=np.sin(126*x+17*np.cos(19*y))*np.cos(100*y+z*60)
  val=broad+.4*grain+.48*np.cos(39*y+15*np.sin(4*z)+33*x)
  p=origin+sz*(local+n*val[:,None]*rough)
  dye=paint(local,np.broadcast_to(np.array(c,dtype=float),v.shape).copy())
  dye*=np.clip((ao*(1+.092*val+.065*n[:,1])),.34,1.27)[:,None]
  uv=np.stack([x*.84+z*.52,y*.96+z*.32],1)
  patch(b,np.clip(dye,0,251),p,f,'hide',uv)
  block=parts['hide'][-1][0]
  block[1][:]=unit(n*.64+block[1]*.36)
  if blend:blend(block)
def iris(B,center,outward,size,amber,slit=True):
 # sculpted pigmented iris with radiating streaks, limbal rim, pupil and a corneal reflection
 normal=unit(A(outward,dtype=float));right=unit(np.cross([0.,1,0],normal));up=np.cross(normal,right)
 pts=[];cols=[];faces=[]
 for j in range(10):
  t=(j+.003)/9
  for k in range(56):
   a=k*pi/28
   u=t*cos(a);v=t*sin(a)
   p=center+size*(right*u+up*v+normal*(.32-.37*t*t))
   pts.append(p)
   brightness=(.79+.19*sin(29*a+.7*t)+.12*sin(13*a+7*t)+.14*cos(44*a))*(1-.75*t**7)
   col=color(amber,brightness)
   if (u/(.167 if slit else .45))**2+(v/(.78 if slit else .46))**2<1:col=(10,6,4)
   if j==9: col=(43,24,13)
   cols.append(col)
   if j:
    i=j*56+k;m=j*56+(k+1)%56
    faces.extend([[i-56,i,m],[i-56,m,m-56]])
 patch(B,cols,A(pts),faces,'wet')
 q=center+size*(.25*normal+.38*up-.25*right)
 ball(B,(250,245,210),q,A([1,.77,1])*size*.105,'glow',8)
def cranium(i,o,s,c):
 h='head'
 def xyz(x,y,z):return o+A([x,y,z])*s
 F=Field([-1.18,-.55,-.88],[1.18,1.21,2.13],.023)
 add=F.form
 wide=[1.06,.88,.81,1.1,.93,.81,1.02][i]
 long=[1.04,1.05,1.01,.95,1.,1.12,1.09][i]
 add([0,.105,.13],[.696*wide,[.53,.47,.393,.425,.431,.397,.54][i],.851],.12,ex=2.4)
 add([0,.114,.82],[.634*wide,[.42,.36,.313,.35,.32,.315,.43][i],.728],.156,slope=-.121,ex=2.54)
 add([0,.059,1.32],[.466*wide,.247,.43*long],.112,slope=-.064,ex=2.82)
 add([.51*wide,.064,.402],[.313,.311,.526],.099,mirror=True,twist=-.19)
 add([.55*wide,.295,.751],[.171,.119,.554],.104,slope=-.34,twist=-.307,mirror=True,ex=2.5)
 add([.57*wide,.405,.54],[.169,.133,.44],.081,mirror=True,slope=-.287,twist=-.13)
 add([.356*wide,.111,1.413],[.122,.146,.231],.087,mirror=True,twist=-.21)
 add([.16,.35,.972],[.153,.112,.48],.069,mirror=True,slope=-.24,twist=-.13)
 add([.622*wide,.151,.858],[.164,.129,.188],.038,True,mirror=True,slope=-.22)
 add([.376*wide,.178,1.551],[.07,.053,.105],.016,True,mirror=True,slope=-.169)
 # Interlocking raised crown shields. The low-headed constrictors retain a flatter profile.
 for row in range(6):
  z=.19+.145*row
  high=[.53,.47,.393,.425,.431,.397,.54][i]
  y=.101+high-.185*z*z
  add([0,y,z],[.17-.011*row,.058,.148],.019,slope=-.22,ex=2.48)
  add([.26,y-.038,z-.045],[.137,.059,.157],.012,slope=-.25,mirror=True,twist=-.32)
 if i in (0,6):
  add([0,.353,1.25],[.122,.163,.266],.044,slope=-.63)
 if i==3:add([.61,.126,.187],[.29,.302,.454],.08,mirror=True)
 # Malar folds wrapping the ocular socket. Recess the nasal cavity and cut individual channels.
 for j in range(5):
  a=.34*j
  add([(.557+.094*cos(a))*wide,.117-.158*sin(a),.75-.112*j],[.094,.069,.158],.022,mirror=True,slope=-.32,twist=-.32)
 for j in range(4):
  add([(.452-.032*j)*wide,.34-.016*j,.965+.098*j],[.023,.056,.127],.008,True,mirror=True,twist=-.29)
 add([.371*wide,.191,1.584],[.086,.076,.118],.012,True,mirror=True,slope=-.32)
 if i==6:
  for j in range(3):
   add([.32+.091*j,.483+.063*j,.66-.21*j],[.143,.198,.313],.037,mirror=True,slope=-.62,twist=-.44)
 if i==1:
  add([.44,.461,.417],[.19,.148,.54],.056,mirror=True,slope=-.45,twist=-.38)
 if i==4:
  add([0,.434,.853],[.149,.144,.428],.053,slope=-.43)
 # convex upper lips split into irregular labial shields with heat pits
 for k in range(12):
  z=.311+.108*k
  x=wide*(.763-.375*(k/11)**1.34)
  y=-.127-.053*cos(.27*k)
  add([x,y,z],[.096,.092,.081],.039,mirror=True,ex=2.7)
  if k>3:add([x+.07,y+.021,z],[.033,.029,.025],.009,True,mirror=True)
 for k in range(6):
  z=.14+k*.105
  add([.667*wide,.084+k*.021,z],[.092,.096,.31],.038,mirror=True,slope=-.29,twist=-.32)
 def paint(v,col):
  x,y,z=v.T;x=abs(x)
  orbit=np.exp(-((z-.857)/.254)**2-((y-.146)/.156)**2)*(x>.46*wide)
  belly=np.clip((-y-.051)*6,0,1)
  nostril=np.exp(-((z-1.545)/.098)**2-((y-.18)/.061)**2-((x-.36*wide)/.092)**2)
  scutes=.5+.5*np.sin(38*z+2*np.sin(x*48)+np.sin(17*y))
  col*=((.98+.195*scutes)*(1-.79*orbit)*(1-.93*nostril))[:,None]
  streak=np.exp(-((y-.132-.153*(z-.87))/.071)**2)*(z<.89)*(x>.45)
  edge=np.exp(-((y-.021-.153*(z-.87))/.037)**2)*(z<.92)*(x>.45)
  col*=1-.56*streak[:,None]
  col+=edge[:,None]*[58,49,24]
  col*=A([[1.12,1.02,.71],[1.04,1.01,.82],[1,.91,.8],[1.11,.9,.78],[1.17,1.06,.9],[.89,.83,.76],[1.1,1,.92]][i])
  # broken labial band and heat pit shadow
  band=np.exp(-((y+.115+.028*np.cos(19*z))/.048)**2)
  col+=band[:,None]*[39,32,19]
  col*=1-.32*(np.exp(-((y+.096)/.052)**2)*(.52+.48*np.cos(58*z)))[:,None]
  col+=belly[:,None]*[42,33,23]
  return col
 F.emit(h,c,o,s,paint,.0042)
 for e in (-1,1):
  x=.625*wide
  eye=xyz(e*x,.153,.867)
  ball(h,(23,13,9),eye,s*A([.123,.107,.134]),'wet')
  iris(h,eye+s*A([e*.111,.002,.038]),[e*.92,.028,.39],.089*s,(213,168,72) if i!=1 else (123,158,169))
  for arc in [-1,1]:
   pts=[]
   for a in np.linspace(-1,1,11):
    q=xyz(e*(x+.1-.059*a),.153-.023*a+arc*.082*np.sin((a+1)*pi/2),.874+.154*a)
    pts.append((*q,s*(.012+.014*(1-a*a))))
   loft(h,color(c,.94 if arc<0 else 1.24),pts,9,2)
  # Glazed tear line along lower eyelid
  line=[]
  for t in np.linspace(-1.,1.,15):
   pt=xyz(e*(x+.103-.059*t),.155-.023*t-.075*cos(t*pi/2),.873+.154*t)
   line.append((*pt,s*(.002+.006*(1-t*t))))
  loft(h,(109,86,57),line,7,2,'wet')
  # recessed lip tissue with individual sockets
  gum=[]
  for k in range(11):
   z=.36+k*.112;x=e*(.68-.313*(z-.36)**1.24)
   p=xyz(x,-.226+.061*(z-1),z)
   gum.append((*p,.052*s))
   ball(h,(119,58,51),p,s*A([.054,.043,.066]),'wet',9)
  loft(h,(101,40,46),gum,10,2,'wet')
  for k in range([5,4,1,2,3,0,6][i]):
   a=k/5
   tip(h,xyz(e*(.491-.227*a),.395+.076*a,.487+.51*a),s*A([.119*e,.121,-.286]),.088*s,color(c,r(1.,1.43)))

def generate_snakes():
 env=globals()
 code=(here/'elder.py').read_text(encoding='utf-8-sig').split('\nfor i in range(7):')[0]
 exec(code,env)
 global source
 # Replace the primary cranium and remove legacy eyeballs and separate cheek beads.
 a=source.index(' section(h,c,[(0,.08')
 z=source.index(' section(h,(83,30,40)',a)
 source=source[:a]+' cranium(style,o,s,c)\n'+source[z:]
 a=source.index('  # orbital rims')
 z=source.index('  if armored:',a)
 source=source[:a]+source[z:]
 a=source.index('  for k in range(11):\n   z=.39')
 z=source.index('  if style in (0,4,6):',a)
 source=source[:a]+source[z:]
 source=source.replace("+'Elder'","+'WyrmVI'").replace('rows=min(186','rows=min(143')
 source=source.replace("if armored:","if armored and style!=2:").replace("e*.46,.49-.13*k,-.99","e*.25,.26-.076*k,-1.23 if style in (1,6) else -.78").replace("1.85 if style==0 else 1.29,-.61","1.31 if style==0 else 1.14,-1.31")
 source=source.replace('  pts=surface(z,p,1+h)',"""  if not ventral:
   # Species-specific dorsal saddles with an offset flank stripe and pale margin
   wave=lo*[67,55,84,75,58,41,49][style]+.42*np.sin(119*lo)+.27*np.sin(3*a+17*lo)
   saddle=np.cos(wave+abs(a)*[1.42,2.31,1.2,2.42,1.36,2.87,1.9][style])
   edge=np.exp(-((saddle-.16)/.23)**2)
   stripe=np.exp(-((abs(a)-1.56-.19*np.sin(wave))/.16)**2)
   dye=dye*(.88+.14*np.sin(4*wave+a)+.13*np.cos(5*a)+.18*edge[:,None].ravel())[:,None]
   dye*=1-(saddle>.22)[:,None]*[.32,.2,.37,.26,.3,.52,.38][style]
   dye+=stripe[:,None]*A([42,34,19])
   shade=shade*(1-.18*np.exp(-((rr-.87)/.07)**2)+.13*np.exp(-((rr-.75)/.09)**2))[None,:]
  pts=surface(z,p,1+h)""")
 exec(compile(source,'build.py','exec'),env)
 for i in range(7):
  if len(sys.argv)>1 and str(i) not in sys.argv:continue
  wyrm(i)
  bake(here/('SK_'+names[i]+'WyrmVI.glb'))
if __name__=='__main__':generate_snakes()

def titan_sculpt(kind,base):
 ram=kind==2
 # Replace separate forehead, nose, cheeks, eyelids and lips with one field
 for m in ('hide','wet','glow'):
  keep=[]
  for block in parts[m]:
   (p,n,uv,rgb,j,w),f=block
   if np.all(j[:,0]==list(bones).index('head')) and (m=='glow' or (m=='hide' and len(p)>152) or (m=='wet' and p[:,1].mean()>2.596)):continue
   if m=='hide' and len(p)>282 and p[:,1].mean()<2.56 and not np.all(j[:,0]==list(bones).index('jaw')) and not any('snake' in list(bones)[idx] for idx in np.unique(j[:,0])):continue
   keep.append(block)
  parts[m]=keep
 F=Field([-.53,2.27,.02],[.53,3.31,1.2],.0114)
 a=F.form
 a([0,2.758,.476],[.331,.381,.329],.052)
 a([0,2.703,.73],[.212,.159,.161],.038,ex=2.58)
 a([0,2.659,.879],[.127,.093,.12],.031,slope=-.17)
 a([0,2.775,.823],[.057,.154,.086],.033,slope=-.31)
 a([.199,2.828,.774],[.126,.07,.185],.053,mirror=True,slope=-.5,twist=-.69)
 a([.227,2.568,.59],[.081,.153,.143],.037,mirror=True)
 a([.232,2.664,.705],[.103,.079,.134],.029,mirror=True,slope=-.195,twist=-.54)
 a([.142,2.597,.81],[.069,.079,.124],.026,mirror=True,twist=-.27)
 a([.226,2.917,.492],[.108,.21,.163],.051,mirror=True,twist=-.19)
 a([.157,2.735,.854],[.117,.073,.117],.013,True,mirror=True,slope=-.32,twist=-.43)
 a([.063,2.642,.977],[.039,.031,.046],.012,True,mirror=True,slope=.31)
 a([0,2.457,.756],[.196,.113,.197],.019,True)
 for k in range(4):
  a([.126,2.835+.042*k,.812-.036*k],[.112,.017,.069],.02,mirror=True,slope=-.4,twist=-.6)
 # Temporal ridges, flared nasal wings and asymmetrical healed tissue.
 for j in range(5):
  a([.27-.009*j,2.65+.031*j,.696+.021*j],[.07,.023,.116],.009,mirror=True,slope=-.44,twist=-.55)
 if kind==1:
  a([.093,2.684,.903],[.076,.083,.065],.016,mirror=True,twist=-.3)
  a([.048,2.885,.821],[.042,.178,.066],.018,mirror=True,slope=-.49)
 if ram:
  a([.12,2.702,.862],[.117,.089,.107],.039,mirror=True)
  for j in range(6):
   a([.187,2.855+.031*j,.687-.036*j],[.102,.047,.124],.013,mirror=True,twist=-.4)
 if kind==0:
  a([.22,2.881,.61],[.096,.267,.18],.019,mirror=True,slope=-.38)
 # Corrugator, nasolabial folds and malar grooves
 for j in range(3):
  a([.083+.052*j,2.789+.026*j,.824-.012*j],[.063,.042,.111],.023,mirror=True,slope=-.57,twist=-.35)
  a([.15+.027*j,2.6+.034*j,.865-.015*j],[.014,.016,.053],.005,True,mirror=True,slope=-.46)
 if kind==0:
  a([0,2.794,.882],[.032,.087,.083],.012,True)
  a([.26,2.682,.702],[.107,.082,.156],.042,mirror=True,twist=-.51)
 elif kind==1:
  a([.226,2.775,.704],[.125,.097,.193],.039,mirror=True,twist=-.71)
 else:
  a([.105,2.68,.91],[.085,.099,.104],.022,mirror=True)
  a([.073,2.66,.992],[.036,.039,.057],.012,True,mirror=True)
 def skin(p,c):
  x,y,z=p.T
  orbit=np.exp(-((abs(x)-.16)/.114)**2-((y-2.734)/.082)**2)*(z>.66)
  nose=np.exp(-((y-2.646)/.044)**2-((z-.959)/.067)**2)
  scars=np.exp(-((x-.207+(y-2.64)*.426)/.008)**2)*(x>0)*(z>.7)
  c=c*(.96+.084*np.sin(94*y+33*x+np.cos(43*z))+.043*np.cos(121*x-41*z))[:,None]
  c+=np.exp(-((y-2.61)/.045)**2)[:,None]*[18,4,3]
  return c*(1-.82*orbit-.75*nose)[:,None]+scars[:,None]*[47,7,6]
 F.emit('head',base,A([0.,0,0]),1.,skin,.00175)
 for e in [-1,1]:
  q=A([.159*e,2.73,.811])
  ball('head',(35,14,10),q,A([.071,.049,.056]),'wet')
  iris('head',q+[.007*e,0,.049],[.21*e,0,1],.034,(249,178,38) if ram else (255,73,21))
  for k in range(7):
   z=.887-.161*(k/7)**2
   ball('head',(96,37,35),(.021*e*(1+k),2.572-.036*k/7,z),(.027,.026,.023),'wet',8)
  for k in range(28 if ram else 12):
   x=r(.195,.323)*e
   tip('head',(x,2.673+r(-.066,.249),.69),(e*.11,-r(.113,.351),-.158),r(.018,.036),color(base,r(.43,.94)),m='hair')
  for k in range(5):
   tip('head',(e*(.054+.046*k),2.962,.615),(e*(.063+.042*k),.245+r(.04,.15),-.264),.067,color(base,1.43))
 # connect deltoids, triceps, knees and hocks to the trunk
 B=Field([-2.55,-.065,-.79],[2.55,3.1,1.27],.029)
 a=B.form
 a([0,1.303,-.068],[.374,.328,.319],.14)
 a([0,1.747,-.015],[.37,.557,.316],.11)
 a([0,2.267,.077],[.674,.503,.393],.122)
 a([0,2.563,.224],[.337,.303,.334],.116)
 a([.342,2.37,.303],[.349,.208,.187],.051,mirror=True,slope=.037)
 a([.592,2.414,.08],[.341,.348,.366],.082,mirror=True)
 a([.32,2.139,-.106],[.24,.376,.248],.09,mirror=True)
 for k in range(5):
  a([.123,2.144-k*.136,.316-k*.031],[.149,.078,.071],.025,mirror=True)
  a([.36-.03*k,2.128-.126*k,.215],[.093,.086,.114],.054,mirror=True,twist=-.54)
 # Assign smooth armature influence using distances to tapered muscle axes.
 lines=[]
 def segment(b,q,v,ra,rb):
  q=A(q);v=A(v)
  lines.append((b,q,v,ra,rb))
  for t in np.linspace(.04,.96,9):
   R=ra*(1-t)+rb*t
   a(q*(1-t)+v*t,[R*.94,R*.97,R],R*.166)
 segment('hips',[0,1.23,0],[0,1.68,0],.29,.27)
 segment('chest',[0,1.71,0],[0,2.44,.096],.28,.377)
 segment('neck',[0,2.48,.16],[0,2.68,.396],.218,.208)
 for e in (-1,1):
  L='R' if e>0 else 'L'
  j0,j1,j2=[bones[k+L][1] for k in ('armPrime','forePrime','clawPrime')]
  segment('chest',[0,2.377,.11],j0,.29,.248)
  segment('armPrime'+L,j0,j1,.286 if ram else .255,.158)
  segment('forePrime'+L,j1,j2,.17,.135)
  segment('clawPrime'+L,j2,j2+[0,-.081,.04],.147,.126)
  a(.44*j0+.56*j1+[0,.016,.106],[.203,.206,.158],.067)
  a(.72*j1+.28*j2+[0,.034,0],[.179,.182,.212],.071)
  p,q,r0=[bones[k+L][1] for k in ('thigh','calf','foot')]
  segment('thigh'+L,p,q,.295,.186)
  segment('calf'+L,q,[.807*e,.45,-.219],.167,.126)
  segment('calf'+L,[.807*e,.45,-.219],r0,.119,.1)
  segment('foot'+L,r0,[.92*e,.123,.143],.111,.112)
  a(.52*p+.48*q+[.046*e,.02,.043],[.301,.326,.271],.056)
 def weights(block):
  p=block[0];j=block[4];w=block[5]
  score=np.full((len(p),len(bones)),10.,dtype='f')
  for b,q,v,ra,rb in lines:
   d=v-q
   t=np.clip(np.sum((p-q)*d,1)/np.dot(d,d),0,1)
   gap=np.linalg.norm(p-q-t[:,None]*d,axis=1)-ra-t*(rb-ra)
   ix=list(bones).index(b)
   score[:,ix]=np.minimum(score[:,ix],gap)
  j[:]=np.argsort(score,axis=1)[:,:4]
  w[:]=np.exp(-28*np.take_along_axis(score,j,axis=1))
  w[:]/=w.sum(1,keepdims=True)
 def bruising(p,c):
  x,y,z=p.T
  ribs=np.cos(44*y+abs(x)*21)
  mottling=np.sin(z*45+np.sin(13*x)*6)+np.cos(18*y+12*x)
  return c*(.98+.122*ribs+.081*mottling)[:,None]
 B.emit('chest',base,A([0.,0,0]),1,bruising,.006,weights)
def generate_titans():
 env=globals()
 exec((here/'titans.py').read_text(encoding='utf-8-sig').split('for i in range(3):titan(i)')[0],env)
 global src0
 src0=src0.replace("finish(style,c,horn)","finish(style,c,horn)\n titan_sculpt(style,c)").replace("+'Crest'","+'WyrmVI'")
 exec(compile(src0,'build.py','exec'),env)
 for i,k in enumerate(['AbyssalDemon','HornedDemon','RamChimera']):
  if len(sys.argv)>1 and str(i+7) not in sys.argv:continue
  titan(i)
  bake(here/('SK_'+k+'WyrmVI.glb'))
if __name__=='__main__':generate_titans()
