"""Bakes the deeper bark, trail, stone and moss pictures of the forest from Poly Haven scans (CC0).

Usage: python forest_skins.py <scan folder> <tex folder>      (numpy, pillow, scipy)
Scan folder: NAME_{diff,nor,arm,disp}.jpg for bark_brown_02, bark_willow_02, forest_ground_04, forrest_ground_01, lichen_rock.
*_arm: red shade, green roughness, blue HEIGHT (the scans hold no metal), which the materials use for depth.
"""
import sys
import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage as nd
SRC, OUT = sys.argv[1:3]
def get(n, size, mode="RGB"): return np.asarray(Image.open(n).convert(mode).resize((size, size), Image.LANCZOS)).astype("f4") / 255
def put(a, n, q=93): Image.fromarray(np.clip(a * 255 + .5, 0, 255).astype("u1")).save(f"{OUT}/{n}", quality=q, subsampling=0)
def soft(a, s): return nd.gaussian_filter(a, s, mode="wrap")
def level(h): lo, hi = np.percentile(h, (1, 99)); return np.clip((h - lo) / (hi - lo + 1e-6), 0, 1)
def bake(scan, name, size, bump, deep, colour):
    d, n, m = (get(f"{SRC}/{scan}_{k}.jpg", size) for k in ("diff", "nor", "arm")); h = level(get(f"{SRC}/{scan}_disp.jpg", size, "L"))
    pit = h - soft(h, size / 40); shade = np.clip(1 + deep * pit * 2.2, .22, 1.35)
    v = n * 2 - 1; v[..., :2] *= bump; v /= np.linalg.norm(v, axis=2, keepdims=True)
    put(colour(d, h) * shade[..., None], name + "_diff.jpg"); put(v * .5 + .5, name + "_nor.jpg"); put(np.dstack([np.clip(m[..., 0] * np.clip(1 + deep * pit, .3, 1), 0, 1), m[..., 1], h]), name + "_arm.jpg")
grey = lambda d: d.mean(2, keepdims=True)
def brown(d, h):
    """Dry straw and lawn become a floor of old brown needles; twigs stay pale."""
    g = grey(d); q = np.clip((g - g.mean()) * 1.5 + .30, .02, 1); return q * np.array([1.10, .84, .60]) * .9
def calm(d, h): # lichen and mossy streaks of the scan are kept, only weaker
    return (d * .45 + grey(d) * .55) * np.array([1.06, .98, .88])
bake("bark_brown_02", "forest_furrow", 2048, 1.7, 1.5, calm)
bake("bark_willow_02", "forest_bark", 2048, 1.6, 1.0, lambda d, h: d)
bake("forest_ground_04", "forest_track", 1024, 1.4, 1.0, lambda d, h: grey(d) * np.array([1.0, .84, .67]) * (.55 + .7 * h[..., None]))
bake("forrest_ground_01", "forest_litter", 2048, 1.6, .7, brown)
bake("lichen_rock", "forest_rock", 1024, 1.5, .8, lambda d, h: d * .3 + grey(d) * .7)

def moss(n=1024, count=52000):
    """A tile of feather moss drawn shoot by shoot: short leaning tips, the high ones lighter and yellower."""
    r = np.random.default_rng(12); big = soft(r.normal(size=(n, n)), 70); big /= np.abs(big).max(); mid = soft(r.normal(size=(n, n)), 16); mid /= np.abs(mid).max()
    im = Image.new("RGB", (n, n), (16, 20, 7)); hi = Image.new("L", (n, n), 0); d, e = ImageDraw.Draw(im), ImageDraw.Draw(hi)
    x, y = r.uniform(0, n, (2, count)); a = r.uniform(0, 2 * np.pi, count); L = r.uniform(7, 19, count); xi, yi = x.astype(int), y.astype(int)
    lay = np.linspace(0, 1, count); z = np.clip(.12 + .62 * lay + .34 * mid[yi, xi] + .22 * big[yi, xi] + r.normal(0, .07, count), 0, 1)
    warm = np.clip(.5 + .5 * big[yi, xi] + r.normal(0, .16, count), 0, 1)
    low, green, gold = np.array([26., 32, 10]), np.array([96., 118, 36]), np.array([148., 142, 50])
    for i in range(count):
        c = low + ((green * (1 - warm[i]) + gold * warm[i]) - low) * z[i] ** 1.15; w = L[i] * .16; dx, dy = np.cos(a[i]) * L[i], np.sin(a[i]) * L[i]; px, py = -np.sin(a[i]) * w, np.cos(a[i]) * w
        for ox in ((0, -n, n) if x[i] < 20 or x[i] > n - 20 else (0,)):
            for oy in ((0, -n, n) if y[i] < 20 or y[i] > n - 20 else (0,)):
                X, Y = x[i] + ox, y[i] + oy; q = [(X, Y), (X + dx * .45 + px, Y + dy * .45 + py), (X + dx, Y + dy), (X + dx * .45 - px, Y + dy * .45 - py)]
                d.polygon(q, fill=tuple(int(v) for v in c)); e.polygon(q, fill=int(255 * z[i]))
    return np.asarray(im).astype("f4") / 255, np.asarray(hi).astype("f4") / 255
c, h = moss(); h = soft(h, .8) * .6 + soft(h, 7); s = 5.
nx, ny = -(np.roll(h, -1, 1) - np.roll(h, 1, 1)) * s, (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * s
v = np.dstack([nx, ny, np.ones_like(nx)]); v /= np.linalg.norm(v, axis=2, keepdims=True); put(v * .5 + .5, "forest_moss_nor.jpg"); put(c, "forest_moss_diff.jpg")
for k in ("forest_furrow", "forest_bark", "forest_track", "forest_litter", "forest_rock", "forest_moss"): print(k, (get(f"{OUT}/{k}_diff.jpg", 64) ** 2.2).mean((0, 1)).round(3))
