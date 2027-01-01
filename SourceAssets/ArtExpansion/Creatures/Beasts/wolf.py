"""Bipedal Wolf Demon, using our existing Fen Howler armature and animation."""
from pathlib import Path
import sys,io
import numpy as np
from PIL import Image
from surfacing import iris
sys.dont_write_bytecode=True
here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'Groom'))
import groom as g
g.OUT=here/'SK_WolfDemonBeast.glb'
D=g.D
g.reshape()
g.scar()
def form():
    for p in g.prims:
        m=D['materials'][p['material']]
        kind=m['name'].split('_')[-1]
        m['name']='M_WolfDemonBeast_'+kind
        P,N,U,C,J,W,F=g.geo(p)
        x,y,z=P.T
        if kind=='glow':
            C[:]=1.
            U[:]=.5+(U-.5)*[1.235,1.564]
            continue
        stretch=np.clip((abs(x)-.43)*1.9,0,1)*np.clip((y-.963)*3,0,1)
        P[:,0]*=1+.095*stretch
        P[:,2]+=.047*stretch
        if kind=='bone':
            # Short, worn temple spurs leave the crown to the mane.
            mask=(J[:,0]==5)&(y>2.34)&(z<.81)
            P[mask,1]=2.34+(P[mask,1]-2.34)*.431
            P[mask,2]+=.129*np.maximum(0,(.7-P[mask,2])/.39)
            C[mask]*=.42
        if kind=='hair':
            C*=[.354,.403,.494]
            cuts=np.r_[0,np.where(F[1:].min(1)>np.maximum.accumulate(F.max(1))[:-1])[0]+1,len(F)]
            starts=F[cuts[:-1][np.diff(cuts)==50],0]
            ids=starts[:,None]+np.arange(36)
            roots=P[ids[:,0]]
            trim=np.where((abs(roots[:,0])<.152)&(roots[:,1]>2.31),1.271,.539)
            P[ids]=roots[:,None,:]+(P[ids]-roots[:,None,:])*trim[:,None,None]
        if kind=='hide':
            C*=[.68,.739,.834]
            line=y+.47*abs(x)-2.54+.006*np.cos(43*z)
            cuts=np.exp(-(line/.014)**2)+np.exp(-((line+.072)/.011)**2)
            C+=np.clip((abs(x)-.457)*4,0,1)[:,None]*cuts[:,None]*[.112,.007,.004]
        np.clip(C,0,1,out=C)
        D['accessors'][p['attributes']['POSITION']].update(min=P.min(0).tolist(),max=P.max(0).tolist())
form()
# Sculpted ridges of worn bone at both shoulders and each forearm.
rows=[]
for sign,side in [(-1,'l'),(1,'r')]:
    for nr in range(7):
        upper=nr<4
        joint=[v['name'] for v in D['nodes']].index('f'+side+('_upper' if upper else '_lower'))
        i=nr if upper else nr-4
        root=np.array([sign*(.549+i*.11),2.339-.065*i,.226-.031*i]) if upper else np.array([sign*(1.169+.061*i),1.761-.139*i,.071+.091*i])
        vec=np.array([sign*(.112 if upper else .212),.293-.037*i if upper else .114,-.129])
        axis=g.unit(vec);a=g.unit(np.cross([0,0,1],axis));b=np.cross(axis,a)
        t,phi=np.meshgrid(np.linspace(0,1,17),np.linspace(0,np.pi*2,15),indexing='ij')
        radius=(.076 if upper else .048)*np.sin(t*np.pi)**.85*(1.39-t)*(1+.103*np.sin(t*47+phi*3))
        O=np.cos(phi[...,None])*a+np.sin(phi[...,None])*b
        v=root+vec*t[...,None]+O*radius[...,None]+np.array([0,0,.039])*np.sin(t*np.pi)[...,None]
        n=g.unit(O+(t-.41)[...,None]*axis)
        c=np.array([.431,.373,.292])*(.29+t[...,None]*.72)
        z=np.arange(t.size).reshape(t.shape)[:-1,:-1].reshape(-1,1)
        faces=(z+[0,1,15,1,16,15]).reshape(-1,3)
        rows.append(([q.reshape(t.size,-1) for q in [v,n,np.stack([t,phi*.139],2),c]]+[np.tile([joint,0,0,0],(t.size,1)),np.tile([1,0,0,0],(t.size,1))],faces))
def material(k):return next(i for i,m in enumerate(D['materials']) if m['name'].endswith('_'+k))
g.extend(material('bone'),rows)
g.extend(material('hide'),g.sections)
png=io.BytesIO()
Image.fromarray(iris('AshenRidgeback',1024).clip(0,255).astype('uint8')).save(png,'PNG')
for im in D['images']:im['name']=im['name'].replace('FenHowler','WolfDemonBeast')
D['textures'].append(dict(source=len(D['images'])))
D['images'].append(dict(name='T_WolfDemonBeast_Iris',bufferView=g.view(png.getvalue()),mimeType='image/png'))
tex=dict(index=len(D['textures'])-1)
D['materials'][material('glow')]=dict(name='M_WolfDemonBeast_eye',doubleSided=True,pbrMetallicRoughness=dict(baseColorTexture=tex,metallicFactor=0,roughnessFactor=.31),emissiveTexture=tex,emissiveFactor=[.37]*3)
g.save()

