"""Parts of Hearthhaven buildings. Set housekit.K to the Kit being filled."""
import math
import numpy as np
from lbkit import *
Z = np.array([0, 0, 1.0]); J, PITCH = 0.45, 1.02; K = Kit(4); rng = K.rng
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


def materials(TEX):
    T = lambda n, **k: textured("lb_" + n, f"{TEX}/lb_{n}", **k); L = lambda nm, n, c: textured("lb_" + nm, f"{TEX}/lb_{n}", colour=c)
    return dict(stone=T("stone", colour=(.80, .82, .87)), brick=T("brick", colour=(1.12, 1.22, 1.25)), plaster=T("plaster", colour=(.88, .87, .84)), oak=T("oak", colour=(1.55, 1.78, 2.05)), grey=L("oak_grey", "oak", (1.75, 2.25, 2.9)), slate=T("slate", colour=(.60, .61, .64)), iron=plain("lb_iron", (.045, .043, .042), .45, .9), steel=plain("lb_steel", (.36, .36, .37), .33, 1),
        glass=plain("lb_glass", (.035, .05, .07), .08, .1), cloth=plain("lb_cloth_red", (.085, .022, .016), .95), canvas=L("canvas", "linen", (.80, .74, .66)), red=L("canvas_red", "linen", (.34, .10, .085)), sack=L("sack", "linen", (.42, .31, .21)), leather=L("leather", "leather", (.6, .55, .5)), paper=plain("lb_paper", (.72, .63, .46), .95), glow=plain("lb_flame", (1, .52, .16), glow=14), ember=plain("lb_ember", (1, .20, .03), glow=9), coal=plain("lb_coal", (.02, .018, .017), .9), meat=plain("lb_meat", (.30, .07, .04), .4), fruit=plain("lb_fruit", (.40, .13, .03), .45))
def lathe(mat, c, prof, k=16, tint=1., stave=.0, axis=None):
    c = np.asarray(c, float); M = np.eye(3) if axis is None else (lambda z: np.stack([(x := unit(np.cross(z, [0.31, .2, .93]))), np.cross(z, x), z], 1))(unit(axis)); pr = np.array(prof, float); n = len(pr)
    for j in range(k):
        a, b = 2 * np.pi * (j + stave) / k, 2 * np.pi * (j + 1 - stave) / k; P = np.concatenate([np.c_[np.cos(q) * pr[:, 0], np.sin(q) * pr[:, 0], pr[:, 1]] for q in (a, b)]) @ M.T + c; F = [[i, n + i, n + i + 1, i + 1] for i in range(n - 1)]; w = 2 * np.pi * pr[:, 0].max() / k; U = [np.array([[0, pr[i, 1]], [w, pr[i, 1]], [w, pr[i + 1, 1]], [0, pr[i + 1, 1]]]) + [j * .37, 0] for i in range(n - 1)]; K.add(mat, P, F, U, tint if not stave else np.asarray(tint) * rng.uniform(.7, 1.2))
def sheet(mat, G, scale=1.5, tint=1.):
    G = np.asarray(G, float); r, c = G.shape[:2]; i = lambda a, b: a * c + b; F, U = [], []
    for a in range(r - 1):
        for b in range(c - 1): F.append([i(a, b), i(a, b + 1), i(a + 1, b + 1), i(a + 1, b)]); U.append(np.array([[b, a], [b + 1, a], [b + 1, a + 1], [b, a + 1]]) * [scale * np.linalg.norm(G[0, -1] - G[0, 0]) / c, scale * np.linalg.norm(G[-1, 0] - G[0, 0]) / r])
    K.add(mat, G.reshape(-1, 3), F, U, tint)
