"""Tileable ripple normals and foam for the rivers and the sea."""
import sys
import numpy as np
from PIL import Image
N = 512
rng = np.random.default_rng(8123)
f = np.fft.fftfreq(N, 1/N)
kx, ky = np.meshgrid(f, f)
k = np.hypot(kx, ky); k[0, 0] = 1
def field(low, high, slope, lean):
    amp = k**-slope * np.exp(-(low/k)**4) * np.exp(-(k/high)**2)
    amp *= .35 + .65*np.abs((kx*lean[0] + ky*lean[1])/k)**2   # waves lean across the current
    h = np.fft.ifft2(amp*np.exp(2j*np.pi*rng.random((N, N)))).real
    return h/h.std()
h = field(3, 60, 1.7, (.25, .97))
h = np.sign(h)*np.abs(h)**.9
h = h - .22*np.abs(field(5, 80, 1.6, (.6, .8)))               # sharper crests
dx = np.roll(h, -1, 1) - np.roll(h, 1, 1); dy = np.roll(h, -1, 0) - np.roll(h, 1, 0)
s = 1.5
n = np.dstack([-dx*s, -dy*s, np.ones_like(h)]); n /= np.linalg.norm(n, axis=2, keepdims=True)
Image.fromarray(np.uint8(np.clip(n*.5+.5, 0, 1)*255+.5)).save(sys.argv[1]+"/lb_water_nor.png")
a, b = field(4, 70, 1.3, (.5, .5)), field(6, 90, 1.2, (.5, .5))
foam = np.clip(1 - np.abs(a)*1.5, 0, 1)*.65 + np.clip(1 - np.abs(b)*1.7, 0, 1)*.5   # torn lacework
foam = np.clip(foam, 0, 1)**1.35
Image.fromarray(np.uint8(foam*255)).save(sys.argv[1]+"/lb_water_foam.png")
