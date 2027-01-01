"""T_TownWear: red = slow clouds, green = rain streaks running down, blue = small spots, each spread evenly from 0 to 1. Tiles both ways.
Usage: python make_wear.py <out.png>"""
import sys
import numpy as np
from PIL import Image
N = 512; rng = np.random.default_rng(21); f = np.fft.fftfreq(N) * N; fy, fx = np.meshgrid(f, f, indexing="ij")
def field(weight):
    a = np.fft.ifft2(np.fft.fft2(rng.standard_normal((N, N))) * weight).real; r = a.ravel().argsort().argsort().reshape(N, N) / (N * N - 1); return r
r = np.hypot(fx, fy) + 1e-9; clouds = field((r > .5) * (r + 1.5) ** -1.9)
streak = field((np.abs(fx) > 2) * np.exp(-(fy / 3.2) ** 2) * (np.abs(fx) + 6) ** -.9 + .12 * (r > .5) * (r + 3) ** -1.6)
spots = field(np.exp(-((r - 46) / 26) ** 2) * (r > 3) + .10 * (r > .5) * (r + 1) ** -1.2)
Image.fromarray((np.stack([clouds, streak, spots], 2) * 255).astype(np.uint8)).save(sys.argv[1])
