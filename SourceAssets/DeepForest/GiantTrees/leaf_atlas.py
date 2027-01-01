"""Paints the forest's leaf atlas from scanned leaves.

Usage: python leaf_atlas.py <scan folder> <output tex folder>     (numpy, pillow, scipy)
The scan folder holds the Poly Haven models named in SOURCES.md. Writes
forest_leaves.png (colour and cut-out) and forest_leaves_nor.png (OpenGL
normals), 4 x 2 cells of 1024 px. The last cell is split into four.
"""
import glob, math, os, sys
from multiprocessing import Pool
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from scipy import ndimage as nd
SCAN, OUT = sys.argv[1:3]; C = 1024
def pic(k, pat, mode="RGB"): return Image.open(glob.glob(f"{SCAN}/{k}/{pat}")[0]).convert(mode)
def sprite(k, col, nor, alpha, box, turn=0., mask=None, height=360):
    """One scanned leaf, stem at the bottom: straight RGBA and its normals."""
    c = pic(k, col).crop(box); n = pic(k, nor).crop(box); a = (pic(k, alpha, "L").crop(box) if isinstance(alpha, str) else Image.new("L", c.size, 255))
    if alpha != "":                                         # keep the largest piece only
        l, m = nd.label(np.asarray(a) > 90)
        if m > 1: a = Image.fromarray((np.asarray(a) * nd.binary_dilation(l == 1 + np.argmax(nd.sum(l > 0, l, range(1, m + 1))), iterations=2)).astype("u1"))
    if turn:
        c, n, a = (i.rotate(turn, Image.BICUBIC, expand=True) for i in (c, n, a)); q = np.asarray(n).astype(float) / 127.5 - 1; t = math.radians(turn); q = np.dstack([q[..., 0] * math.cos(t) - q[..., 1] * math.sin(t), q[..., 0] * math.sin(t) + q[..., 1] * math.cos(t), q[..., 2]]); n = Image.fromarray(np.clip(q * 127.5 + 127.5, 0, 255).astype("u1"))
    b = a.point(lambda v: 255 * (v > 90)).getbbox(); c, n, a = c.crop(b), n.crop(b), a.crop(b)
    s = height / c.size[1]; z = (max(8, round(c.size[0] * s)), height); c, n, a = (i.resize(z, Image.LANCZOS) for i in (c, n, a))
    if mask:                                                # cut lobes into the blade, stem kept
        m = Image.new("L", (z[0] * 2, z[1] * 2)); d = ImageDraw.Draw(m); W, H = m.size; pts = [(W / 2 - v * W * .52, H * (1 - u)) for u, v in mask]; pts += [(W / 2 + v * W * .52, H * (1 - u)) for u, v in mask[::-1]]; d.polygon(pts, fill=255); d.line([(W / 2, H), (W / 2, H * .85)], fill=255, width=9); a = Image.fromarray(np.minimum(np.asarray(a), np.asarray(m.resize(z, Image.LANCZOS))))
    f = lambda i: np.asarray(i).astype("f4") / 255
    return f(c), f(n) * 2 - 1, f(a)
OAK = [(.02, .03), (.14, .30), (.20, .62), (.27, .34), (.36, .80), (.43, .95), (.50, .50), (.60, .92), (.67, .86), (.73, .46), (.82, .66), (.90, .50), (.985, .16)]
IVY = [(.10, .06), (.13, .60), (.24, .98), (.36, .90), (.44, .56), (.55, .58), (.70, .42), (.86, .20), (.985, .02)]
class Cell:
    def __init__(s, n=C): s.n = n; s.c = np.zeros((n, n, 3), "f4"); s.a = np.zeros((n, n), "f4"); s.m = np.zeros((n, n, 3), "f4"); s.m[..., 2] = 1
    def put(s, sp, x, y, ang, L, r, tint, tilt=None, wide=1., flip=None, shadow=.42, dip=0.):
        """Stem at x, y; ang 0 points up, clockwise. tilt turns the leaf about its own length."""
        c, n, a = sp; t = r.normal(0, .55) if tilt is None else tilt; t = float(np.clip(t, -1.15, 1.15)); h = max(6, int(L)); w = max(3, int(L * c.shape[1] / c.shape[0] * math.cos(t) * wide)); flip = r.random() < .5 if flip is None else flip
        P = np.dstack([c * a[..., None], n * a[..., None], a[..., None]]);  P = P[:, ::-1] * ([1, 1, 1, -1, 1, 1, 1]) if flip else P
        k = max(1, int(c.shape[0] / h / 1.6)); P = nd.uniform_filter(P, (k, k, 0)) if k > 1 else P
        R = int(math.hypot(w, h)) + 3; X0, Y0 = int(x) - R, int(y) - R; gy, gx = np.mgrid[0:2 * R, 0:2 * R]; dx, dy = gx + X0 - x, gy + Y0 - y; sn, cs = math.sin(ang), math.cos(ang)
        u = dx * cs + dy * sn; v = -dx * sn + dy * cs            # leaf space, v grows toward the stem
        q = np.stack([(1 + v / h) * P.shape[0] - .5, (u / w + .5) * P.shape[1] - .5]); W = np.dstack([nd.map_coordinates(P[..., i], q, order=1, cval=0.) for i in range(7)])
        x0, y0, x1, y1 = max(0, X0), max(0, Y0), min(s.n, X0 + 2 * R), min(s.n, Y0 + 2 * R)
        if x1 <= x0 or y1 <= y0: return
        W = W[y0 - Y0:y1 - Y0, x0 - X0:x1 - X0]; al = W[..., 6]; S = (slice(y0, y1), slice(x0, x1)); inv = al[..., None]; e = np.maximum(al, 1e-4)[..., None]
        sh = nd.shift(nd.uniform_filter(al, max(3, int(h * .10))), (h * .035, h * .02), order=0); s.c[S] *= (1 - shadow * sh)[..., None]
        N = W[..., 3:6] / e; nx, ny, nz = N[..., 0], N[..., 1], N[..., 2]; nx, nz = nx * math.cos(t) + nz * math.sin(t), nz * math.cos(t) - nx * math.sin(t); ny, nz = ny * math.cos(dip) + nz * math.sin(dip), nz * math.cos(dip) - ny * math.sin(dip); N = np.dstack([nx * cs + ny * sn, -nx * sn + ny * cs, np.maximum(nz, .12)])
        s.c[S] = s.c[S] * (1 - inv) + W[..., :3] / e * tint * inv; s.m[S] = s.m[S] * (1 - inv) + N * inv; s.a[S] = s.a[S] * (1 - al) + al
    def twig(s, q, w0, w1, col, shadow=.3):
        q = np.asarray(q, float); im = Image.new("L", (s.n * 2, s.n * 2)); d = ImageDraw.Draw(im); k = len(q)
        for i in range(k - 1): w = (w0 + (w1 - w0) * i / k) * 2; d.line([*(q[i] * 2), *(q[i + 1] * 2)], fill=255, width=max(2, int(w))); d.ellipse([*(q[i + 1] * 2 - w / 2), *(q[i + 1] * 2 + w / 2)], fill=255)
        a = np.asarray(im.resize((s.n, s.n), Image.LANCZOS)).astype("f4") / 255; e = nd.distance_transform_edt(a > .4); g = np.clip(.55 + .5 * e / max(1., w0 * .5), .5, 1.15); s.c = s.c * (1 - a[..., None]) + np.asarray(col) * g[..., None] * a[..., None]; f = nd.gaussian_filter(e, 1.2); nx, ny = -np.gradient(f, axis=1), np.gradient(f, axis=0); s.m = s.m * (1 - a[..., None]) + np.dstack([nx, ny, np.full_like(nx, .8)]) * a[..., None]; s.a = np.maximum(s.a, a)
    def done(s):
        """Leaf colour spreads into the gaps, so small mips stay green."""
        a = s.a[..., None]; rgb = s.c * a; col, w = rgb.copy(), a.copy()
        for g in (3, 12, 48, 160): b, bw = np.dstack([nd.gaussian_filter(rgb[..., i], g) for i in range(3)]), nd.gaussian_filter(s.a, g)[..., None]; k = np.clip(1 - w, 0, 1); col += b * k; w += bw * k
        m = s.m / np.linalg.norm(s.m, axis=2, keepdims=True); hard = np.clip((s.a - .15) / .6, 0, 1); f = lambda v: np.clip(v * 255, 0, 255).astype("u1"); return np.dstack([f(col / np.maximum(w, 1e-3)), f(hard)]), f(m * .5 + .5)
BARK = (.17, .13, .095)
def oak_leaves():
    b = [(337, 41, 691, 803), (444, 1180, 727, 2048), (35, 1289, 373, 2048), (33, 41, 298, 1046), (1059, 101, 1330, 744)]; g = lambda q, m, t: sprite("island_tree_01", "textures/*leaves_diff*", "textures/*leaves_nor*", "leaves_alpha.png", q, t, m, 300)
    return [g(b[i], OAK if j else None, t) for i, t in zip(range(5), (0, 0, 0, 0, 0)) for j in (0, 1, 1)]
def tone(r, lo=.75, hi=1.2, warm=.12): v = r.uniform(lo, hi); w = r.normal(0, warm); return np.array([v * (1.0 + w), v * 1.06, v * (.95 - w * .5)], "f4")
def branch(r, x, y, an, L, curl, n=9, wob=.10):
    q = [(x, y)]; A = [an]
    for i in range(n): an += curl / n + r.normal(0, wob); x += math.sin(an) * L / n; y -= math.cos(an) * L / n; q.append((x, y)); A.append(an)
    return q, A
def spray(seed, main, side, leaf, dense, droop=0.):
    """A branch end: one stem, side twigs in a flat fan, leaves in loose rosettes at each twig's end."""
    r = np.random.default_rng(seed); s = Cell(); L = oak_leaves(); tw = []
    q, A = branch(r, C / 2, C - 2, r.uniform(-.05, .05), main, 0., 14, .045); trunk = q
    for i in range(3, 15):
        for e in ((-1, 1) if i % 2 else (r.choice([-1, 1]),)):
            f = i / 14; l = side * (1.1 - .72 * abs(f - .35) * 1.3) * r.uniform(.7, 1.12); p, B = branch(r, *q[i], A[i] + e * r.uniform(.75, 1.2) * (1.12 - .5 * f), l, -e * r.uniform(.1, .5) + droop, 9); tw.append((p, B, 1.))
            for j in (3, 5, 7):
                if r.random() < .8: g = r.choice([-1, 1]); p2, B2 = branch(r, *p[j], B[j] + g * r.uniform(.5, 1.0), l * r.uniform(.25, .5), -g * .3, 5); tw.append((p2, B2, .7))
    tw.append((q[8:], A[8:], 1.)); order = [(k, i) for k, (p, B, z) in enumerate(tw) for i in range(1, len(p))]; r.shuffle(order); s.twig(trunk, 11, 4, BARK)
    for p, B, z in tw: s.twig(p, 5 * z, 1.6, BARK)
    def leaves(k, i, back):
        p, B, z = tw[k]; end = i >= len(p) - 2
        for _ in range((4 if end else 2) if r.random() < dense else 1):
            x, y = p[i]; t = r.uniform(0, 1); x += (p[i - 1][0] - x) * t; y += (p[i - 1][1] - y) * t; an = B[i] + (r.normal(0, .75) if end else r.choice([-1, 1]) * r.uniform(.5, 1.35)); l = leaf * r.uniform(.72, 1.22); X, Y = x + math.sin(an) * l, y - math.cos(an) * l
            if min(x, X) < 14 + 60 * math.sin(y * .013 + seed) ** 2 or max(x, X) > C - 14 - 60 * math.sin(y * .011) ** 2 or Y < 12 + 50 * math.sin(x * .012) ** 2 or max(y, Y) > C - 4: continue
            s.put(L[r.integers(len(L))], x, y, an, l, r, tone(r) * (.55 if back else .98) * [1.0, 1.10, 1.32], dip=r.normal(0, .3))
    for k, i in order: leaves(k, i, True)
    for k, i in order: leaves(k, i, False)
    return s.done()
def ivy(seed):
    r = np.random.default_rng(seed); s = Cell(); G = [sprite("shrub_01", "textures/*diff*", "textures/*nor_gl*", None, q, 0, IVY, 300) for q in ((960, 30, 1470, 800), (460, 860, 960, 1560), (1470, 820, 1900, 1480))]; tw = []
    for a in (-.75, -.42, -.12, .16, .45, .8): q, A = branch(r, C / 2 + a * 90, C - 2, a * .8, r.uniform(800, 1000), -a * .55, 16, .16); tw.append((q, A)); s.twig(q, 7, 2.5, BARK)
    for back in (1, 0):
        o = [(k, i) for k in range(6) for i in range(1, 17)]; r.shuffle(o)
        for k, i in o:
            for e in (-1, 1):
                if r.random() < .12: continue
                (x, y), an = tw[k][0][i], tw[k][1][i] + e * r.uniform(.5, 1.6); st = r.uniform(12, 34); x += math.sin(an) * st; y -= math.cos(an) * st; l = r.uniform(62, 112) * (1.15 - .4 * i / 16); X, Y = x + math.sin(an) * l, y - math.cos(an) * l
                if min(x, X) < 26 or max(x, X) > C - 26 or min(y, Y) < 14 or max(y, Y) > C: continue
                s.put(G[r.integers(3)], x, y, an + r.normal(0, .3), l, r, tone(r, .42, .72, .06) * (.6 if back else 1) * [.72, .82, .8], wide=1.12, tilt=r.normal(0, .35), dip=r.normal(0, .25))
    return s.done()
def frond(seed):
    """Bracken: one scanned compound frond per side branch, stem at the foot."""
    r = np.random.default_rng(seed); s = Cell(); J = lambda q, t: sprite("jacaranda_tree", "textures/*leaves_diff*", "textures/*leaves_nor*", "leaves_alpha.png", q, t, None, 700); G = [J((330, 46, 2025, 967), 90), J((501, 1207, 2048, 2038), -90)]
    s.twig([(512, 1023), (508, 700), (514, 400), (512, 40)], 11, 3, (.30, .31, .12))
    for i in range(21):
        t = i / 20; y = 900 - 850 * t; l = 440 * min(1, .55 + 2.4 * t) * (1 - t) ** .78 + 26
        for e in (-1, 1): a = e * (1.42 - .5 * t) + r.normal(0, .04); s.put(G[r.integers(2)], 512 - math.sin(a) * l * .17, y + math.cos(a) * l * .17 + r.normal(0, 5), a, l * r.uniform(1.05, 1.2), r, tone(r, .72, 1.0, .05) * [.80, .98, .72], wide=.44, tilt=r.normal(0, .2), shadow=.3)
    return s.done()
def needles(seed):
    r = np.random.default_rng(seed); s = Cell(); F = [sprite("fir_tree_01", "textures/*twig_diff*", "textures/*twig_nor*", "twig_alpha.png", q, 0, None, 420) for q in ((625, 819, 1320, 1589), (1298, 926, 1961, 1700), (1336, 82, 1921, 755), (387, 95, 878, 638))]
    q, A = branch(r, 512, 1022, 0, 760, .1, 14, .05); tw = [(q, A)]
    for i in range(2, 14):
        for e in (-1, 1): l = (420 * (1 - i / 14) ** .7 + 60) * r.uniform(.8, 1.1); tw.append(branch(r, *q[i], A[i] + e * r.uniform(.85, 1.1), l, e * .22, 7, .06))
    for p, B in tw: s.twig(p, 8 if p is q else 4, 2, BARK)
    for back in (1, 0):
        o = [(k, i) for k in range(len(tw)) for i in range(1, len(tw[k][0]))]; r.shuffle(o)
        for k, i in o:
            (x, y), an = tw[k][0][i], tw[k][1][i]
            l = r.uniform(120, 185); an += r.normal(0, .35); x -= math.sin(an) * l * .35; y += math.cos(an) * l * .35
            if not (28 < x + math.sin(an) * l < C - 28 and 14 < y - math.cos(an) * l and y < C): continue
            s.put(F[r.integers(4)], x, y, an, l, r, tone(r, .8, 1.2, .05) * (.55 if back else 1.05) * [.88, 1., .95], tilt=r.normal(0, .35))
    return s.done()
MOSS = ((1293, 328, 1606, 945), (1442, 1321, 1779, 1811), (539, 1334, 875, 1824), (998, 1278, 1244, 1821), (114, 1318, 421, 1713))
def mosses(q, t=0): return [sprite("moss_01", "textures/*diff*", "textures/*nor*", "Alpha.png", b, t, None, 300) for b in q]
def beard(seed):
    """Old man's beard. The foot of the picture is the end tied to the branch."""
    r = np.random.default_rng(seed); s = Cell(); T = mosses(((555, 127, 720, 470), (868, 112, 1048, 470)))
    for k in range(120):
        x = 512 + r.normal(0, 150); L = r.uniform(.3, 1.) * 980 * max(.1, 1 - abs(x - 512) / 520); y = 1020; an = r.normal(0, .05); v = r.uniform(.8, 1.35) * (.55 + .45 * k / 120)
        while y > 1020 - L:
            l = r.uniform(110, 170); s.put(T[r.integers(2)], x, y, an, l, r, np.array([1.45, 1.5, 1.05]) * v, wide=.62, shadow=.25); y -= l * .55; x += math.sin(an) * l * .55; an = an * .7 + r.normal(0, .10)
    return s.done()
def small(seed):
    """Four half-size pictures: moss tuft, dry leaves on the ground, clover-like cover, bare twigs."""
    r = np.random.default_rng(seed); H = C // 2; o, n = np.zeros((C, C, 4), "u1"), np.zeros((C, C, 3), "u1")
    a = Cell(H); G = mosses(MOSS)
    for k in range(150): f = k / 150; x = 256 + r.normal(0, 95); a.put(G[r.integers(5)], x, 510 - 60 * (1 - f) * r.random(), (x - 256) / 260 + r.normal(0, .2), r.uniform(150, 330) * (1.1 - .45 * f) * max(.35, 1 - ((x - 256) / 270) ** 2), r, tone(r, .55, 1.15, .05) * (.55 + .5 * f))
    b = Cell(H); D = [sprite("island_tree_01", "textures/*leaves_diff*", "textures/*leaves_nor*", "leaves_alpha.png", q, 0, m, 260) for q in ((739, 62, 989, 740), (1421, 41, 1671, 848), (337, 41, 691, 803)) for m in (OAK, OAK, None)]
    for k in range(120): x, y = 256 + 215 * math.sqrt(r.random()) * np.array([math.cos(k * 2.4), math.sin(k * 2.4)]); g = r.uniform(.45, 1.); m = r.random(); l = r.uniform(48, 82); an = r.uniform(0, 6.28); b.put(D[r.integers(9)], x - math.sin(an) * l / 2, y + math.cos(an) * l / 2, an, l, r, np.array([1.55, .80, .62]) * g if m < .55 else np.array([1.05, .62, .55]) * g * .8, tilt=r.normal(0, .5), shadow=.55)
    c = Cell(H); S = [sprite("shrub_01", "textures/*diff*", "textures/*nor_gl*", None, q, 0, m, 240) for q, m in (((960, 30, 1470, 800), None), ((460, 860, 960, 1560), IVY), ((1470, 820, 1900, 1480), IVY))]
    LEAF = [(.10, .04), (.16, .55), (.28, .95), (.42, .98), (.60, .76), (.80, .36), (.985, .03)]; S[0] = sprite("shrub_01", "textures/*diff*", "textures/*nor_gl*", None, (960, 30, 1470, 800), 0, LEAF, 240)
    for k in range(210): z = 225 * math.sqrt(1 - k / 210) * r.uniform(.7, 1.); t = k * 2.4; l = r.uniform(34, 66); x, y = 256 + z * math.cos(t) * .86, 256 + z * math.sin(t) * .86; an = t + 1.57 + r.normal(0, .7); c.put(S[r.integers(3)], x, y, an, l, r, tone(r, .40, .82, .08) * [.78, .92, .85] * (.55 + .45 * k / 210), shadow=.45)
    d = Cell(H)
    for k in range(6):
        q, A = branch(r, 256 + r.normal(0, 22), 510, r.normal(0, .35), r.uniform(330, 500), r.normal(0, .5), 12, .16); d.twig(q, 6, 1.6, BARK)
        for i in range(3, 12):
            for _ in range(2): p, B = branch(r, *q[i], A[i] + r.choice([-1, 1]) * r.uniform(.4, 1.1), r.uniform(50, 150), 0, 6, .2); d.twig(p, 2.8, 1.2, BARK)
    for k, z in enumerate((a, b, c, d)): i, j = z.done(); y, x = k // 2 * H, k % 2 * H; o[y:y + H, x:x + H] = i; n[y:y + H, x:x + H] = j
    return o, n
JOBS = [(spray, 11, 850, 350, 70, .5), (ivy, 5), (frond, 3), (needles, 4), (beard, 6), (spray, 29, 860, 330, 64, .4), (spray, 47, 900, 290, 74, .35, .10), (small, 8)]
def run(j): return j[0](*j[1:])
if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    with Pool(4) as p: R = p.map(run, JOBS, 1)
    A = np.zeros((2 * C, 4 * C, 4), "u1"); N = np.zeros((2 * C, 4 * C, 3), "u1")
    for i, (a, n) in enumerate(R): y, x = i // 4 * C, i % 4 * C; A[y:y + C, x:x + C] = a; N[y:y + C, x:x + C] = n
    Image.fromarray(A).save(f"{OUT}/forest_leaves.png", compress_level=4); Image.fromarray(N).save(f"{OUT}/forest_leaves_nor.png", compress_level=4)
    bg = Image.new("RGB", (4 * C, 2 * C), (150, 160, 175)); im = Image.fromarray(A); bg.paste(im.convert("RGB"), mask=im.split()[3]); bg.resize((2048, 1024), Image.LANCZOS).save(f"{OUT}/../atlas_view.jpg")
    print("cover", [round(float((a[..., 3] > 90).mean()), 2) for a, n in R])
