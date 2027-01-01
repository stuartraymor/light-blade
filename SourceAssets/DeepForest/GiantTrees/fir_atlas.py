"""Draws tex/forest_fir.png and forest_fir_nor.png: two fir sprays with single needles, and a strip of moss.

Usage: python fir_atlas.py <folder>      Own work, no outside source. Left half: full spray. Right top: thin spray. Right bottom: moss.
"""
import math, os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
OUT = os.path.join(sys.argv[1], "tex"); W, H = 2048, 1024; S = 2
img, nor, al = (Image.new(m, (W * S, H * S), c) for m, c in (("RGB", (58, 74, 38)), ("RGB", (128, 128, 255)), ("L", 0)))
D, N, M = ImageDraw.Draw(img), ImageDraw.Draw(nor), ImageDraw.Draw(al)
def line(p, q, w, c, side):
    p, q = [tuple(v * S for v in x) for x in (p, q)]; w = max(1, int(round(w * S))); d = np.subtract(q, p); l = np.hypot(*d) + 1e-6; n = np.array([-d[1], d[0]]) / l * side * .55 + d / l * .18
    k = (int(128 + 127 * n[0]), int(128 - 127 * n[1]), int(255 * math.sqrt(max(.1, 1 - n @ n)) * .5 + 127)); D.line([p, q], fill=tuple(int(max(0, min(255, x))) for x in c), width=w); N.line([p, q], fill=k, width=w); M.line([p, q], fill=255, width=w)
def col(r, a, b, t, j=.14): return (np.array(a) * (1 - t) + np.array(b) * t) * r.uniform(1 - j, 1 + j)
def twig(r, p, ang, L, size, age, bend):
    """One shoot with needles in two uneven rows, longest in the middle. Returns nothing, draws."""
    n = max(6, int(L / 3.1)); pts = [np.array(p, float)]; a = ang
    for i in range(n): a += bend / n; pts.append(pts[-1] + np.array([math.cos(a), -math.sin(a)]) * L / n)
    for i in range(n): line(pts[i], pts[i + 1], 2.4 * (1 - .6 * i / n), col(r, (74, 52, 32), (96, 92, 46), i / n), 0)
    for i in range(n):
        t = i / n; z = size * (.55 + .6 * math.sin(math.pi * min(1, t * .9 + .18))) * (1 if t < .9 else .75); d = pts[i + 1] - pts[i]; b = math.atan2(-d[1], d[0])
        for s in (-1, 1):
            if r.random() < .05: continue
            c = b + s * r.uniform(.62, 1.05) * (1 - .45 * t); q = pts[i] + np.array([math.cos(c), -math.sin(c)]) * z * r.uniform(.75, 1.15); line(pts[i], q, 2.1, col(r, (46, 66, 38), (112, 128, 62), min(1, age * .6 + t * .55)), s)
def spray(r, x, y0, y1, half, n, size):
    """A whole branch end, stem at the bottom. Gaps stay open between the shoots."""
    L = y0 - y1; stem = [np.array([x + 9 * math.sin(t * 4), y0 - L * t]) for t in np.linspace(0, .97, 40)]
    order = [(j, s) for j in range(n) for s in (-1, 1)]; r.shuffle(order)
    for j, s in order:
        t = .05 + .88 * (j + r.uniform(0, .7)) / n; p = stem[int(t * 39)]; l = half * (1 - t) ** .62 * (.55 + .55 * min(1, t * 4)) * r.uniform(.78, 1.12); a = math.pi / 2 - s * r.uniform(.78, 1.02); k = int(l / 46)
        for i in range(1, k + 1):      # side shoots on the long ones
            f = i / (k + 1); b = a + s * .28 * f; q = p + np.array([math.cos(b), -math.sin(b)]) * l * f; twig(r, q, a + (1 if i % 2 else -1) * .62, l * .34 * (1 - .5 * f) + 14, size * .85, t, 0)
        twig(r, p, a, l, size, t, s * .30)
    for i in range(39): line(stem[i], stem[i + 1], 6.5 * (1 - .75 * i / 39) + 1, col(r, (70, 50, 32), (92, 76, 42), i / 39), 0)
    twig(r, stem[-4], math.pi / 2, L * .10, size, 1, 0)
spray(np.random.default_rng(3), 512, 1018, 14, 560, 13, 26)
spray(np.random.default_rng(8), 1536, 508, 10, 430, 8, 20)
r = np.random.default_rng(5)
for lay in range(5):                    # moss strip, back to front
    for j in range(230):
        x = 1030 + r.uniform(0, 988); h = r.uniform(.35, 1) * (430 - lay * 75); a = math.pi / 2 + r.normal(0, .20); p = np.array([x, 1030.]); k = int(h / 9); tone = .25 + .17 * lay
        for i in range(k):
            a += r.normal(0, .05); q = p + np.array([math.cos(a), -math.sin(a)]) * 9; t = i / k; c = lambda: col(r, (48, 54, 20), (138, 146, 62), min(1, .15 + .55 * t + tone * .5 * (t + .2)), .18)
            if not 1026 < q[0] < 2044: break
            line(p, q, 2.6, c(), 0)
            for s in (-1, 1): b = a + s * .75; line(q, q + np.array([math.cos(b), -math.sin(b)]) * 13 * (1.15 - .8 * t), 2.7, c(), s)
            p = q
a = np.asarray(al.resize((W, H), Image.LANCZOS)); rgb = np.asarray(img.resize((W, H), Image.LANCZOS)).astype(float); nn = nor.resize((W, H), Image.LANCZOS)
bl = lambda s: np.asarray(Image.fromarray((rgb * (a[..., None] / 255)).astype("u1")).filter(ImageFilter.GaussianBlur(s))).astype(float) / (np.asarray(Image.fromarray(a).filter(ImageFilter.GaussianBlur(s))).astype(float)[..., None] / 255 + .004)
fill = np.clip(bl(6), 0, 255); w = (a[..., None] / 255.) ; rgb = rgb * w + fill * (1 - w)
Image.fromarray(np.dstack([rgb.clip(0, 255).astype("u1"), a])).save(os.path.join(OUT, "forest_fir.png"), optimize=True); nn.save(os.path.join(OUT, "forest_fir_nor.png"), optimize=True)
