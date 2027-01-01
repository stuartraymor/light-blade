"""Generate periodic, linear microdetail maps from analytic fields. No inputs required."""
from pathlib import Path
import gc
import numpy as np
from PIL import Image

N = 1024
out = Path(__file__).resolve().parent
X = np.arange(N, dtype=np.float32)[None, :]
Y = X.T
names = ('Hide', 'Bone', 'Carapace', 'Bark')

def smooth(z):
    return z*z*(3-2*z)

def noise(nx, ny=None):
    """Periodic value noise. Interpolate each axis separately to bound scratch use."""
    ny = ny or nx
    a = rng.standard_normal((ny,nx), dtype=np.float32)
    u = X*nx/N
    i = u.astype('i')
    t = smooth(u-i.astype('f'))
    a = a[:,i[0]]*(1-t) + a[:,(i[0]+1)%nx]*t
    v = Y*ny/N
    j = v.astype('i')
    t = smooth(v-j.astype('f'))
    return a[j[:,0]]*(1-t)+a[(j[:,0]+1)%ny]*t

def blur(a,step=1):
    for axis in (0,1):
        a = (.5*a + .25*np.roll(a,step,axis) + .25*np.roll(a,-step,axis))
    return a

def warp(a, u, v):
    x = X+u
    y = Y+v
    i = np.floor(x).astype('i')
    j = np.floor(y).astype('i')
    x -= i
    y -= j
    i %= N
    j %= N
    a0 = a[j,i]*(1-x)+a[j,(i+1)%N]*x
    a1 = a[(j+1)%N,i]*(1-x)+a[(j+1)%N,(i+1)%N]*x
    return a0*(1-y)+a1*y

def cells(nx,ny):
    # Difference between two nearest jittered seed distances gives narrow skin creases.
    seeds = rng.uniform(.16,.84,(2,ny,nx)).astype('f')
    u,v = X*(nx/N),Y*(ny/N)
    ix,iy = u.astype('i'),v.astype('i')
    fx,fy = u-ix.astype('f'),v-iy.astype('f')
    first = np.full((N,N),100,dtype='f')
    second = first.copy()
    for j in (-1,0,1):
        for i in (-1,0,1):
            ox = (i+seeds[0,(iy+j)%ny,(ix+i)%nx]-fx)
            oy = (j+seeds[1,(iy+j)%ny,(ix+i)%nx]-fy)
            d = ox*ox+oy*oy
            second = np.minimum(second,np.maximum(first,d))
            first = np.minimum(first,d)
    return np.sqrt(second)-np.sqrt(first)

def marks(count, length, width, axis=None, bend=.25, split=False):
    """Scar, pore or lichen impressions. Stamp through the tile borders."""
    canvas = np.zeros((N,N), 'f')
    for _ in range(count):
        h = rng.uniform(*length)
        w = rng.uniform(*width)
        angle = rng.uniform(0,np.pi) if axis is None else rng.normal(*axis)
        c,s = np.cos(angle),np.sin(angle)
        rx,ry = int(abs(c)*h+3*w+2),int(abs(s)*h+3*w+2)
        x = np.arange(-rx,rx+1,dtype='f')[None,:]
        y = np.arange(-ry,ry+1,dtype='f')[:,None]
        a = ((x*c+y*s)/h).astype('f')
        d = ((y*c-x*s)/w).astype('f')+bend*np.sin(4*a+rng.uniform(-3,3))
        taper = np.maximum(0,1-a*a)
        t = np.exp(-2*d*d/(.01+taper))
        rim = np.exp(-6*(abs(d)-.87)**2)
        val = (t-.25*rim)*taper*rng.uniform(.3,1.)
        if split:
            val *= 1+.25*np.cos(39*a+rng.uniform(-3,3))
        px = (x.astype('i')+rng.integers(N))%N
        py = (y.astype('i')+rng.integers(N))%N
        canvas[py,px] += val.astype('f')
    return np.clip(canvas,-.5,1.5)

def hide():
    grain = cells(94,79)
    grain = warp(grain,3.8*noise(33)+.61*noise(144),4.3*noise(29)+.57*noise(128))
    wrinkles = np.exp(-11*grain)
    pits = marks(4150,(1.6,4.),(1.05,2.7))
    cuts = marks(23,(26,115),(2.3,6.2),(.78,.45),.67,True)
    trails = marks(121,(8,39),(.74,1.8),(1.15,.37),.38)
    cuts = warp(cuts+.44*trails,3*noise(14),2.4*noise(19))
    torn = np.maximum(0,cuts)
    h = .34*noise(24)+.069*noise(131)-.4*wrinkles-.34*pits-1.8*cuts
    wear = .068*noise(19)+.035*grain-.076*pits-.27*torn-.052*wrinkles
    return h, .62+.065*noise(51)+.09*wrinkles-.2*torn, wear, .88

def bone():
    warp_x = noise(6,4)*8+noise(19,10)*2
    cords = warp(.49*noise(102,8)+.29*noise(256,23)+.14*noise(501,66),warp_x,0.)
    pores = marks(3600,(1.8,6),(.92,2.5),(1.49,.38),.14)
    large = marks(480,(3.,13.),(1.65,4.4),(1.62,.32),.22)
    weather = np.clip(.31*noise(9)+.69,.13,1.)
    channels = warp(marks(94,(24,94),(1.1,3.9),(1.58,.099),.47),warp_x,0.)
    p = weather*(pores+.99*large)
    h = .25*cords+.17*noise(19,8)-.62*p-.7*channels
    return h,.56+.14*weather+.093*p-.043*cords,.074*cords-.19*p-.11*channels+.034*noise(19),1.22

def carapace():
    plates = warp(cells(14,10),6*noise(11)+1.2*noise(45),8*noise(13))
    seam = np.exp(-24*plates)
    ridge = np.exp(-1700*(plates-.082)**2)
    pores = marks(2840,(1.8,5.),(1.14,3.14),None,.04)
    bowls = marks(413,(4,9),(3.,6.5),None,.06)
    scrape = marks(175,(7,52),(.85,1.65),(.71,.23),.23)
    pits = pores+.97*bowls
    h = .36*blur(plates)-.71*seam+.143*ridge-.62*pits-.31*scrape+.091*noise(104,74)
    return h,.33+.074*noise(17)+.24*seam+.22*pits+.13*scrape,.052*noise(21)-.165*seam+.05*ridge-.143*pits+.062*scrape,1.2

def bark():
    dx = 14*noise(6,5)+4*noise(19,11)+1.21*noise(67,38)
    dy = 5*noise(18,7)
    seams = warp(cells(40,8),dx,dy)
    splits = np.exp(-11*seams)
    cambium = warp(noise(131,14)*.28+noise(305,44)*.19+noise(426,95)*.11,dx,dy)
    peel = warp(marks(428,(14,81),(1.1,5.1),(1.57,.073),.34,True),dx,dy)
    damp = np.clip(splits+.17*noise(8)+.63*peel,0,1)
    h = cambium+.58*seams-1.55*splits-.82*peel+.152*noise(41,11)
    return h,.723+.075*noise(26)-.433*damp,.101*cambium+.067*noise(27,12)-.202*damp-.083*peel,.91

def write(name,tag,channels):
    encoded = np.empty((N,N,3),'uint8')
    for j,ch in enumerate(channels):
        encoded[:,:,j] = np.rint(np.clip(ch,0.,1.)*255)
    Image.fromarray(encoded).save(out/f'T_{name}_{tag}.png',compress_level=5)

def generate(i,recipe):
    global rng
    rng = np.random.default_rng(45131+i*447)
    h,rough,detail,strength = recipe()
    h += .039*noise(N)
    h = (.67*h+.33*blur(h))*strength
    # +U to image right and +V down. Tangent +Y points down for the DirectX target.
    x,y = [(.5*np.roll(h,1,j)-.5*np.roll(h,-1,j))*2.58 for j in (1,0)]
    z = .5/np.sqrt(1+x*x+y*y)
    write(names[i],'N',(.5+x*z,.5+y*z,.5+z))
    depression = np.maximum(0,.5*blur(h)+.31*blur(h,3)+.19*blur(h,7)-h)
    cavity = 1-np.minimum(.84,2.04*depression)
    brightness = detail+.053*h-.068*depression
    brightness = np.clip(brightness-brightness.mean(),-.52,.32)
    brightness += .65-brightness.mean()
    write(names[i],'CRD',(cavity,np.clip(rough+.024*noise(421),.14,.94),brightness))
    print(names[i],flush=True)

if __name__ == '__main__':
    for i,recipe in enumerate((hide,bone,carapace,bark)):
        generate(i,recipe)
        gc.collect()
