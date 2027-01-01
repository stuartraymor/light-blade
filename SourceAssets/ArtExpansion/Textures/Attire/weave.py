"""Original wrapped garment relief fields. Python 3 + NumPy + Pillow, no input images."""
from pathlib import Path
from functools import lru_cache
import gc,json
import numpy as np
from PIL import Image
out=Path(__file__).resolve().parent
N=2048
tau=2*np.pi
clip=lambda x:np.clip(x,0,1)
def ramp(x):
    t=clip(x)
    return t*t*(3-2*t)
def mix(a,b,t):return a+(b-a)*t

@lru_cache(maxsize=36)
def grid(seed,w,h):
    return np.random.default_rng(seed).uniform(-1,1,(h,w)).astype('f')
def noise(x,y,w,h,seed):
    """Cubic interpolation on an integer-periodic torus."""
    table=grid(seed,w,h)
    xx=x*w
    yy=y*h
    ix=np.floor(xx).astype('i')
    iy=np.floor(yy).astype('i')
    u=ramp(xx-ix.astype('f'))
    v=ramp(yy-iy.astype('f'))
    ix%=w;iy%=h
    j=(ix+1)%w;k=(iy+1)%h
    return mix(mix(table[iy,ix],table[iy,j],u),mix(table[k,ix],table[k,j],u),v)

def grain(x,y,w,h):
    """Distance to the nearest two pores in a perturbed lattice."""
    tilex=grid(41,w,h)*.458
    tiley=grid(42,w,h)*.458
    tone=grid(43,w,h)
    xx=x*w;yy=y*h
    ix=np.floor(xx).astype('i')
    iy=np.floor(yy).astype('i')
    a=xx-ix.astype('f')-.5
    b=yy-iy.astype('f')-.5
    one=np.full_like(xx,40)
    two=one.copy()
    tint=np.zeros_like(one)
    for i in (-1,0,1):
        u=(ix+i)%w
        for j in (-1,0,1):
            v=(iy+j)%h
            d=(a-i-tilex[v,u])**2+(b-j-tiley[v,u])**2
            tint=np.where(d<one,tone[v,u],tint)
            two=np.minimum(two,np.maximum(d,one))
            one=np.minimum(one,d)
    return np.sqrt(one),np.sqrt(two)-np.sqrt(one),tint

def leather(x,y):
    mist=noise(x,y,9,8,11)
    clouds=.61*noise(x,y,5,7,14)+.39*noise(x,y,21,17,15)
    crepe=noise(x,y,143,167,16)
    twist=noise(x,y,33,25,17)
    u=x+.016*mist+.0016*twist+.00059*crepe
    v=y+.012*clouds+.0031*noise(x,y,24,21,18)+.00065*noise(x,y,138,119,19)
    radial,border,dye=grain(u,v,115,155)
    groove=1-ramp((border+.019)/(.119+.029*mist))
    pebble=np.sqrt(clip(1-radial**2))*(1-.46*groove)
    fold=noise(u+v,v,11,14,25)
    crease=np.exp(-(fold/.089)**2)*clip(.66+.42*clouds-.5*mist)
    hinge=np.exp(-((fold-.143)/.101)**2)
    pore=clip((-noise(u,v,471,515,21)-.52)*3.6)
    fleck=noise(x,y,684,667,12)
    # Broken scuffs at oblique angles. Integer shear maintains the repeat.
    score=noise(x+y+.0008*twist,y,154,6,24)
    cut=ramp((score-.66)*4.8)*ramp((noise(x,y,18,22,26)+.31)*1.8)
    cracks=groove*ramp((twist+.61)*1.5)*(.75+.23*crepe)
    exposed=ramp((.52*noise(u,v,25,17,28)+.45*clouds+.25*mist+.23*dye+.18*fleck-.26)*2.1)
    wear=clip(.065+.68*exposed+.59*cut+.12*hinge+.062*fleck-.09*groove)
    height=.121*pebble-.043*cracks-.119*crease+.021*hinge-.041*pore+.008*fleck-.056*cut+.017*crepe+.031*mist
    rough=clip(.54+.093*groove+.076*clouds+.041*crease-.061*pebble+.03*fleck+.132*exposed-.054*hinge)
    tint=clip(.49+.048*dye+.062*clouds+.033*mist-.108*groove-.072*crease-.035*pore+.117*wear+.019*fleck)
    return height,rough,tint,wear

def canvas(x,y):
    # Double-warp basket structure and individual spun filaments in each yarn.
    cloud=.7*noise(x,y,7,9,61)+.3*noise(x,y,27,21,62)
    warp=noise(x,y,37,9,63)
    weft=noise(x,y,12,43,64)
    u=x+.0031*warp+.00038*noise(x,y,168,39,65)
    v=y+.0035*weft+.00032*noise(x,y,43,163,66)
    a=u*206
    b=v*184
    cx=np.cos(tau*a)
    cy=np.cos(tau*b)
    # One raised warp crosses over a depressed weft, reversed at the next intersection.
    over=ramp(.5+2.2*np.cos(np.pi*a)*np.cos(np.pi*b))
    bundle_x=clip(.5+.5*cx)**.44
    bundle_y=clip(.5+.5*cy)**.47
    fil_x=np.sin(tau*(3*a-84*v)+warp*3.8)*.52+noise(u,v,633,71,69)*.62
    fil_y=np.sin(tau*(3*b+71*u)-weft*3.2)*.51+noise(u,v,64,572,70)*.62
    slub_x=noise(u,v,201,15,71)
    slub_y=noise(u,v,16,185,72)
    yarn=mix(bundle_y,bundle_x,over)
    slub=mix(slub_y,slub_x,over)
    strands=mix(fil_y,fil_x,over)
    pit=(1-bundle_x)*(1-bundle_y)
    fuzz=noise(x,y,768,779,73)
    stress=noise(u,v-u,9,17,74)
    bend=np.exp(-(stress/.079)**2)*clip(.48+.84*cloud)
    bloom=ramp((.58*cloud+.22*warp+.41*slub+.12*strands+.08*fuzz-.13)*2.3)
    wax=ramp((.58+cloud*.73+weft*.29-bend*.38-bloom*.39))
    wear=clip(.064+.51*bloom+.37*bend+.14*slub+.046*fuzz+.058*strands-.08*pit)
    height=.139*yarn+.017*slub+.016*strands-.038*pit-.071*bend+.007*fuzz+.026*cloud
    rough=clip(.837-.204*wax+.035*pit+.037*strands+.042*fuzz+.086*wear)
    tint=clip(.459+.065*yarn-.109*pit+.038*slub+.023*strands-.037*wax+.134*wear+.037*cloud+.013*fuzz)
    return height,rough,tint,wear

def field(fn):
    # The input has no imported pixels. Evaluate the domain sequentially in scanline bands.
    allmaps=np.empty((4,N,N),dtype='f')
    x=(np.arange(N,dtype='f')[None,:]+.5)/N
    for i in range(0,N,64):
        y=(np.arange(i,i+64,dtype='f')[:,None]+.5)/N
        allmaps[:,i:i+64]=np.stack(fn(x,y),axis=0)
    assert np.isfinite(allmaps).all()
    return allmaps

def dx_normal(h,tile_mm):
    # glTF/DirectX texture coordinates run down the image. Store the negative V slope.
    d=-len(h)/(2*tile_mm)
    u=(np.roll(h,-1,1)-np.roll(h,1,1))*d
    v=(np.roll(h,-1,0)-np.roll(h,1,0))*d
    z=1/np.sqrt(1+u*u+v*v)
    return np.stack((u*z,v*z,z),axis=-1)

def save(path,pixels):
    Image.fromarray(pixels).save(path,compress_level=4)
    with Image.open(path) as check:
        assert np.array_equal(np.asarray(check),pixels)

def bake(label,fn,tile_mm):
    result={}
    maps=field(fn)
    grid.cache_clear()
    save(out/(label+'_2K_Height.png'),np.rint(clip(.5+maps[0]/.6)*65535).astype('<u2'))
    for tier in ('2K','1K'):
        filename=label+'_'+tier
        if tier=='1K':maps=maps.reshape(4,N//2,2,N//2,2).mean(axis=(2,4))
        normal=dx_normal(maps[0],tile_mm)
        pixels=np.rint(127.5*(1+normal)).clip(0,255).astype('uint8')
        save(out/(filename+'_N_DX.png'),pixels)
        del normal
        decoded=pixels.astype('f')/127.5-1
        length=np.linalg.norm(decoded,axis=-1)
        assert np.abs(length-1).max()<.007 and decoded[:,:,2].min()>0
        mean_normal=np.round(decoded.mean(axis=(0,1),dtype='d'),6).tolist()
        mse=float(np.sqrt(np.mean(decoded[:,:,0]**2+decoded[:,:,1]**2)))
        del decoded,length
        packed=np.rint(maps[1:].transpose(1,2,0)*255).clip(0,255).astype('uint8')
        save(out/(filename+'_RTW.png'),packed)
        seam={}
        for tag,arr in [('Normal',pixels),('RTW',packed)]:
            s=arr.astype('f')
            for axis,key in [(0,'V'),(1,'U')]:
                edge=np.abs(np.take(s,0,axis=axis)-np.take(s,-1,axis=axis)).mean()
                interior=np.abs(np.diff(s,axis=axis)).mean()
                ratio=float(edge/interior)
                assert ratio<1.55,(tag,axis,ratio)
                seam[tag+'_'+key]=round(ratio,4)
            del s
        q=packed.reshape(-1,3)
        result[tier]=dict(mean_normal=mean_normal,rms_xy=round(mse,5),mean_RTW=np.round(q.mean(0)/255,5).tolist(),std_RTW=np.round(q.std(0)/255,5).tolist(),seam_ratio=seam)
        print(filename,result[tier],flush=True)
        gc.collect()
    return result
if __name__=='__main__':
    report={}
    for key,func,mm in [('TackLeather',leather,180),('StormCanvas',canvas,245)]:
        report[key]=bake(key,func,mm)
        gc.collect()
    (out/'quality.json').write_text(json.dumps(report,indent=2)+'\n')

