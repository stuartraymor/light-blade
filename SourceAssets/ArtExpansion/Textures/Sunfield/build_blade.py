"""Sunfield blade surface. UV0 spans one strip, with the tip at V=1."""
import numpy as np
from PIL import Image
from pathlib import Path
ROOT=Path(__file__).resolve().parent
N=4096
r=np.random.default_rng(26803)
x=(np.arange(N,dtype=np.float32)[None,:]+.5)/N
def noise(w,h):
    a=Image.fromarray(r.standard_normal((h,w),dtype=np.float32))
    return a
def saturate(t):
    return np.clip(t,0.,1.)
def pack(*channels):
    return np.rint(255*saturate(np.stack(channels,axis=-1))).astype(np.uint8)
def falloff(x):
    return np.exp(-(x*x))
def band(img,lo,hi):
    w,h=img.size
    return np.asarray(img.resize((N,hi-lo),Image.Resampling.BICUBIC,box=(0,h*lo/N,w,h*hi/N)))
large=noise(7,72)
fiber=noise(135,46)
wax=noise(87,799)
grain=noise(273,3200)
masks=np.empty((N,N,3),dtype=np.uint8)
normal=np.empty_like(masks)
# Irregular vascular bundles with occasional larger primaries.
lines=[]
for j in range(1,26):
    if j==13:continue
    lines.append((j/26+r.uniform(-.006,.006),r.uniform(.0034,.0085),r.uniform(.55,1.25),r.uniform(0,6.28)))
for start in range(0,N,128):
    end=start+128
    lo=max(0,start-1)
    hi=min(N,end+1)
    v=(np.arange(lo,hi,dtype=np.float32)[:,None]+.5)/N
    m=band(large,lo,hi)
    f=band(fiber,lo,hi)
    w=band(wax,lo,hi)
    g=band(grain,lo,hi)
    # Longitudinal movement follows the blade. Keep the outer margins fixed.
    u=x+x*(1-x)*(.012*np.sin(v*24)+.006*np.sin(v*55)+.0025*m)
    margin=np.minimum(x,1-x)
    edge=falloff((margin-.012)*77)
    mid=falloff((u-.5)*24)
    veins=np.zeros_like(u)
    for pos,width,power,phase in lines:
        a=max(0,int((pos-.042)*N));b=min(N,int((pos+.042)*N))
        veins[:,a:b]+=power*falloff((u[:,a:b]-pos-.0019*np.sin(phase+v*19))/width)
    # Low-relief cuticle and occasional worn pinpricks on older tissue.
    wear=saturate((m*.65+w*.38+g*.19+v*.51-1.68)*1.6)
    ridges=mid*.82+veins*.27+edge*.24
    height=ridges+.045*f+.022*w+.006*g-.12*wear+.68*(1-abs(2*u-1))
    dy,dx=np.gradient(height)
    # Physical aspect ratio approximately 40:1. DirectX tangent space.
    tx=-dx*24
    ty=-dy*.6
    iz=(1+tx*tx+ty*ty)**-.5
    col=.913+.03*v+.018*m+.013*f+.009*w+.004*g+.045*edge+.054*mid+.023*veins-.15*wear
    rough=.63+.086*v+.045*m-.09*mid-.035*veins+.022*w+.007*g+.11*wear
    trans=.41+.28*v+.15*edge-.29*mid-.104*veins+.025*m+.021*f-.08*wear
    zone=slice(start-lo,end-lo)
    masks[start:end]=pack(col,rough,trans)[zone]
    normal[start:end]=pack(.5+tx*iz*.5,.5+ty*iz*.5,.5+iz*.5)[zone]
for name,data in [('Masks',masks),('N',normal)]:
    source=Image.fromarray(data)
    for label in ('4K','1K'):
        out=ROOT/label
        out.mkdir(exist_ok=True)
        dest=out/('T_SF_Blade_'+name+'_'+label+'.png')
        im=source
        if label=='1K':
            im=source.resize((1024,1024),Image.Resampling.LANCZOS)
            if name=='N':
                v=np.asarray(im,dtype=np.float32)/127.5-1
                unit=v/np.linalg.norm(v,axis=2,keepdims=True)
                im=Image.fromarray(np.rint((unit+1)*127.5).astype(np.uint8))
        im.save(dest,compress_level=3)
        with Image.open(dest) as verify:
            assert verify.size==im.size
            assert verify.mode=='RGB'
            assert np.array_equal(np.asarray(verify),np.asarray(im))
            print(dest.name,verify.getextrema(),dest.stat().st_size,flush=True)
