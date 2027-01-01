"""Hearthhaven guild hall, after "Hearthhaven Training Square". Usage: build_guild_hall.py <tex dir> <out dir> [quick]"""
import sys, os, math
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lbkit import *
TEX, OUT = sys.argv[1:3]; QUICK = len(sys.argv) > 3
reset(); K = Kit(4); rng = K.rng; Z = np.array([0, 0, 1.0])
G, U, J, PITCH = 3.5, 3.1, 0.45, 1.02          # ground floor, upper floor, overhang, roof slope
W, LA, LB = 8.0, 13.0, 17.0                    # wing width; wing A runs to y=-LA, wing B to x=LB
EAVE = G + U; HALF = W / 2 + J

STONE = [(1.0, .97, .92), (.80, .81, .82), (1.10, 1.04, .93), (.64, .65, .67), (.92, .86, .77)]
SLATE = [(.82, .85, .90), (.68, .71, .76), (.95, .95, .95), (.58, .60, .63), (.92, .84, .74), (.78, .76, .70)]
pick = lambda c: c[rng.integers(len(c))]

def masonry(origin, u, n, length, height, doors=(), course=(.24, .40), run=(.34, .82), depth=.22):
    """Laid stones standing a little proud of a mortar wall, with arched openings."""
    o, u, n = np.asarray(origin, float), unit(u), unit(n)
    def blocked(a, b, z0, z1):
        for d, hw, h in doors:
            if b > d - hw - .20 and a < d + hw + .20 and z0 < h - hw: return True
            if z1 > h - hw - .1 and np.hypot(max(0, max(a - d, d - b)), max(0, z0 - (h - hw))) < hw + .20: return True
        return False
    z = 0.0
    while z < height - .02:
        h = min(rng.uniform(*course), height - z); h = height - z if height - z - h < .12 else h
        x = -rng.uniform(0, .3)
        while x < length:
            w = rng.uniform(*run); a, b = max(0, x), min(length, x + w)
            if b - a > .06 and not blocked(a, b, z, z + h):
                out = rng.uniform(-.015, .035)
                K.box("stone", o + u * (a + b) / 2 + Z * (z + h / 2) + n * (out - depth / 2 + .03), (b - a - .022, depth, h - .022), (u, n, Z), bevel=.028, jitter=.012, tint=pick(STONE))
            x += w
        z += h
    q = [o - n * .02, o + u * length - n * .02, o + u * length + Z * height - n * .02, o + Z * height - n * .02]
    if np.cross(q[1] - q[0], q[2] - q[0]) @ n < 0: q = [q[1], q[0], q[3], q[2]]
    K.quad("stone", q, tint=(.50, .47, .42))
    for d, hw, h in doors: door(o + u * d, u, n, hw, h)

def door(foot, u, n, hw, h):
    spring = h - hw; K.quad("stone", [foot - u * (hw + .5), foot + u * (hw + .5), foot + u * (hw + .5) + Z * (h + .3), foot - u * (hw + .5) + Z * (h + .3)], tint=(.5, .47, .42))
    for s in (-1, 1):
        z = 0
        while z < spring - .05:
            q = min(rng.uniform(.3, .45), spring - z); K.box("stone", foot + u * s * (hw + .13) + Z * (z + q / 2) + n * .02, (.27, .32, q - .02), (u, n, Z), bevel=.03, jitter=.01, tint=(1.02, .98, .9)); z += q
    for i in range(11):
        a = math.pi * (i + .5) / 11; r = u * math.cos(a) + Z * math.sin(a); t = np.cross(n, r)
        K.box("stone", foot + Z * spring + r * (hw + .15) + n * .03, (.33, (hw + .15) * math.pi / 11 - .015, .34), (r, t, n), bevel=.028, jitter=.008, tint=(1.05, 1, .92))
    m = 7
    for i in range(m):
        x = -hw + (i + .5) * 2 * hw / m; top = spring + math.sqrt(max(0, hw * hw - x * x)) - .02
        K.box("oak", foot + u * x + Z * top / 2 + n * .035, (2 * hw / m - .012, .06, top), (u, n, Z), tint=(.80, .62, .48))
    for z in (.5, spring): K.box("iron", foot + Z * z + n * .075, (2 * hw * .92, .015, .07), (u, n, Z))
    K.box("iron", foot + u * hw * .62 + Z * 1.05 + n * .10, (.05, .06, .16), (u, n, Z))

def window(c, u, n, w, h):
    K.box("glass", c - n * .03, (w, .02, h), (u, n, Z), bevel=0)
    for s in (-1, 1):
        K.box("oak", c + u * s * (w / 2 + .04) + n * .04, (.09, .15, h + .16), (u, n, Z), tint=(.75, .68, .6))
        K.box("oak", c + Z * s * (h / 2 + .05) + n * (.06 if s < 0 else .04), (w + (.3 if s < 0 else .2), .20 if s < 0 else .15, .09), (u, n, Z), tint=(.75, .68, .6))
    K.box("oak", c + n * .0, (.05, .06, h), (u, n, Z), tint=(.7, .6, .5))
    k = .19                                              # leaded diamonds
    for sgn in (-1, 1):
        for i in range(-int((w + h) / k) - 1, int((w + h) / k) + 2):
            t = [(x, z) for x, z in ((-w / 2, sgn * (-w / 2) + i * k), (w / 2, sgn * (w / 2) + i * k)) if abs(z) <= h / 2]
            t += [(sgn * (z - i * k), z) for z in (-h / 2, h / 2) if abs(z - i * k) < w / 2]
            if len(t) >= 2: K.beam("iron", c + u * t[0][0] + Z * t[0][1] - n * .012, c + u * t[1][0] + Z * t[1][1] - n * .012, .012, .012, n, bevel=0, jitter=0)

def frame(origin, u, n, length, height, bays, windows):
    """Timber framing: posts, rails and braces over brick or plaster, with some bays holding windows."""
    o, u, n = np.asarray(origin, float), unit(u), unit(n); wood = (.86, .80, .74)
    at = lambda x, z, d=0.0: o + u * x + Z * z + n * d
    for z, d in ((.12, .24), (height - .11, .22)): K.beam("oak", at(-.12, z, .04), at(length + .12, z, .04), d, .24, n, tint=wood, bevel=.02)
    step = length / bays; mid = height * .34
    for i in range(bays + 1): K.beam("oak", at(i * step, .2, .03), at(i * step, height - .2, .03), .24 if i in (0, bays) else .17, .20, n, tint=wood, bevel=.018)
    for i in range(bays):
        a, b = i * step, (i + 1) * step; win = i in windows
        K.beam("oak", at(a, mid, .02), at(b, mid, .02), .14, .16, n, tint=wood)
        low = "brick" if rng.random() < .62 else "plaster"; high = "brick" if rng.random() < .40 else "plaster"
        for m, z0, z1 in ((low, .2, mid), (high, mid, height - .15)):
            q = [at(a, z0, -.02), at(b, z0, -.02), at(b, z1, -.02), at(a, z1, -.02)]
            if np.cross(q[1] - q[0], q[2] - q[0]) @ n < 0: q = [q[1], q[0], q[3], q[2]]
            K.quad(m, q, 1.4 if m == "brick" else 2.6, rng.uniform(.88, 1.08))
        if win: window(at((a + b) / 2, mid + (height - .3 - mid) * .5 + .02, .03), u, n, min(.86, step - .42), height - mid - .62)
        elif i in (0, bays - 1): K.beam("oak", at(a + .1, .25 if i == 0 else height - .25, .02), at(b - .1, height - .25 if i == 0 else .25, .02), .15, .13, n, tint=wood)
        elif rng.random() < .55:
            s = rng.random() < .5; K.beam("oak", at(a + .08, mid if s else height - .25, .015), at(b - .08, height - .25 if s else mid, .015), .13, .12, n, tint=wood)
    j = max(2, int(length / .62))
    for i in range(j + 1): K.box("oak", at(i * length / j, -.12, -J / 2 + .06), (.16, J + .35, .20), (u, n, Z), tint=(.72, .64, .56), jitter=.01)

roofA = lambda x, y: EAVE + (HALF - np.abs(x - W / 2)) * PITCH          # wing A, ridge along Y
roofB = lambda x, y: EAVE + (HALF - np.abs(y - W / 2)) * PITCH
def slates(p0, run, up, length, slope, hide=None, w=(.24, .46), gap=.27, lift=.0):
    """Overlapping slates. p0 is an eave corner, `run` goes along the eave and `up` climbs the roof."""
    run, up = unit(run), unit(up); n = unit(np.cross(run, up)); n = n if n[2] > 0 else -n
    rows = int(math.ceil(slope / gap)); tilt = unit(up * 1 + n * -.075); nn = unit(np.cross(run, tilt)); nn = nn if nn[2] > 0 else -nn
    for r in range(rows):
        x = -rng.uniform(0, .3)
        while x < length:
            ww = rng.uniform(*w); a, b = max(0, x), min(length, x + ww); x += ww
            if b - a < .05: continue
            h = min(.46, slope - r * gap + .05); c = p0 + run * (a + b) / 2 + up * (r * gap + h / 2 - .05 + rng.uniform(-.022, .022)) + n * (.055 + lift + rng.uniform(0, .014))
            if hide and hide(c): continue
            K.box("slate", c, (b - a - .012, h, .030), (run, tilt, nn), bevel=0, jitter=.010, tint=pick(SLATE), spread=.24)
def verge(foot, top, along, n):   # barge board along a gable edge
    K.beam("oak", foot, top, .30, .09, along, tint=(.74, .66, .58), bevel=.015)

def gable(o, u, n, length):
    """Boarded gable end with a king post and braces. o is the left foot at eave height."""
    o, u, n = np.asarray(o, float), unit(u), unit(n); half = length / 2; rise = half * PITCH; x = 0
    while x < length:
        w = min(rng.uniform(.17, .28), length - x); top = (half - abs(x + w / 2 - half)) * PITCH - .06
        if top > .1: K.box("oak", o + u * (x + w / 2) + Z * top / 2 + n * rng.uniform(-.01, .012), (w - .012, .05, top), (u, n, Z), tint=(1.0, .88, .76), spread=.3)
        x += w
    at = lambda x, z: o + u * x + Z * z + n * .08; wood = (.78, .70, .62)
    K.beam("oak", at(.16, .08), at(length - .16, .08), .26, .22, n, tint=wood, bevel=.02)
    K.beam("oak", at(half, .1), at(half, rise - .12), .20, .16, n, tint=wood); zc = rise * .56
    K.beam("oak", at(half - (rise - zc) / PITCH + .16, zc), at(half + (rise - zc) / PITCH - .16, zc), .19, .15, n, tint=wood)
    for s in (-1, 1): K.beam("oak", at(half + s * half * .68, .15), at(half + s * .12, zc - .05), .16, .13, n, tint=wood)

def dormer(face, up_h, n, u):
    """A small gabled window. `face` is the foot of its front, n points out of the roof (level)."""
    w, h, d = 1.25, 1.15, 2.0; u, n = unit(u), unit(n); P = .85
    window(face + Z * (h * .55) + n * .02, u, n, .66, .74)
    for s in (-1, 1):
        K.box("oak", face + u * s * (w / 2 - .11) + Z * h / 2, (.22, .12, h), (u, n, Z), tint=(1, .88, .76)); k = 6
        for i in range(k): K.box("oak", face + u * s * w / 2 - n * (i + .5) * d / k + Z * h / 2, (.05, d / k - .01, h), (u, n, Z), tint=(.95, .84, .74), spread=.3)
    K.box("oak", face + Z * .07 + n * .03, (w + .2, .16, .16), (u, n, Z), tint=(.75, .68, .6)); m = 7
    for i in range(m):
        x = -w / 2 + (i + .5) * w / m; t = (w / 2 - abs(x)) * P + .14; K.box("oak", face + u * x + Z * (h + t / 2 - .08), (w / m - .01, .06, t), (u, n, Z), tint=(1, .88, .76), spread=.3)
    e = w / 2 + .20
    for s in (-1, 1):
        up = unit(-u * s + Z * P); L = e * math.sqrt(1 + P * P); slates(face + u * s * e + Z * (h - .20 * P) + n * .24, -n, up, d + .4, L, w=(.18, .32), gap=.21)
        K.beam("oak", face + u * s * e + Z * (h - .20 * P) + n * .24, face + Z * (h + w / 2 * P) + n * .24, .15, .06, n, tint=(.74, .66, .58))
    K.beam("slate", face + Z * (h + w / 2 * P + .07) + n * .27, face + Z * (h + w / 2 * P + .07) - n * d, .2, .06, Z, tint=(.7, .73, .8))

def chimney(x, y, w, z0, z1):
    for n, u in (((1, 0, 0), (0, 1, 0)), ((-1, 0, 0), (0, 1, 0)), ((0, 1, 0), (1, 0, 0)), ((0, -1, 0), (1, 0, 0))):
        n, u = np.array(n, float), np.array(u, float); masonry(np.array([x, y, z0]) + n * w / 2 - u * w / 2, u, n, w, z1 - z0, course=(.18, .28), run=(.25, .5), depth=.18)
    for k, (g, h) in enumerate(((.22, .16), (.10, .12))): K.box("stone", (x, y, z1 + .08 + k * .14), (w + g, w + g, h), bevel=.03, jitter=.015, tint=(.85, .84, .8))
    for i in (-1, 1):
        for j in (-1, 1): K.box("stone", (x + i * w * .32, y + j * w * .32, z1 + .42), (.2, .2, .34), bevel=.02, jitter=.01, tint=(.7, .68, .65))
    K.box("slate", (x, y, z1 + .63), (w * 1.05, w * 1.05, .07), bevel=.01, jitter=.02)

X, Y = np.array([1., 0, 0]), np.array([0, 1., 0])
# ground floor
masonry((W, -LA, 0), Y, X, LA, G, doors=[(8.9, .78, 2.55)]); masonry((0, -LA, 0), X, -Y, W, G)
masonry((W, 0, 0), X, -Y, LB - W, G, doors=[(3.1, .78, 2.55)]); masonry((LB, 0, 0), Y, X, W, G)
masonry((0, -LA, 0), Y, -X, LA + W, G); masonry((0, W, 0), X, Y, LB, G)
for x, y in ((W, -LA), (0, -LA), (LB, 0), (LB, W)):                    # large corner stones
    z = 0; i = 0
    while z < G - .1:
        h = min(.42, G - z); a, b = (.74, .46) if i % 2 else (.46, .74)
        K.box("stone", (x - np.sign(x - 1) * (a / 2 - .07), y - np.sign(y + .1 if y <= 0 else 1) * (b / 2 - .07), z + h / 2), (a, b, h - .02), bevel=.035, jitter=.01, tint=(1.02, .98, .9)); z += h; i += 1
# upper floor
frame((W + J, -LA - J, G), Y, X, LA, U, 9, {1, 3, 5, 7}); frame((-J, -LA - J, G), X, -Y, W + 2 * J, U, 7, {1, 5})
frame((W + J, -J, G), X, -Y, LB - W, U, 7, {1, 3, 5}); frame((LB + J, -J, G), Y, X, W + 2 * J, U, 7, {1, 5})
frame((-J, -LA - J, G), Y, -X, LA + W + 2 * J, U, 14, {2, 5, 8, 11}); frame((-J, W + J, G), X, Y, LB + 2 * J, U, 12, {2, 5, 8})
for p, n in (((W + J, -LA), X), ((W + J, -4.4), X), ((LB, -J), -Y), ((LB + J, W), X), ((LB + J, 0), X), ((W, -LA - J), -Y), ((0, -LA - J), -Y)):
    b = np.array([*p, 0.]); K.beam("oak", b - n * (J - .06) + Z * (G - .95), b - n * .05 + Z * (G - .15), .18, .2, np.cross(n, Z), tint=(.72, .64, .56))
# roof: each slate hides where the other wing's roof is higher
ov = .55; e = HALF + .30; ez = EAVE - .30 * PITCH; sl = e * math.sqrt(1 + PITCH ** 2)
hidA = lambda c: 0 - J < c[1] < W + J and c[0] > -J and roofB(c[0], c[1]) > c[2] - .06 and c[1] > -e + W / 2
hidB = lambda c: c[1] > -LA and abs(c[0] - W / 2) < e and roofA(c[0], c[1]) > c[2] - .06
for s in (-1, 1):
    slates(np.array([W / 2 + s * e, -LA - J - ov, ez]), Y, unit(-X * s + Z * PITCH), LA + W + 2 * J + ov, sl, hidA)
    slates(np.array([-J, W / 2 + s * e, ez]), X, unit(-Y * s + Z * PITCH), LB + 2 * J + ov, sl, hidB)
ridge = EAVE + HALF * PITCH
for a, b in (((W / 2, -LA - J - ov), (W / 2, W / 2)), ((W / 2, W / 2), (LB + J + ov, W / 2))):
    a, b = np.array([*a, ridge + .10]), np.array([*b, ridge + .10]); k = int(np.linalg.norm(b - a) / .42); d = unit(b - a)
    for i in range(k): K.box("slate", a + (b - a) * (i + .5) / k + Z * rng.uniform(-.01, .01), (.44, .34, .09), (d, np.cross(Z, d), Z), bevel=.03, jitter=.012, tint=pick(SLATE))
valley = np.array([W + J + .30, -J - .30, ez + .06]); K.beam("slate", valley, np.array([W / 2, W / 2, ridge + .06]), .34, .04, Z, tint=(.55, .57, .6))
gable((-J, -LA - J, EAVE), X, -Y, W + 2 * J); gable((LB + J, -J, EAVE), Y, X, W + 2 * J); gable((-J, W + J, EAVE), X, Y, W + 2 * J); gable((-J, -J, EAVE), Y, -X, W + 2 * J)
for s in (-1, 1):
    verge(np.array([W / 2 + s * e, -LA - J - ov, ez]), np.array([W / 2, -LA - J - ov, ridge]), Y, None); verge(np.array([LB + J + ov, W / 2 + s * e, ez]), np.array([LB + J + ov, W / 2, ridge]), X, None)
    for t in (.12, .5, .92):        # purlin ends carry the overhang
        q = W / 2 + s * e * (1 - t); z = ez + e * t * PITCH - .44
        K.box("oak", (q, -LA - J - ov / 2, z), (.16, ov + .2, .18), tint=(.72, .64, .56)); K.box("oak", (LB + J + ov / 2, q, z), (ov + .2, .16, .18), tint=(.72, .64, .56))
for i in range(int(LA / .6)): K.box("oak", (W + J + .12, -LA - J + .3 + i * .6, EAVE - .30), (.42, .11, .14), tint=(.72, .64, .56))
for i in range(int((LB - W) / .6)): K.box("oak", (W + J + .5 + i * .6, -J - .12, EAVE - .30), (.11, .42, .14), tint=(.72, .64, .56))
back = lambda d: EAVE + d * PITCH - .12
for y in (-9.6, -4.9): dormer(np.array([W + J - 1.05, y, back(1.05)]), 0, X, Y)
for x in (11.4, 15.0): dormer(np.array([x, -J + 1.05, back(1.05)]), 0, -Y, X)
chimney(2.5, -9.5, 1.15, EAVE + 1.4, ridge + 1.5); chimney(13.6, 6.0, 1.05, EAVE + 1.2, ridge + 1.3)

# dressing: banners, notice board, lamps
def banner(top, u, n, w, h, col):
    k = 10; P = []; F = []; UVs = []
    for i in range(k + 1):
        for s in (-1, 0, 1):
            z = h * i / k + (0 if i < k else (.25 if s == 0 else -.0) * -1); P.append(top + u * s * w / 2 - Z * z + n * (.24 + .05 * math.sin(i * .9 + s) * i / k))
    for i in range(k):
        for s in range(2): a = i * 3 + s; F.append([a, a + 3, a + 4, a + 1]); UVs.append(np.array([[s, i], [s, i + 1], [s + 1, i + 1], [s + 1, i]]) * .2)
    K.add(col, P, F, UVs); K.beam("oak", top - u * (w / 2 + .12) + n * .25, top + u * (w / 2 + .12) + n * .25, .05, .05, n)
banner(np.array([W + J, -7.95, G + U - .45]), Y, X + 0, .62, 2.9, "cloth"); banner(np.array([14.35, -J, G + U - .45]), X, -Y, .62, 2.9, "cloth"); banner(np.array([LB + J, 4.0, G + U - .45]), Y, X, .7, 3.0, "cloth")
b = np.array([14.4, -.5, 0]); 
for s in (-1, 1): K.beam("oak", b + X * s * 1.15, b + X * s * 1.15 + Z * 2.5, .13, .13, Y)
for i in range(8): K.box("oak", b + Z * (.92 + i * .185), (2.2, .05, .175), tint=(1.05, .9, .75), spread=.3)
K.box("oak", b + Z * 2.52, (2.65, .18, .12)); 
for i in range(15):
    a = rng.uniform(-.13, .13); u = np.array([math.cos(a), 0, math.sin(a)]); K.box("paper", b + np.array([-.84 + (i % 5) * .42 + rng.uniform(-.05, .05), -.035 - i * .001, 1.17 + (i // 5) * .44 + rng.uniform(-.05, .05)]), (rng.uniform(.2, .32), .004, rng.uniform(.26, .4)), (u, Y, np.cross(u, Y) * 1), bevel=0, spread=.2)
lamps = []
for p, n in (((W, -2.6, 2.45), X), ((9.7, 0, 2.45), -Y), ((W, -5.7, 2.45), X)):
    c = np.array(p) + n * .34; K.beam("iron", c - n * .34 + Z * .3, c + Z * .3, .03, .03, Z); K.box("iron", c + Z * .17, (.2, .2, .05)); K.box("iron", c - Z * .17, (.18, .18, .03)); K.box("glow", c, (.10, .10, .22))
    for i in (-1, 1):
        for j in (-1, 1): K.box("iron", c + np.array([i * .075, j * .075, 0]), (.018, .018, .32), bevel=0)
    lamps.append(c)

T = lambda n, **k: textured("lb_" + n, f"{TEX}/lb_{n}", **k)
M = dict(stone=T("stone", colour=(.80, .82, .87)), brick=T("brick", colour=(1.12, 1.22, 1.25)), plaster=T("plaster", colour=(.88, .87, .84)), oak=T("oak", colour=(1.55, 1.78, 2.05)), slate=T("slate", colour=(.60, .61, .64)), iron=plain("lb_iron", (.03, .03, .033), .45, .9),
         glass=plain("lb_glass", (.035, .05, .07), .08, .1), dark=plain("lb_dark", (.01, .009, .008), 1), cloth=plain("lb_cloth_red", (.085, .022, .016), .95), paper=plain("lb_paper", (.72, .63, .46), .95), glow=plain("lb_flame", (1, .52, .16), glow=14))
house = K.finish("guild_hall", M); tris = sum(sum(len(p.vertices) - 2 for p in o.data.polygons) for o in house); print("triangles", tris)
os.makedirs(OUT, exist_ok=True); export(f"{OUT}/guild_hall.glb", house)

# ground for the picture only
P = Kit(9); P.quad("stone", [(-30, -45, -.03), (45, -45, -.03), (45, 30, -.03), (-30, 30, -.03)], 2, (.45, .42, .36)); y = -26.
while y < 0:
    d = P.rng.uniform(.3, .5); x = 2. - P.rng.random()
    while x < 34:
        w = P.rng.uniform(.35, .75); P.box("stone", (x + w / 2, y + d / 2, P.rng.uniform(-.05, -.035)), (w - .03, d - .03, .12), bevel=.03, jitter=.015, tint=np.array(STONE[P.rng.integers(5)]) * .86); x += w
    y += d
P.finish("ground", M)
shoot(f"{OUT}/guild_hall.png", (27.5, -23, 7.6), (9.0, -3.0, 5.3), lens=36, size=(1000, 586) if QUICK else (1600, 937), samples=24 if QUICK else 96, sun=(50, 0, 72), sun_power=6.0, sun_colour=(1, .84, .62), sky=(.50, .60, .74), sky_power=.55, exposure=.25)
