"""Light Blade coiled predators. Run with Python, numpy and Pillow. Y up, Z forward."""
from pathlib import Path
here=Path(__file__).resolve().parent
src=(here.parent/'diremaw.py').read_text(encoding='utf-8-sig')
exec(src.split('loft([hips,sp,ch,ch],muscle')[0])
codec='nodes=[];views='+src.split('nodes=[];views=')[1].split('if enhanced or kin:')[0]
codec=codec.replace("mat.update(emissiveFactor=[1,.65,.22])","mat.update(emissiveFactor=shine);pbr.update(baseColorFactor=[*shine,1])")
codec=codec.replace('if m=="steel":pbr.pop','if m=="steel":pbr.pop')
save='js=json.dumps'+src.split('js=json.dumps')[1]
kin=True
wild=winter=animal=enhanced=False
tan=(223,198,149); coal=(23,15,18);red=(138,48,53)
def color(c,f):return np.clip(A(c)*f,0,250)
def ball(b,c,p,s,m='hide',n=18):
 x,y,z=p;a,h,d=s
 loft(b,c,[(x,y,z+d*np.sin(t),a*np.cos(t),h*np.cos(t)) for t in np.linspace(-pi/2,pi/2,11)],n,1,m,.008)
def tip(b,p,v,w,c=tan,bend=(0,0,-.25),m='bone'):
 spur(b,p,v,w,c,10,m,bend)
def motion(title,seconds,attack):
 sam=[];channels=[]
 times=np.linspace(0,seconds,int(seconds*24)+1)
 t=times/seconds
 srcTime=write(times,bounds=True)
 for i,(name,(parent,loc)) in enumerate(bones.items()):
  if not parent:continue
  wave=np.sin(2*pi*t)
  snap=np.sin(pi*t)**6*np.tanh(13*(.53-t))
  pitch=yaw=roll=0*wave
  if name.startswith('ring'):
   j=int(name[4:])
   yaw=.011*np.sin(2*pi*t-j*.54)
   if j>15:pitch=.008*wave+(.045*snap if attack else 0)
  elif name=='jaw':pitch=.085*wave+(.29*snap if attack else 0)
  elif name=='head':pitch=.048*wave+(.31*snap if attack else 0);yaw=.11*np.sin(2*pi*t+.84)
  elif name=='tongue':pitch=.17*np.sin(12*pi*t)
  elif name.startswith('arm'):roll=(1 if name.endswith('R') else -1)*(.055*wave+(.39*snap if attack else 0));pitch=.1*wave
  elif name.startswith('wing'):yaw=(1 if name.endswith('R') else -1)*(.19*wave+(.4*snap if attack else 0))
  elif name.startswith(('chest','neck','hips')):pitch=.035*wave+(.17*snap if attack else 0)
  elif name.startswith(('tail','snake')):yaw=.12*np.sin(2*pi*t+i)
  else:continue
  xyz=np.stack([pitch,yaw,roll],1)
  a=np.linalg.norm(xyz,axis=1,keepdims=True)
  q=np.hstack((xyz*np.sinc(a/(2*pi))*.5,np.cos(a*.5)))
  sam.append(dict(input=srcTime,output=write(q),interpolation='LINEAR'))
  channels.append(dict(sampler=len(sam)-1,target=dict(node=i,path='rotation')))
 return dict(name=title,samplers=sam,channels=channels)
def export(name):
 global model
 model='SK_'+name
 exec(codec,globals())
 doc['animations']=[motion(name+'_Survey',4,False),motion(name+'_Strike',1.25,True)]
 doc['buffers'][0]['byteLength']=len(buf)
 exec(save,globals())
 print(model,len(buf),flush=True)
def patch(b,c,pts,faces,m='hide',uv=None,lighting=None):
 pts=A(pts);f=A(faces).reshape(-1,3)
 ns=np.zeros_like(pts,dtype=float)
 p,q,z=pts[f].transpose(1,0,2);nn=np.cross(q-p,z-p)
 for i in range(3):np.add.at(ns,f[:,i],nn)
 ns=unit(ns)
 j=np.zeros((len(pts),4),'H');w=np.zeros_like(j,'f')
 if isinstance(b,str):j[:,0]=list(bones).index(b);w[:,0]=1
 else:
  idx=np.clip(A(b),0,24.9999);k=idx.astype(int)
  j[:,0]=k+1;j[:,1]=k+2;w[:,1]=idx-k;w[:,0]=1-w[:,1]
 col=np.broadcast_to((A(c)/255)**2.2,(len(pts),3))
 if lighting is not None:col=col*A(lighting)[:,None]
 parts.setdefault(m,[]).append(([pts,ns,pts[:,[0,1]] if uv is None else uv,np.clip(col,0,1),j,w],f))
def spline(data,t):
 t=np.clip(t,0,1)*(len(data)-1);i=np.minimum(t.astype(int),len(data)-2);u=(t-i)[...,None]
 a,b,c,d=[data[np.clip(i+j,0,len(data)-1)] for j in (-1,0,1,2)]
 return b+.5*u*((c-a)+u*((2*a-5*b+4*c-d)+u*(3*(b-c)+d-a)))
def coil(data,base,belly,spiny,style):
 curve=spline(A(data),np.linspace(0,1,1200))
 run=np.r_[0,np.cumsum(np.linalg.norm(np.diff(curve[:,:3],axis=0),axis=1))]
 def sample(t):return np.stack([np.interp(t,run/run[-1],x) for x in curve.T],-1)
 t=np.linspace(0,1,501)
 path=sample(t);axis=unit(np.gradient(path[:,:3],axis=0))
 side=unit(np.cross(A([0,1,0]),axis[0]))
 sides=[]
 for v in axis:
  side=unit(side-v*np.dot(side,v));sides.append(side)
 sides=A(sides);up=np.cross(axis,sides)
 # rotate frame smoothly so throat scales face the viewer
 turn=np.unwrap(np.arctan2(sides[:,1],up[:,1]))
 turn=np.interp(t,t[::10],turn[::10])
 turn=np.where(t<.68,turn,np.interp(t,[.68,1],[turn[340],turn[340]+np.arctan2(-sides[-1,2],-up[-1,2])-2*pi*round((np.arctan2(-sides[-1,2],-up[-1,2]))/(2*pi))]))
 # use world up on coils, align dorsal crest to back on raised neck
 if style not in (1,2,5):
  end=np.arctan2(-sides[-1,2],-up[-1,2])
  turn[330:]=np.linspace(turn[330],end+2*pi*round((turn[330]-end)/(2*pi)),171)
 if style==2:turn=np.zeros_like(t)
 def surface(t,a,lift):
  k=np.rint(np.clip(t,0,1)*500).astype(int);p=sample(t)
  phi=(a+turn[k])[...,None]
  return p[...,:3]+(np.cos(phi)*up[k]+np.sin(phi)*sides[k])*(p[...,3]*lift)[...,None]
 for i,p in enumerate(sample(np.linspace(0,1,26))):bone('ring'+str(i),'root' if not i else 'ring'+str(i-1),*p[:3])
 bone('head','ring25',*data[-1][:3])
 def grid(rows,n):
  x=np.arange((rows+1)*(n+1)).reshape(rows+1,n+1)[:-1,:-1].ravel()[:,None]
  return (x+A([0,n+1,1,1,n+1,n+2])).reshape(-1,3)
 T,P=np.meshgrid(np.linspace(0,1,251),np.linspace(0,2*pi,41),indexing='ij')
 T=T.ravel();P=P.ravel()
 patch(T*25,color(base,.56),surface(T,P,1.),grid(250,40),'hide',np.stack([P*.45,T*16],1))
 # Adaptive rows of keeled scutes, each overlaps its predecessor.
 density=1/np.maximum(.065,path[:,3]*.47)
 dist=np.cumsum(density)*run[-1]/500
 rows=min(186,int(dist[-1]));ts=np.interp(np.linspace(0,dist[-1],rows+1),dist,t)
 for ventral in (False,True):
  count=1 if ventral else (26 if style in (3,5) else 20)
  ii,jj=np.indices((rows,count));ii=ii.ravel();jj=jj.ravel()
  lo=ts[ii];dt=ts[ii+1]-lo
  a=np.full_like(lo,pi) if ventral else (jj-(count-1)*.5)*4.95/count
  a+=np.sin(lo*26)*.022
  width=(.72 if ventral else 3.2/count)
  if not ventral:lo=lo+.47*(jj%2)*dt
  rr,cc=np.meshgrid(np.linspace(0,1,6),np.linspace(-1,1,7),indexing='ij')
  rr=rr.ravel();cc=cc.ravel()
  arc=(1-cc**2)
  h=(.018+.067*np.sin(rr*pi)*arc) if ventral else (.012+np.sin(pi*rr)**.7*(.082*arc+.076*(1-abs(cc))**4))
  z=lo[:,None]+dt[:,None]*(rr*1.38-.24-(.15 if ventral else .45)*arc*(1-rr))
  p=a[:,None]+width*cc
  f=(grid(5,6)[None]+42*np.arange(len(a))[:,None,None]).reshape(-1,3)
  shade=(.48+.54*arc+.34*np.sin(rr*pi))[None,:]*np.random.default_rng(57).uniform(.78,1.12,(len(a),1))
  dye=np.broadcast_to(A(belly if ventral else base),(len(a),3)).astype(float).copy()
  if not ventral:
   pattern=np.cos(38*lo+1.7*np.sin(a*3))+np.sin(66*lo+2*np.cos(a*4))*.55
   if style==5:dye[pattern>.02]=[48,47,30];dye[pattern>1.1]=[159,135,78]
   elif style==3:dye[pattern>.46]=[61,99,24];dye[pattern<-.8]=[165,184,47]
   else:dye*=1+.17*pattern[:,None]
  pts=surface(z,p,1+h)
  patch(z.ravel()*25,np.repeat(dye,42,0),pts.reshape(-1,3),f,'bone' if ventral else 'hide',np.stack([p.ravel(),z.ravel()*15],1),shade.ravel())
 if spiny:
  for j in range(8,rows,2):
   t0=ts[j];rad=sample(t0)[3];k=int(t0*500)
   for a in ([0,-.64,.64] if style in (1,6) else [0]):
    p=surface(t0,a,.95);v=p-sample(t0)[:3]
    tip('ring'+str(round(t0*25)),p,v*spiny*(1 if not a else .59)-axis[k]*rad*.84,rad*.24,color(base,1.39),(.02,.28,.01))
 return A(data[-1][:3])

def serpent_face(o,s,c,under,style):
 armored=style not in (3,5,7)
 gape=[.84,.16,.12,.69,.87,.065,.9,.58][style]
 h='head';j='jaw'
 def P(x,y,z):return o+A([x,y,z])*s
 def lower(x,y,z):return P(x,-.19+y*cos(gape)-z*sin(gape),.09+z*cos(gape)+y*sin(gape))
 bone(j,h,*lower(0,0,0));bone('tongue',j,*lower(0,.02,1.08))
 def section(b,dye,points,m='hide',f=P):
  loft(b,dye,[(*f(x,y,z),w*s,d*s) for x,y,z,w,d in points],26,3,m,.019)
 section(h,c,[(0,.08,-.64,0,0),(0,.08,-.17,.65,.56),(0,.1,.29,.83,.55),(0,.13,.75,.71,.44),(0,.095,1.21,.54,.33),(0,.06,1.58,.42,.24),(0,.035,1.73,0,0)])
 section(h,(83,30,40),[(0,-.18,.03,0,0),(0,-.235,.5,.64,.12),(0,-.215,1.24,.48,.08),(0,-.143,1.63,0,0)],'wet')
 section(j,under,[(0,-.08,-.24,0,0),(0,-.19,.12,.72,.27),(0,-.20,.81,.55,.18),(0,-.15,1.38,.39,.116),(0,-.118,1.59,0,0)],'hide',lower)
 section(j,(111,35,45),[(0,-.02,.06,0,0),(0,-.026,.49,.6,.09),(0,-.035,1.23,.42,.06),(0,-.04,1.54,0,0)],'wet',lower)
 for e in (-1,1):
  # orbital rims, gold sclera and vertical slit
  for x,y,z,w,d,l,dye,m in [(.654,.211,.81,.13,.167,.238,coal,'wet'),(.719,.212,.88,.086,.102,.132,(249,169,46),'glow'),(.8,.214,.913,.019,.089,.031,(12,6,4),'wet'),(.335,.204,1.506,.059,.057,.088,(18,13,13),'wet')]:
   ball(h,dye,P(e*x,y,z),A([w,d,l])*s,m)
  section(h,color(c,1.22),[(e*.41,.28,1.46,0,0),(e*.56,.28,1.1,.12,.101),(e*.7,.389,.69,.19,.143),(e*.65,.47,.31,.2,.166),(e*.63,.45,-.38,0,0)])
  for k in range(4):
   section(h,color(c,1.12+.12*k),[(e*.5,-.1+.09*k,1.29-.22*k,0,0),(e*.66,-.09+.076*k,.81-.22*k,.081,.085),(e*.81,-.12+.14*k,.39-.19*k,.115,.111),(e*(.85+.05*k),-.12+.15*k,-.24-.096*k,0,0)])
  if armored:
   for k in range(5):
    tip(h,P(e*(.54+.041*k),.42-k*.115,.29-.067*k),s*A([e*.46,.49-.13*k,-.99]),s*(.17-.009*k),color(c,1.57),(.04*e,-.17,.03))
   if style in (0,6):
    section(h,color(c,1.56),[(e*.39,.18,.68,0,0),(e*.5,.51,.46,.22,.22),(e*.68,.87,.13,.159,.159),(e*.85,1.08,-.2,.117,.117),(e*.97,1.48,-.37,0,0)],'bone')
  for k in range(11):
   z=.36+k*.112;x=e*(.68-.313*(z-.36)**1.24)
   y=-.24+.086*(z-1)
   if k==9 and gape>.3:
    section(h,tan,[(x,y+.14,z,0,0),(x,y+.04,z,.078,.103),(x,y-.22,z+.076,.067,.065),(x,y-.47,z+.068,.036,.039),(x,y-.64,z-.045,0,0)],'bone')
   else:tip(h,P(x,y+.11,z),s*A([-.03*e,-r(.18,.31),-.054]),s*.045,tan)
   tip(j,lower(x*.91,-.1,z-.1),s*A([-.025*e,.17,.068]),s*.041,tan)
  if gape>.3:
   section(j,red,[(e*.49,0,.01,0,0),(e*.56,-.086,.19,.068,.18),(e*.59,-.17,.48,0,0)],'wet',lower)
 for k in range(6):
  z=.21*k
  tip(h,P(0,.48-.022*k,z),s*A([0,.34-.036*k,-.59]),s*(.16-.012*k),color(c,1.41))
 if style in (3,4,5,7):
  for e in (-1,1):
   section('tongue',(120,32,40),[(0,.01,.98,0,0),(0,.03,1.47,.043,.035),(0,.08,1.86,.024,.024),(e*.116,.12,2.29,0,0)],'wet',lower)
names=['HornedRootcoil','ObsidianRootcoil','BronzeTreeConstrictor','EmeraldViper','GoldenRootcoil','MottledLanternPython','Dragon']
colors=[((94,105,78),(193,180,141)),((53,48,67),(94,91,109)),((125,77,56),(169,119,77)),((125,156,35),(190,191,79)),((138,98,63),(220,183,116)),((122,112,69),(182,167,118)),((80,64,76),(146,119,110))]
def wyrm(i):
 global shine
 parts.clear();bones.clear();bone('root',None,0,0,0)
 shine=[1,.31,.024] if i!=1 else [.63,.71,.82]
 body,belly=colors[i];dragon=i==6
 if i==2:
  data=[(1.03*sin(a),.033+.23*a,1.03*cos(a),min(.34,.032+a*.19)) for a in np.linspace(0,pi*3.5,32)]
  data.extend([(-.93,2.69,.68,.31),(-.71,2.57,1.27,.31),(-.63,2.52,1.75,.33)])
 elif i in (1,5):
  data=[(-2,.03,-2,.016),(-2.62,.34,-.78,.27),(-2.02,.48,.58,.41),(-.86,.52,.31,.47),(-.31,.63,-1.59,.5),(1.36,.53,-1.93,.52),(1.95,.58,-.62,.5),(1.56,.55,.47,.48),(.56,.87,1.1,.43),(.03,1.55,1.7,.41),(.18,1.57,2.24,.38)]
  if i==5:data=[(x,y*.74 if y>1 else y,z,w) for x,y,z,w in data]
 else:
  data=[(-3.35,.08,.21,.018),(-3.48,.28,-.97,.18),(-2.47,.34,-2.26,.285)]
  for a in np.linspace(-2.35,4.96,25):
   rad=2.71-.226*(a+2.35)
   data.append((rad*sin(a),min(.59,.35+.068*(a+2.35)),rad*cos(a),min(.524,.275+.059*(a+2.35))))
  data.extend([(-.65,.81,.66,.47),(.19,1.17,.96,.439),(.69,1.84,.63,.39),(.63,2.46,.19,.35),(.26,2.91,.14,.344),(-.097,3.15,.54,.342),(-.18,3.16,1.04,.362)])
  if i==3:data=[(x,y*.73 if y>1 else y,z,w*.79) for x,y,z,w in data]
  if dragon:data=[(x*1.22,y*1.33,z*1.25,w*1.31) for x,y,z,w in data]
 o=coil(data,body,belly,[.94,1.41,.29,0,.66,0,1.08][i],i)
 serpent_face(o,data[-1][-1]*1.52,body,belly,i)
 if dragon:dragon_arms()
 export(names[i])
if __name__=='__main__':
 for i in range(6):
  if len(sys.argv)==1 or str(i) in sys.argv:wyrm(i)
def talon(b,p,s,e,c,horn):
 for k in range(4):
  q=p+A([e*(k-1.5)*.109,0,.01])*s
  v=A([e*(k-1.3)*.086,-(.29-.023*abs(k-1)),.235+.074*cos(k)])*s
  loft(b,c,[(*q,0),(*(q+v*.3),s*.073),(*(q+v*.74+[0,.043*s,.07*s]),.053*s),(*(q+v),.041*s),(*(q+v*1.12),0)],10,3)
  tip(b,q+v*.81,s*A([-.029*e,-.192,-.073]),s*.05,horn,(0,0,-.65))
  tip(b,q+[0,0,.027*s],s*A([.02*e,.014,.102]),s*.048,horn)
 tip(b,p+[-e*.155*s,.028,0],s*A([-e*.231,-.199,.298]),s*.088,horn,(.31*e,-.45,0))
def limb(start,end,e,side,parent,c,horn,sz=1):
 a=A(start);w=A(end);L='R' if e>0 else 'L'
 elbow=(a+w)*.5+A([.24*e,-.14,-.43])*sz
 b=bone('arm'+side+L,parent,*a);f=bone('fore'+side+L,b,*elbow);p=bone('claw'+side+L,f,*w)
 for B,j,k,radius in [(b,a,elbow,.287),(f,elbow,w,.206)]:
  v=k-j
  loft(B,c,[(*(j+t*v),sz*radius*h,sz*radius*h*.87) for t,h in [(-.28,0),(-.1,.81),(.06,1.14),(.33,1.02),(.65,.93),(.87,.64),(1,.52),(1.16,0)]],22,4)
  for m in range(7):
   d=A([e*.56,cos(m*.94),sin(m*.94)])*radius*sz
   stripe(B,color(c,r(.78,1.36)),j+d*.84,k+d*.42,.071*sz,.68)
  for m in range(5):
   t=.18+m*.142
   tip(B,j+t*v+A([e*.57,.26,-.26])*radius*sz,A([.128*e,.225,-.186])*sz*(1.5-.22*m),.098*sz,horn)
 ball(p,c,w,A([.23,.19,.162])*sz)
 talon(p,w,sz,e,c,horn)
def dragon_arms():
 c=(69,57,74);horn=(151,126,97)
 o=bones['head'][1]
 for e in (-1,1):
  for k,(idx,sz) in enumerate([(22,1.17),(20,.85)]):
   center=bones['ring'+str(idx)][1]
   limb(center+[.24*e,0,0],center+[e*1.58*sz,.18-k*.59,1.04],e,str(k),'ring'+str(idx),c,horn,sz)
  for k in range(5):
   q=o+[.38*e,.13-.076*k,.14]
   tip('head',q,[e*(.51+.053*k),.31-.086*k,-.95],.13,color(c,1.68))
  for k in range(11,24):
   q=bones['ring'+str(k)][1]
   tip('ring'+str(k),q+[e*.39,0,0],[e*.17,-.28,-.24],.073,(237,73,27),m='glow')
 ball('head',(246,92,208),o+[0,-.29,.234],[.18,.162,.166],'glow')
def sail(e,c):
 b=bone('wing'+('R' if e>0 else 'L'),'chest',e*.46,2.47,-.29)
 pts=A([[.33,2.38,-.16],[.68,2.35,-.65],[1.24,2.39,-.96],[1.78,2.29,-.93],[2.29,2.03,-.75],[2.71,1.71,-.47]])
 pts[:,0]*=e
 top=A([1.47*e,3.87,-.92])
 loft(b,c,[(.32*e,2.24,-.09,0),(.76*e,2.68,-.61,.157),(1.01*e,3.36,-.92,.124),(*top,.117),(2.21*e,3.63,-.69,.068),(2.89*e,3.35,-.41,0)],16,4)
 tip(b,top,[.09*e,.35,-.05],.081,tan)
 for i,q in enumerate(pts):
  stripe(b,c,top,q,.071 if i!=0 else .135)
  tip(b,q,[.02*e,-.239,.046],.054,tan)
  if not i:continue
  verts=[];faces=[];rgb=[];uv=[]
  for j in range(21):
   t=.021+.979*j/20
   for k in range(13):
    u=k/12;rim=pts[i-1]*(1-u)+q*u
    bulge=sin(pi*u)
    v=top*(1-t)+t*rim+[0,.26*bulge*t**4,-.16*bulge*sin(t*pi)]
    v[1]+=r(-.086,.055)*t**14*bulge
    verts.append(v);uv.append([u*.6,t*1.63])
    rgb.append(color((126,38,51),(.42+.58*bulge)*r(.74,1.1)))
    if j and k:
     n=j*13+k
     if j<18 or k<2 or k>10 or r(0,1)>.13:faces.extend([[n-14,n-1,n],[n-14,n,n-13]])
  for rev in [1,-1]:
   patch(b,rgb,A(verts)+[0,0,.002*rev],A(faces)[:,::rev],'hide',A(uv))
  for k in range(5):
   u=r(.1,.86);rim=pts[i-1]*(1-u)+q*u
   stripe(b,(71,21,31),top*.68+rim*.32,rim+[0,.26*sin(pi*u),0],.012)
def titan(style):
 global shine
 random.seed(796+style);parts.clear();bones.clear()
 ram=style==2;wings=style==0
 shine=[1,.53,.042] if ram else [1,.043,.006]
 c=[(83,55,66),(70,65,75),(105,87,65)][style]
 dark=color(c,.55);horn=(141,121,86) if ram else (133,113,95)
 bone('root',None,0,0,0);hp=bone('hips','root',0,1.27,-.09);ch=bone('chest',hp,0,1.78,.05)
 neck=bone('neck',ch,0,2.56,.26);h=bone('head',neck,0,2.67,.49);jaw=bone('jaw',h,0,2.54,.61)
 loft([hp,ch,ch],c,[(0,.99,-.06,0),(0,1.31,-.09,.386,.34),(0,1.66,-.06,.342,.301),(0,2.04,.03,.53,.344),(0,2.35,.11,.704,.41),(0,2.58,.19,.59,.324),(0,2.76,.291,.362,.31),(0,2.86,.47,0)],36,5)
 ball(h,c,(0,2.704,.51),(.378,.395,.356))
 ball(h,dark,(0,2.656,.799),(.233,.123,.189))
 ball(h,(49,12,22),(0,2.47,.677),(.229,.21,.154),'wet')
 ball(jaw,c,(0,2.259,.726),(.239,.108,.193))
 ball(jaw,(137,48,54),(0,2.324,.759),(.178,.068,.138),'wet')
 for e in (-1,1):
  L='R' if e>0 else 'L'
  thigh=bone('thigh'+L,hp,.23*e,1.29,0)
  calf=bone('calf'+L,thigh,.676*e,.773,.279)
  foot=bone('foot'+L,calf,.894*e,.192,-.14)
  loft([thigh,thigh,calf,calf,foot],c,[(.14*e,1.46,-.15,0),(.32*e,1.27,0,.312),(.5*e,1.11,.176,.316),(.669*e,.82,.263,.221),(.764*e,.576,-.035,.169),(.843*e,.425,-.22,.118),(.908*e,.203,-.082,.132),(.91*e,.057,.151,0)],22,4)
  ball(foot,dark,(.926*e,.134,.019),(.233,.129,.306))
  for k in range(4):
   x=(.69+.127*k)*e
   stripe(foot,c,(x,.15,.013),(x+.066*e,.059,.389),.083)
   tip(foot,(x+.042*e,.101,.261),(.051*e,-.081,.237),.068,horn,(0,-.42,0))
  stripe(thigh,color(c,1.17),(.225*e,1.394,.092),(.694*e,.767,.441),.174)
  stripe(calf,dark,(.693*e,.877,.421),(.934*e,.237,.07),.097)
  # pectorals, external obliques, interlocking ribs and shoulder mass
  stripe(ch,color(c,1.16),(.013*e,2.34,.426),(.691*e,2.479,.323),.221,.69,n=24)
  for k in range(5):
   y=2.17-.141*k
   stripe(ch,color(c,1.14),(.014*e,y,.368-.043*k),(.279*e,y+.042,.301-.032*k),.09,.81)
   stripe(ch,color(c,.88),(.196*e,y,.308-.036*k),((.57-.055*k)*e,y+.16,.101),.079,.83)
  ball(ch,c,(.657*e,2.407,.16),(.316,.293,.341))
  limb([.68*e,2.46,.151],[(1.26 if ram else 1.556)*e,1.07 if ram else 1.66,.831],e,'Prime',ch,c,horn,1.44 if ram else 1.21)
  for k in range(7):
   tip(ch,((.32+.084*k)*e,2.613-.009*k,.11),(.25*e,.32+.169*sin(k),-.281),.131,horn if k%3==0 else dark)
  if wings:sail(e,c)
  # temples, inset eyes, individual fangs
  ball(h,coal,(.177*e,2.743,.796),(.126,.094,.067),'wet')
  ball(h,(244,137,28),(.162*e,2.736,.859),(.059,.039,.026),'glow')
  stripe(h,c,(.019*e,2.755,.87),(.38*e,2.936,.587),.119,.83)
  stripe(h,c,(.278*e,2.42,.671),(.328*e,2.778,.605),.094)
  ball(h,coal,(.089*e,2.656,.969),(.034,.036,.022),'wet')
  for k in range(8):
   x=e*(.023+.024*k);z=.937-.144*(k/8)**2
   tip(h,(x,2.609,z),(-e*.012,-(.218 if k==5 else r(.085,.153)),.011),.027 if k!=5 else .042,tan)
   tip(jaw,(x,2.296,z-.074),(-e*.012,.178 if k==6 else r(.079,.133),.038),.027,tan)
  if ram:
   curve=[(.156,2.91,.56,0),(.327,3.134,.473,.178),(.634,3.189,.405,.168),(.896,2.95,.464,.136),(.89,2.674,.661,.106),(.728,2.551,.762,.075),(.596,2.707,.812,0)]
  else:
   curve=[(.11,2.829,.446,0),(.241,2.98,.491,.142),(.526 if wings else .306,3.21,.326,.124),(.526 if wings else .258,3.443,.212,.071),(.284 if wings else .372,3.728,.34,0)]
  loft(h,horn,[(e*x,y,z,w) for x,y,z,w in curve],22,11,'bone',.034)
  for k in range(4):
   tip(h,(e*.21,2.653+.079*k,.541),(e*.353,.062+.073*k,-.17),.079,dark)
  for k in range(78 if ram else 22):
   a=r(0,pi);x=e*r(.18,.48);y=r(2.38,2.81);z=.44+.154*sin(a)
   tip(neck,(x,y,z),(e*r(-.116,.127),-r(.183,.52),r(-.045,.141)),r(.039,.083),color(dark,r(.73,1.46)),(.13*e,.01,.17),'hair')
  if ram:
   for k in range(36):
    x=r(.42,.93);z=r(-.191,.308)
    tip(ch,(e*x,2.6,z),(e*.133,r(.08,.22),-.11),.067,(65,78,39),m='hair')
  else:
   for k in range(8):
    x=r(.023,.377)*e
    tip(hp,(x,1.456,.165),(e*.07,-r(.344,.858),.29),.137,dark,m='hair')
  if wings:
   for k in range(5):
    stripe(ch,(230,43,22),(0,2.083+k*.064,.416),(.236*e,2.173+k*.056,.488),.012,m='glow')
 if style==1:
  prev=hp
  trail=[(0,1.286,-.184),(.326,1.025,-.974),(.97,.912,-1.526),(1.858,1.047,-1.779),(2.355,1.655,-1.433),(2.23,2.124,-.93),(1.874,2.213,-.631)]
  for k,p in enumerate(trail):
   prev=bone('tail'+str(k),prev,*p)
   tip(prev,p,[.04,.186,0],.061,horn)
  loft(['tail'+str(k) for k in range(len(trail))],c,[(*p,.16*(1-k/6)) for k,p in enumerate(trail)],18,6)
 if ram:
  b=bone('snakeCoil',ch,.253,1.73,.156)
  loft(b,(69,95,43),[(-.16,1.56,-.29,0),(-.46,1.48,-.013,.111),(-.31,1.46,.284,.12),(.264,1.531,.339,.124),(.514,1.636,.032,.125),(.593,1.841,.103,.116),(.489,1.926,.449,.105),(.337,1.892,.766,.111),(.271,1.885,.938,0)],18,4)
  ball(b,(73,97,44),(.276,1.889,.931),(.16,.119,.25))
  for e in (-1,1):
   ball(b,tan,(.395 if e>0 else .157,1.913,1.033),(.035,.035,.031),'glow')
   tip(b,(.274+e*.059,1.836,1.111),(0,-.105,.017),.019,tan)
 export(['AbyssalDemon','HornedDemon','RamChimera'][style])
if __name__=='__main__':
 if len(sys.argv)==1 or '6' in sys.argv:wyrm(6)
 for i in range(3):
  if len(sys.argv)==1 or str(i+7) in sys.argv:titan(i)
