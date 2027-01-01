"""Tileable worn-cloth maps for the townspeople: weave, creases, slubs and stains.
Usage: make_cloth_maps.py <out folder>.  Writes T_TownCloth_{Tone,Normal,Rough}.png (0.62 m a side)."""
import sys, numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter
n = 2048; out = sys.argv[1]
def g(s, sd): a = gaussian_filter(np.random.default_rng(sd).standard_normal((n, n)).astype("f4"), s, mode="wrap"); return a / a.std()
def warp(a, dx, dy): y, x = np.mgrid[0:n, 0:n]; return a[(y + dy).astype(int) % n, (x + dx).astype(int) % n]
dx, dy = g(70, 1) * 60, g(70, 2) * 60
ridge = lambda s, sd: np.exp(-(warp(g(s, sd), dx, dy) / .34) ** 2)
crease = ridge((95, 34), 3) * np.clip(g(120, 4) + .7, 0, 1.6) + .55 * ridge((34, 80), 5) * np.clip(g(110, 6) + .3, 0, 1.4) + .30 * ridge(22, 7) * np.clip(g(90, 8), 0, 1.3)
crease = gaussian_filter(crease, 5, mode="wrap"); y, x = np.mgrid[0:n, 0:n] * 2 * np.pi / n; k = 256
weave = np.sin(x * k + g(14, 9) * .7) * np.sin(y * k + g(14, 10) * .7); slub = g((1, 40), 11) * .5 + g((40, 1), 12) * .5
h = gaussian_filter(crease, 9, mode="wrap") * 13 + g(60, 13) * 4 + weave * .55 + slub * .5
gx, gy = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) / 2, (np.roll(h, -1, 0) - np.roll(h, 1, 0)) / 2; N = np.stack([-gx, gy, np.ones_like(h)], -1); N /= np.linalg.norm(N, axis=-1, keepdims=True)
stain = np.clip(g(48, 14) + .4 * g(12, 15) - 1.0, 0, 1); fade = np.clip(crease, 0, 1.4)
tone = .74 * (1 + .10 * fade + .05 * weave + .06 * slub + .07 * g(130, 16)) * (1 - .09 * stain); rough = .86 + .05 * weave - .06 * fade + .05 * stain
s = lambda a, f: Image.fromarray((np.clip(a, 0, 1) * 255).astype("u1")).save(f"{out}/T_TownCloth_{f}.png"); s(tone, "Tone"); s(N * .5 + .5, "Normal"); s(rough, "Rough"); print("maps", tone.mean(), N[..., 2].mean())
