"""Add in-place follow-up motions to each current Crest rig before UE import."""
import numpy as np,struct,json,math
from pathlib import Path
def bake(f):
 raw=f.read_bytes();jlen=int.from_bytes(raw[12:16],'little')
 g=json.loads(raw[20:20+jlen])
 start=20+jlen+8
 if len(g['animations'])>2:return
 buf=bytearray(raw[start:])
 def put(x):
  x=x.astype('<f4')
  assert np.isfinite(x).all()
  a=dict(bufferView=len(g['bufferViews']),count=len(x),componentType=5126,type='SCALAR' if x.ndim==1 else 'VEC4' if x.shape[-1]==4 else 'VEC3')
  if x.ndim==1:a.update(min=[float(x.min())],max=[float(x.max())])
  g['accessors'].append(a);g['bufferViews'].append(dict(buffer=0,byteOffset=len(buf),byteLength=x.nbytes))
  buf.extend(x.tobytes())
  return len(g['accessors'])-1
 joints=[g['nodes'][j] for j in g['skins'][0]['joints']]
 titan=any(n['name']=='hips' for n in joints)
 for title,frames in ([('Walk',32),('Run',20)] if titan else [('Ripple',54),('Coil',42)])+[('Lunge',26),('Bite',20),('Stagger',24),('Fall',46)]:
  times=np.arange(frames+1)/24
  t=times/times[-1];u=t*np.pi
  sam=[];ch=[];ti=put(times)
  def link(j,key,x):
   ch.append(dict(sampler=len(sam),target=dict(node=j,path=key)))
   sam.append(dict(input=ti,output=put(x),interpolation='LINEAR'))
  loop=title in ['Walk','Run','Ripple','Coil']
  fast=title in ['Run','Coil']
  fall=title=='Fall'
  bite=title=='Bite'
  stagger=title=='Stagger'
  wind=np.sin(2*u)
  impulse=np.sin(u)**3*np.tanh(15*(t-.37))
  weight=np.clip((t-.18)*1.61,0,1)
  weight=weight**2*(3-2*weight)
  pulse=weight if fall else -np.sin(u)**4 if stagger else impulse
  for i,n in enumerate(joints):
   name=n['name']
   pitch=yaw=roll=t*0
   side=1 if name.endswith('R') else -1
   if name=='hips':
    pos=np.tile(n['translation'],(len(t),1))
    if loop:
     pos[:,0]+=.052*wind
     pos[:,1]+=(.064 if fast else .035)*(1-np.cos(4*u))
     yaw=.117*wind
    elif fall:
     pitch=1.27*weight;pos[:,1]-=.78*weight;pos[:,2]+=.41*weight
    else:
     pos[:,2]+=(.39 if title=='Lunge' else .132)*pulse
     pos[:,1]-=.094*abs(pulse)
    link(i,'translation',pos)
   elif name.startswith('ring'):
    k=int(name[4:])
    if k<5:continue
    if loop:
     yaw=(.011 if fast else .006)*np.sin(u*2-k*.51)
     pitch=.01*np.sin(2*u-k*.68) if k>=21 else t*0
    elif k>=20:
     pitch=(.194 if fall else .09 if bite else .13)*pulse
     yaw=side*.037*weight if fall else .031*pulse
   elif name=='head':
    pitch=.068*wind if loop else (.19 if fall else .308)*pulse
    yaw=.109*wind if loop else .223*pulse
   elif name=='jaw':
    pitch=.045*wind if loop else -.26*weight if fall else .241*np.sin(u)**2-(.56 if bite and 'Python' not in f.name and 'Bronze' not in f.name and 'Obsidian' not in f.name else .19)*np.exp(-((t-.64)/.12)**2)
   elif name=='tongue':pitch=.112*np.sin(u*10)
   elif name.startswith(('thigh','calf','foot')):
    if loop:
     m=.48 if fast else .295
     swing=side*wind;flex=np.maximum(0,-side*np.cos(2*u))
     pitch=m*swing if name.startswith('thigh') else .94*m*flex if name.startswith('calf') else -m*(swing+.77*flex)
    elif fall:pitch=(-1.34 if name.startswith('thigh') else .334)*weight
   elif name.startswith('arm'):
    pitch=-side*wind*(.49 if fast else .29) if loop else (.47 if fall else -.914)*pulse
    roll=side*(.129*wind if loop else -.265*pulse)
   elif name.startswith('fore'):pitch=-.17*wind if loop else .31*pulse
   elif name.startswith('wing'):yaw=side*(.31*wind if loop else .69*pulse)
   elif name.startswith(('snake','tail')):yaw=.083*np.sin(u*2+i*.77)
   elif name in ('chest','neck'):pitch=.037*wind if loop else (.038 if fall else .254)*pulse
   else:continue
   v=np.stack([pitch,yaw,roll],axis=1)
   if abs(v).max()<1e-5:continue
   a=np.linalg.norm(v,axis=1,keepdims=True)
   q=np.hstack([v*.5*np.sinc(a/(2*np.pi)),np.cos(a*.5)])
   link(i,'rotation',q)
  g['animations'].append(dict(name=f.stem[3:]+'_'+title,channels=ch,samplers=sam))
 g['buffers'][0]['byteLength']=len(buf)
 meta=json.dumps(g,separators=(',',':')).encode()
 meta+=b' '*(-len(meta)%4)
 f.write_bytes(struct.pack('<4sIII4s',b'glTF',2,28+len(meta)+len(buf),len(meta),b'JSON')+meta+struct.pack('<I4s',len(buf),b'BIN\0')+buf)
 print(f.name,len(g['animations']))
if __name__=='__main__':
 for f in sorted(Path(__file__).parent.glob('*Crest.glb')):bake(f)
