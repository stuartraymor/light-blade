"""Tiling building textures made from scratch. Usage: make_textures.py <out dir>
Writes <name>_diff.jpg, <name>_nor_gl.jpg and <name>_arm.jpg (occlusion, roughness, metal)."""
import sys, os
import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter
OUT = sys.argv[1]; os.makedirs(OUT, exist_ok=True)
N = 1024
rng = np.random.default_rng(5)

def noise(fx, fy=None, octaves=5, fall=0.5):
    """Tiling fractal noise, 0 to 1. fx and fy are the features across the tile."""
    fy = fy or fx
    white = np.fft.fft2(rng.standard_normal((N, N)))
    y, x = np.meshgrid(np.fft.fftfreq(N) * N, np.fft.fftfreq(N) * N, indexing="ij")
    total = 0
    for o in range(octaves):
        r = np.sqrt((x / (fx * 2 ** o)) ** 2 + (y / (fy * 2 ** o)) ** 2)
        layer = np.real(np.fft.ifft2(white * np.exp(-(r - 1) ** 2 * 3)))
        total = total + layer / layer.std() * fall ** o
    return np.clip(total / (total.std() * 5) + 0.5, 0, 1)

def save(name, colour, height, rough, depth):
    dx = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) * depth
    dy = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) * depth
    n = np.dstack([-dx, dy, np.ones_like(dx)]); n /= np.linalg.norm(n, axis=2, keepdims=True)
    ao = np.clip(1 - (gaussian_filter(height, 10, mode="wrap") - height) * 2.2, 0.35, 1)
    put = lambda a, s: Image.fromarray((np.clip(a, 0, 1) * 255).astype(np.uint8)).save(f"{OUT}/{name}_{s}.jpg", quality=92)
    put(colour, "diff"); put(n * 0.5 + 0.5, "nor_gl"); put(np.dstack([ao, rough, np.zeros_like(ao)]), "arm")

mix = lambda a, b, t: np.asarray(a) * (1 - t[..., None]) + np.asarray(b) * t[..., None]
yy, xx = np.mgrid[0:N, 0:N] / N

# Brick: 6 x 16 courses to the tile (about 1.4 m)
rows, cols = 16, 6
r = np.floor(yy * rows).astype(int); shift = (r % 2) * 0.5
wob = (noise(14) - 0.5) * 0.10
u = xx * cols + shift; c = np.floor(u).astype(int) % cols
fu, fv = u % 1, (yy * rows) % 1
edge = np.minimum(np.minimum(fu, 1 - fu) * (rows / cols) * 1.2, np.minimum(fv, 1 - fv)) + wob
face = np.clip((edge - 0.07) / 0.09, 0, 1); face = face * face * (3 - 2 * face)
tone = rng.random((rows, cols))[r, c]; tint = rng.random((rows, cols))[r, c]
fine, big = noise(60), noise(5)
brick = mix([0.36, 0.17, 0.11], [0.56, 0.30, 0.19], tone); brick = mix(brick, [0.30, 0.20, 0.17], (tint > 0.86) * 0.8)
brick = brick * (0.72 + 0.56 * fine)[..., None]
mortar = np.array([0.50, 0.45, 0.38]) * (0.75 + 0.5 * noise(90))[..., None]
col = mortar * (1 - face[..., None]) + brick * face[..., None]
save("lb_brick", col * (0.72 + 0.5 * big)[..., None], face * (0.75 + 0.2 * tone) + fine * 0.16, 0.86 + 0.1 * fine, 9)

# Limewash plaster with stains and hairline wear
b, f, s = noise(4), noise(70), noise(10, 3)
col = mix([0.60, 0.52, 0.40], [0.82, 0.76, 0.63], b) * (0.86 + 0.26 * f)[..., None]
col = mix(col, [0.42, 0.33, 0.23], np.clip((s - 0.60) * 3, 0, 0.55))
save("lb_plaster", col, b * 0.5 + f * 0.25, 0.9 + 0.08 * f, 7)

# Weathered oak, grain along V
warp = noise(3, 1) * 0.6
g = noise(70, 2, 4, 0.7); ring = 0.5 + 0.5 * np.sin((xx * 9 + warp * 3) * 2 * np.pi)
crack = np.clip((noise(45, 1.2, 3) - 0.66) * 6, 0, 1)
t = np.clip(0.55 * g + 0.45 * ring, 0, 1)
col = mix([0.15, 0.095, 0.06], [0.36, 0.25, 0.16], t); col = mix(col, [0.05, 0.035, 0.025], crack)
save("lb_oak", col, t * 0.5 - crack * 0.7, 0.78 + 0.15 * g, 6)

# Slate and field stone, coloured per vertex in the model, so these stay fairly neutral
a, f, l = noise(6), noise(80), noise(5, 40)
save("lb_slate", mix([0.30, 0.31, 0.33], [0.56, 0.56, 0.56], 0.5 * l + 0.5 * a) * (0.8 + 0.4 * f)[..., None], l * 0.6 + f * 0.2, 0.62 + 0.25 * a, 5)
a, f, m = noise(7), noise(55, octaves=4), noise(9)
col = mix([0.42, 0.38, 0.32], [0.70, 0.65, 0.56], a) * (0.72 + 0.56 * f)[..., None]
col = mix(col, [0.24, 0.27, 0.13], np.clip((m - 0.66) * 3, 0, 0.45))
save("lb_stone", col, a * 0.5 + f * 0.5, 0.88 + 0.1 * f, 10)
print("textures done")
