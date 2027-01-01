"""Builds the big forest for Light Blade: giant old trees, tall canopy trees, undergrowth, and their leaf pictures.

Usage: python build_forest.py <folder>      (needs numpy and pillow)
Writes models/GiantTrees.glb. Metres, Y up. Every tree has four levels of detail: name, name_lod1, name_lod2, name_lod3.
The leaf pictures come from leaf_atlas.py, the scanned roots from scan_roots.py.
Wood vertex colours: R shade, G moss, B tone. Leaf vertex colours: RGB tint, A how far the wind moves it.
"""
import json, math, os, struct, sys
import numpy as np
OUT = sys.argv[1]; TX = os.path.join(OUT, "tex"); MD = os.path.join(OUT, "models")
A = np.array; PI2 = 2 * math.pi
def nrm(a): return a / (np.linalg.norm(a, axis=-1, keepdims=True) + 1e-9)

# ------------------------------------------------------------------ mesh and file
class Mesh:
    def __init__(s): s.S = {}
    def add(s, mat, v, uv, idx, n, c):
        S = s.S.setdefault(mat, dict(v=[], n=[], u=[], i=[], c=[], o=0)); v = np.asarray(v, float)
        S["v"].append(v); S["n"].append(nrm(np.asarray(n, float))); S["u"].append(np.asarray(uv, float)); S["i"].append(np.asarray(idx).reshape(-1, 3) + S["o"]); S["c"].append(np.asarray(c, float)); S["o"] += len(v)
    def tris(s): return sum(len(i) for S in s.S.values() for i in S["i"])
def write(path, items):
    bufs, views, acc, mats, mi, meshes, nodes, off = [], [], [], [], {}, [], [], 0
    def put(a, ct, ty, mm=False):
        nonlocal off
        b = np.ascontiguousarray(a).tobytes(); b += b"\0" * (-len(b) % 4); views.append(dict(buffer=0, byteOffset=off, byteLength=len(b))); bufs.append(b); off += len(b)
        d = dict(bufferView=len(views) - 1, componentType=ct, count=len(a), type=ty)
        if mm: d["min"], d["max"] = a.min(0).tolist(), a.max(0).tolist()
        acc.append(d); return len(acc) - 1
    for name, m in items.items():
        pr = []
        for mat, S in m.S.items():
            if mat not in mi: mi[mat] = len(mats); mats.append(dict(name=mat, doubleSided=True))
            at = dict(POSITION=put(np.concatenate(S["v"]).astype("f4"), 5126, "VEC3", True), NORMAL=put(np.concatenate(S["n"]).astype("f4"), 5126, "VEC3"),
                      TEXCOORD_0=put(np.concatenate(S["u"]).astype("f4"), 5126, "VEC2"), COLOR_0=put(np.clip(np.concatenate(S["c"]), 0, 1).astype("f4"), 5126, "VEC4"))
            pr.append(dict(attributes=at, indices=put(np.concatenate(S["i"]).astype("u4").ravel(), 5125, "SCALAR"), material=mi[mat]))
        meshes.append(dict(name=name, primitives=pr)); nodes.append(dict(name=name, mesh=len(meshes) - 1)); print("%-16s %6d triangles" % (name, m.tris()))
    g = dict(asset=dict(version="2.0"), scene=0, scenes=[dict(nodes=list(range(len(nodes))))], nodes=nodes, meshes=meshes, materials=mats, accessors=acc, bufferViews=views, buffers=[dict(byteLength=off)])
    j = json.dumps(g, separators=(",", ":")).encode(); j += b" " * (-len(j) % 4); b = b"".join(bufs)
    with open(path, "wb") as f: f.write(struct.pack("<4sII", b"glTF", 2, 28 + len(j) + len(b)) + struct.pack("<I4s", len(j), b"JSON") + j + struct.pack("<I4s", len(b), b"BIN\0") + b)

def noise(seed, f, n=7):
    r = np.random.default_rng(seed); D = nrm(r.normal(size=(n, 3))); P = r.uniform(0, PI2, n); K = f * r.uniform(.5, 1.9, n)
    return lambda p: np.sin((p @ D.T) * K + P).sum(-1) / n * 1.7
N1, N2, N3 = noise(1, .9), noise(2, 3.1), noise(3, 9.)

# ------------------------------------------------------------------ wood
def smooth(P, n):
    """Even points along a soft curve through the given ones."""
    P = np.asarray(P, float); Q = np.vstack([2 * P[0] - P[1], P, 2 * P[-1] - P[-2]]); out = []
    for t in np.linspace(0, len(P) - 1 - 1e-6, n):
        i = int(t); u = t - i; a, b, c, d = Q[i:i + 4]; out.append(.5 * (2 * b + (c - a) * u + (2 * a - 5 * b + 4 * c - d) * u * u + (3 * b - a - 3 * c + d) * u ** 3))
    return A(out)
def wood(m, mat, P, rad, k, uv=(2, .4), shape=None, moss=.5, low=0., shade=None):
    """A tube. rad is one radius per ring; shape(angles, ring) multiplies it; moss 0..1; low adds moss near the ground."""
    P = np.asarray(P, float); n = len(P); T = nrm(np.gradient(P, axis=0)); u = A([1., 0, 0]) if abs(T[0][0]) < .8 else A([0, 0, 1.]); U = []
    for t in T: u = u - t * (u @ t); u = u / np.linalg.norm(u); U.append(u)
    U = A(U); B = np.cross(T, U); a = np.linspace(0, PI2, k + 1); R = np.repeat(np.asarray(rad, float)[:, None], k + 1, 1)
    if shape is not None: R = R * A([shape(a, i) for i in range(n)])
    V = (P[:, None] + (U[:, None] * np.cos(a)[None, :, None] + B[:, None] * np.sin(a)[None, :, None]) * R[..., None]).reshape(-1, 3)
    L = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]); uvs = np.stack([np.tile(a / PI2 * uv[0], n), np.repeat(-L * uv[1], k + 1) + np.tile(a / PI2 * round(uv[0] * .37), n)], 1)      # the slant keeps knots out of rows
    i, j = np.meshgrid(np.arange(n - 1), np.arange(k), indexing="ij"); o = (i * (k + 1) + j).ravel(); I = np.concatenate([np.stack([o, o + k + 1, o + 1], 1), np.stack([o + 1, o + k + 1, o + k + 2], 1)])
    N = np.zeros_like(V); f = np.cross(V[I[:, 1]] - V[I[:, 0]], V[I[:, 2]] - V[I[:, 0]])
    for c in range(3): np.add.at(N, I[:, c], f)
    e = np.arange(n) * (k + 1); s = N[e] + N[e + k]; N[e] = s; N[e + k] = s
    if ((V - np.repeat(P, k + 1, 0)) * N).sum() < 0: I = I[:, [0, 2, 1]]; N = -N
    N = nrm(N); g = np.clip(moss * (.95 * N[:, 1] + .75 * N1(V) + .4 * N2(V) + .25) + low * np.exp(-np.maximum(V[:, 1], 0) / 1.6) * np.clip(.75 + 1.1 * N1(V * 1.3) + .8 * N2(V), 0, 1.6), 0, 1)
    dent = np.clip(.72 + .5 * (R / R.mean(1, keepdims=True) - .75), .25, 1).ravel(); sh = dent if shade is None else dent * shade(V)
    m.add(mat, V, uvs, I, N, np.stack([sh, g, np.clip(.5 + .3 * N1(V * 1.7) + .15 * N3(V), 0, 1), np.zeros(len(V))], 1))

# ------------------------------------------------------------------ cards
def card(m, mat, p, d, up, w, h, c0, tint, bend=.2, wind=1., segs=2, pull=.75, cup=0.):
    """A bent leaf card growing from p along d. Its normals point away from c0, so a whole crown is shaded as one round shape.
    cup folds the two halves up like a shallow gutter, which stops a spray from reading as a flat sheet."""
    d = nrm(d); s = nrm(np.cross(d, up)); f = np.cross(s, d); f = f * np.sign(f[1] + 1e-6); cols = A([-1., 0., 1.]) if cup else A([-1., 1.]); K = len(cols)
    t = np.repeat(np.linspace(0, 1, segs + 1), K); e = np.tile(cols, segs + 1); u0, v0, z = RECT[mat][int(abs(p[0] * 7.3 + p[2] * 3.1) * 10) % len(RECT[mat])]
    V = p + d * (h * t)[:, None] + s * (w * .5 * e * (1 - .12 * abs(cup)))[:, None] + f * (cup * w * .5 * (np.abs(e) - .5) + (abs(cup) * h * .10) * np.sin(t * 5 + p[0]))[:, None] - A([0, 1., 0]) * (bend * h * t * t)[:, None]
    N = nrm(V - c0) * pull + (f - s * (e * cup * 1.6)[:, None]) * (1 - pull); I = [q for k in range(segs) for j in range(K - 1) for q in ([k * K + j, k * K + j + 1, k * K + K + j], [k * K + j + 1, k * K + K + j + 1, k * K + K + j])]
    m.add("DF_Leaves", V, np.stack([(u0 + z * (.5 + .485 * e)) / 4, (v0 + z * (.985 - .97 * t)) / 2], 1), I, N, np.concatenate([np.tile(np.asarray(tint, float), (len(V), 1)), (wind * (.35 + .65 * t))[:, None]], 1))
# Column, row and size of every picture in the 4 x 2 leaf atlas.
RECT = {"leaf_old": [(0, 0, 1), (1, 1, 1), (2, 1, 1)], "ivy": [(1, 0, 1)], "frond": [(2, 0, 1)], "needle_old": [(3, 0, 1)], "moss": [(0, 1, 1)],
        "tuft": [(3, 1, .5)], "litter": [(3.5, 1, .5)], "creeper": [(3, 1.5, .5)], "twigs": [(3.5, 1.5, .5)]}
def rnd_up(r): return nrm(r.normal(size=3) + [0, 1.2, 0])
def tone(r, k, lo=.75, hi=1.1): v = k * r.uniform(lo, hi); return A([v * r.uniform(.9, 1.12), v, v * r.uniform(.8, 1.)])

# ------------------------------------------------------------------ trees
LOD = (dict(k=1., n=1., lv=9, cards=1., big=1., ivy=1.), dict(k=.42, n=.42, lv=1, cards=.40, big=1.45, ivy=.25), dict(k=.2, n=.24, lv=0, cards=.12, big=2.4, ivy=0.), dict(k=.12, n=.12, lv=-1, cards=.050, big=3.5, ivy=0.))
class Tree:
    """A skeleton of curved limbs made once, then turned into a mesh for each level of detail."""
    def __init__(s, seed): s.r = np.random.default_rng(seed); s.seed = seed; s.limbs, s.tips, s.roots, s.beards = [], [], [], []
    def limb(s, p, d, L, R, lv, last, up=.1, wild=.3, kids=(4, 4)):
        r = s.r; n = 7 if lv == 0 else 5; P = [A(p, float)]; d = nrm(A(d, float)); kink = nrm(r.normal(size=3))
        for i in range(n - 1):
            d = nrm(d + r.normal(0, wild, 3) * [1, .7, 1] + kink * .16 * math.sin(i * 2.1) + [0, up * (1 if i > 1 else -.4), 0]); P.append(P[-1] + d * L / (n - 1))
        P = A(P); s.limbs.append((P, R, R * (.36 if lv < last else .15), lv)); g = lambda t: P[int(t * (n - 1))] * (1 - (t * (n - 1)) % 1) + P[min(n - 1, int(t * (n - 1)) + 1)] * ((t * (n - 1)) % 1)
        if lv < last:
            for j in range(kids[lv]):
                t = .3 + .68 * (j + r.uniform(.2, .8)) / kids[lv]; i = min(n - 2, int(t * (n - 1))); fwd = nrm(P[i + 1] - P[i]); sd = nrm(np.cross(fwd, [0, 1., 0])) * (1 if j % 2 else -1)
                s.limb(g(min(t, .99)), fwd * .75 + sd * r.uniform(.5, 1.1) + [0, r.uniform(-.1, .55), 0], L * r.uniform(.42, .62) * (1.15 - .4 * t), R * (.62 - .25 * t), lv + 1, last, up, wild * 1.1, kids)
        else:
            for t in (.3, .5, .72, .99): s.tips.append((g(t), nrm(d + r.normal(0, .35, 3))))
        s.tips.append((P[-1], d))
        if lv == 1 and last == 2: s.tips.append((g(.6), d)); s.tips.append((g(.85), d))
        if lv <= 1:
            for j in range(5 if lv == 0 else 3): s.beards.append(g(r.uniform(.15, .95)) - [0, R * .3, 0])
    def trunk(s, P, rad, lobes, flare, reach, hollow=None, twist=.12, low=.5, moss=.4, knots=5, gnarl=.07):
        r = s.r; s.P, s.rad = A(P, float), A(rad, float); s.moss, s.low = moss, low; an = (np.arange(lobes) + r.uniform(-.28, .28, lobes)) * PI2 / lobes; st = r.uniform(.65, 1.25, lobes); wd = r.uniform(4, 9, lobes); R0 = rad[0]
        kn = [(r.uniform(0, PI2), r.uniform(.12, .55) * P[-1][1], r.uniform(.1, .22), r.uniform(.5, 1.1)) for _ in range(knots)]; s.hollow = hollow; s.R0 = R0
        def f(a, h):
            q = np.ones_like(a); hh = max(h, 0)
            q = q - .10 * math.exp(-hh / 1.1)
            for x, y, w in zip(an, st, wd):      # each root is a wall of its own that narrows toward the ground
                z = a - x - twist * h - .10 * math.sin(h * 1.7 + x * 5) * math.exp(-hh / 2); u = w * (1 + 2.6 * math.exp(-hh / 1.3)); q = q + y * flare * (.75 * math.exp(-hh / reach) + .95 * math.exp(-hh / (reach * .33))) * np.exp(u * (np.cos(z) - 1)) + .12 * y * np.exp(w * 1.2 * (np.cos(z) - 1))
            q = q + gnarl * np.sin(a * 5 + h * .8 + s.seed) + gnarl * .7 * np.sin(a * 9 - h * .9) + gnarl * .42 * np.sin(a * 17 + h * 1.9 + .8 * np.sin(h * 2.3)) + gnarl * .26 * np.sin(a * 29 - h * 1.3 + 1.1 * np.sin(h * 3.1 + 2))
            for x, y, z, w in kn: q = q + z * np.exp(5 * (np.cos(a - x) - 1) - ((h - y) / w) ** 2)
            if hollow: x, y, w, t = hollow; e = np.exp(-((((a - x + math.pi) % PI2) - math.pi) / w) ** 4 - ((h - y) / t) ** 4); rim = np.exp(-(((((a - x + math.pi) % PI2) - math.pi) / (w * 1.5)) ** 2 + ((h - y) / (t * 1.35)) ** 2)); q = q + .28 * rim - .95 * e
            return q
        s.f = f
        for x, y in zip(an, st):        # roots that crawl over the ground and fork
            for off, k in ((0., 1.), (r.choice([-1, 1]) * r.uniform(.22, .38), r.uniform(.45, .7))):
                s.root(x + off, R0 * (.95 + 1.05 * flare * y), R0 * r.uniform(2.3, 4.4) * y * k + 1.2, R0 * .24 * y * k + .04, 0)
    def root(s, ang, start, L, R, lv, p=None):
        """Starts deep inside the flare, sinks to half its thickness, dips under the soil and comes up again."""
        r = s.r; d = lambda a: A([math.cos(a), 0, -math.sin(a)]); n = 12; q = d(ang) * start * .55 + [0, R * .9, 0] if p is None else A(p, float); P = [q]; a = ang; w = r.uniform(0, 6); y0 = P[0][1]
        for i in range(1, n):
            a += r.normal(0, .21) + .10 * math.sin(i * 1.3 + w); t = i / (n - 1); q = q + d(a) * L / (n - 1); r1 = R * (1 - t) ** .8
            y = (y0 - R * .1) * max(0, 1 - 2.6 * t) ** 1.5 + r1 * (.12 + .62 * math.sin(i * 1.5 + w)) - .06 * t - .34 * max(0, t - .72) / .28; P.append(A([q[0], y, q[2]]))
        s.roots.append((A(P), R, lv))
        if lv < 2:
            for i in ((2, 4, 6, 8) if lv == 0 else (3, 6)):
                if r.random() < .82: s.root(a * .3 + ang * .7 + r.choice([-1, 1]) * r.uniform(.4, .95), 0, L * r.uniform(.35, .62), R * (1 - i / 11) ** .8 * r.uniform(.42, .72), lv + 1, P[i])
    def height_at(s, h): return A([np.interp(h, s.P[:, 1], s.P[:, k]) for k in range(3)])
    def surface(s, a, h, out=1.02):
        c = s.height_at(h); R = np.interp(h, s.P[:, 1], s.rad) * s.f(A([a]), h)[0]; return c + A([math.cos(a), 0, -math.sin(a)]) * R * out, A([math.cos(a), 0, -math.sin(a)])
    def mesh(s, lod, bark, leaf, size, per, sides=44, rings=46, tint=1., beard=("moss", .7, 2.0), ivy=0, ivytop=9., fern=0, inner=.55, droop=.22, flat=0.):
        q = LOD[lod]; r = np.random.default_rng(s.seed + 900 + lod); m = Mesh(); top = s.P[-1][1]
        hs = np.concatenate([np.linspace(-.5, 3.5, int(rings * q["n"] * .5) + 3), np.linspace(3.5, top, int(rings * q["n"] * .5) + 3)[1:]]); P = A([s.height_at(max(h, 0)) - [0, max(0, -h), 0] for h in hs]); rad = np.interp(hs, s.P[:, 1], s.rad)
        sh = None
        if s.hollow: x, y, w, t = s.hollow; c, n_ = s.surface(x, y); sh = lambda V: 1 - .93 * np.exp(-((np.linalg.norm((V - c) * [1, w * s.R0 / t, 1], axis=1) / (w * s.R0 * 1.0)) ** 4))
        K = int(sides * q["k"]); wood(m, bark, P, rad, K, (max(2, round(s.R0 * 4.5)), .62), lambda a, i: s.f(a, hs[i]), s.moss, s.low, sh)
        for j, (P, R, lv) in enumerate(s.roots):
            if lod == 3 or lv > (2, 0, -1)[lod] or (lod == 1 and R < s.R0 * .12): continue
            n = (19, 10, 6)[lv] if lod == 0 else 7; t = np.linspace(0, 1, n); g = s.seed * .7 + j * 1.9
            def grain(a, i, t=t, g=g):          # upright near the trunk, with bark ridges that wind along it and swollen knuckles
                k = max(0, 1 - 2.2 * t[i]); o = np.sqrt((np.cos(a) * (1 - .22 * k)) ** 2 + (np.sin(a) * (1 + .75 * k)) ** 2)
                return o * (1 + .13 * np.sin(a * 3 + t[i] * 7 + g) + .09 * np.sin(a * 5 - t[i] * 11 + g * 2) + .05 * np.sin(a * 8 + t[i] * 19)) * (1 + .16 * math.sin(t[i] * 17 + g) + .10 * math.sin(t[i] * 37 + g * 3))
            wood(m, bark, smooth(P, n), R * (1 - t) ** .72 + .014, ((12, 7, 5)[lv] if lod == 0 else 6), (max(1, round(R * 5)), .55), grain, s.moss * .95, s.low * .8)
        for P, R, R1, lv in s.limbs:
            if lv > q["lv"]: continue
            n = {0: 11, 1: 6}.get(lv, 3) if lod == 0 else (5, 3)[lod - 1]; w = np.linspace(0, 1, n); wood(m, bark, smooth(P, n), R * (1 - w) ** 1.1 + R1 * w * (1 - .8 * w) + R * .35 * np.exp(-w * 14), max(3, int((12, 7, 3)[min(lv, 2)] * (.45 + .55 * q["k"]))), ((3, 2, 1)[min(lv, 2)], .42), (lambda a, i: 1 + .09 * np.sin(a * 3 + i * .7) + .05 * np.sin(a * 5 - i)) if lv == 0 and lod == 0 else None, s.moss * 1.15)
        T = A([t[0] for t in s.tips]); mid = T.mean(0); ext = np.abs(T - mid).max(0) + 1; N = int(len(T) * per * q["cards"])
        for j in range(N):
            p, d = s.tips[j % len(T)] if q["cards"] == 1 else s.tips[r.integers(len(T))]; o = nrm((p - mid) / ext); depth = np.linalg.norm((p - mid) / ext); c0 = mid - [0, ext[1] * .55, 0]; layer = r.random() < .72
            dd = nrm(o * [.45, .15, .45] + nrm(d) * [.8, .45, .8] + r.normal(0, .5, 3) * [1, .45, 1]) if layer else nrm(o * .55 + nrm(d) * .5 + r.normal(0, .55, 3) + [0, .1, 0]); dd[1] *= 1 - flat; up = nrm(A([r.normal(0, .42), 1., r.normal(0, .42)])) if layer else rnd_up(r)
            z = size * q["big"] * r.uniform(.7, 1.3); lit = inner + (1 - inner) * np.clip(.5 * depth + .35 * (p[1] - mid[1]) / ext[1] + .25, 0, 1)
            card(m, leaf, p - nrm(dd) * z * .30 + r.normal(0, .40 * size, 3) * [1, .55, 1], dd, up, z, z * 1.05, c0, tone(r, lit * tint), droop * r.uniform(.5, 1.6), 1., 1, .62, r.uniform(.18, .42) if lod == 0 else 0.)
        if beard and lod < 2:
            for p in s.beards:
                for _ in range(1): card(m, beard[0], p + r.normal(0, .12, 3) * [1, 0, 1], A([0, -1., 0]), nrm(r.normal(size=3) * [1, 0, 1]), beard[1] * r.uniform(.7, 1.3), beard[2] * r.uniform(.5, 1.3), p - [0, 1, 0] + r.normal(0, 1, 3), tone(r, .62), 0, .8, 1, .4)
        cols = np.random.default_rng(s.seed + 5).uniform(0, PI2, 5)      # ivy climbs in a few broad columns
        for j in range(int(ivy * q["ivy"])):
            h = ivytop * r.random() ** 1.5; a = cols[j % 5] + .25 * math.sin(h * .8 + j % 5) + r.normal(0, .26 + .25 * math.exp(-h)); p, o = s.surface(a, h, 1.03)
            if s.hollow and abs(((a - s.hollow[0] + math.pi) % PI2) - math.pi) < s.hollow[2] * 1.5 and abs(h - s.hollow[1]) < s.hollow[3] * 1.4: continue
            z = r.uniform(.55, 1.05) * (1 if lod == 0 else 1.6); g = nrm(A([0, r.choice([1., -1.]), 0]) + r.normal(0, .45, 3)); g = nrm(g - o * (g @ o) + o * r.uniform(.05, .35)); card(m, "ivy", p - g * z * .4, g, o, z, z, p - o * 1.5, tone(r, .85), .05, .15, 1, .9)
        for j in range(int(fern * q["ivy"])):       # ferns rooted in the mossy base
            a = r.uniform(0, PI2); h = .3 + 2.2 * r.random() ** 2; p, o = s.surface(a, h, .98)
            for _ in range(4): dd = nrm(o + r.normal(0, .5, 3) * [1, .3, 1] + [0, .75, 0]); z = r.uniform(.6, 1.05); card(m, "frond", p, dd, A([0, 1., 0]), z * .55, z, p - [0, 1, 0], tone(r, .8), .55, .5, 2 if lod == 0 else 1, .5)
        return m
def three(items, name, tree, *a, **k):
    for lod in range(4): items[name + ("" if lod == 0 else "_lod%d" % lod)] = tree.mesh(lod, *a, **k)

def ancient(seed, H, R, limbs, spread, lean, hollow):
    """The huge gnarled trees of the reference pictures: wide mossy roots, a twisted trunk, arms that reach across the path."""
    t = Tree(seed); r = t.r; hs = np.linspace(0, H * .62, 12); w = hs / hs[-1]; tw = r.uniform(0, 6)
    P = np.stack([lean * w ** 1.5 + .32 * R * np.sin(w * 5 + tw) * w ** .5, hs, .3 * R * np.sin(w * 4.2 + tw + 2) * w ** .5], 1); P[:, [0, 2]] -= P[0, [0, 2]]
    t.trunk(P, R * (1.0 - .16 * np.sqrt(w) - .44 * w ** 2.2), 8, .95, 1.5, hollow, .10, .55, .52, 9, .10)
    for i in range(limbs):
        f = .44 + .54 * (i + .5) / limbs; h = hs[-1] * f; a = i * 2.4 + r.uniform(-.3, .3); e = .12 + 1.15 * max(0, f - .55) * 2 * .7; L = spread * (1.12 - .5 * (f - .44)) * r.uniform(.85, 1.15); c = t.height_at(h); d = A([math.cos(a), e, math.sin(a)])
        t.limb(c + d * R * .25, d, L, R * (.40 - .16 * (f - .44)), 0, 2, .11, .27, (6, 4))
    for i in range(3): a = i * 2.1 + r.uniform(0, .6); t.limb(P[-1] - [0, .4, 0], A([math.cos(a) * .55, 1, math.sin(a) * .55]), H * .40, R * .34, 0, 2, .16, .25, (6, 4))
    return t
def canopy(seed, H, R, crown):
    """Straight tall trunks with a high dense crown. These fill the forest and close the roof."""
    t = Tree(seed); r = t.r; hs = np.linspace(0, H * .86, 12); w = hs / hs[-1]; b = r.normal(0, .8, 2); P = np.stack([b[0] * w ** 2 + .15 * np.sin(w * 6), hs, b[1] * w ** 2 + .15 * np.cos(w * 5) - .15], 1)
    t.trunk(P, R * (1 - .72 * w), 6, .7, .9, None, .05, .5, .42, 3, .05)
    for i in range(9): f = .46 + .52 * i / 9; a = i * 2.4 + r.uniform(-.4, .4); d = A([math.cos(a), .35 + .7 * (f - .46), math.sin(a)]); t.limb(t.height_at(hs[-1] * f), d, crown * (1.1 - .75 * (f - .46)) * r.uniform(.85, 1.15), R * (.36 - .2 * (f - .46)), 0, 1, .12, .25, (7,))
    t.limb(P[-1] - [0, .5, 0], [0, 1, .1], H * .16, R * .27, 0, 1, .2, .2, (7,)); return t
def titan(seed, H, R):
    """The redwood-like giants that stand above every other tree."""
    t = Tree(seed); r = t.r; hs = np.linspace(0, H, 16); w = hs / H; P = np.stack([.5 * np.sin(w * 3 + seed), hs, .5 * np.cos(w * 2.6 + seed)], 1); P[:, [0, 2]] -= P[0, [0, 2]].copy()
    t.trunk(P, R * (1 - .2 * np.sqrt(w) - .76 * w ** 1.5) + .03, 9, .75, 2.1, None, .02, .55, .30, 4, .06); n = 62
    for i in range(n):
        f = .44 + .545 * i / n; a = i * 2.4 + r.uniform(-.3, .3); L = (1 - f) ** .55 * H * .17 + 1.2; t.limb(t.height_at(H * f), [math.cos(a), -.16 + .5 * (f - .44), math.sin(a)], L * r.uniform(.8, 1.15), R * .16 * (1.25 - f), 0, 1, .03, .16, (6,))
    t.tips.append((P[-1], A([0, 1., 0]))); t.beards = t.beards[::6]; return t

# ------------------------------------------------------------------ undergrowth
def spray(kind, n, w, h, spread, seed, tint=.9, bend=.55, segs=3, rise=.8):
    r = np.random.default_rng(seed); m = Mesh()
    for j in range(n):
        a = PI2 * j / n + r.uniform(-.3, .3); d = A([math.cos(a), rise * r.uniform(.6, 1.4), math.sin(a)]); p = A([math.cos(a), 0, math.sin(a)]) * spread * r.random(); z = r.uniform(.75, 1.2); card(m, kind, p - [0, .05, 0], d, A([0, 1., 0]), w * z, h * z, A([0, -.8, 0]), tone(r, tint), bend, .8, segs, .5)
    return m
def fern(n, length, seed):
    """Narrow fronds of uneven length that rise from one crown, arch over and hang at the tips."""
    r = np.random.default_rng(seed); m = Mesh()
    for j in range(n):
        inner = j % 3 == 2; a = PI2 * j * .382 + r.uniform(-.25, .25); z = length * r.uniform(.62, 1.15) * (.72 if inner else 1); d = A([math.cos(a), r.uniform(2.2, 3.4) if inner else r.uniform(1.1, 1.9), math.sin(a)])
        card(m, "frond", A([math.cos(a) * .05, -.05, math.sin(a) * .05]), d, A([0, 1., 0]), z * r.uniform(.36, .46), z, A([0, -.8, 0]), tone(r, .85), r.uniform(.55, .85), .8, 6, .5, .16)
    return m
def shrub(seed, size):
    r = np.random.default_rng(seed); m = Mesh()
    for j in range(7): a = r.uniform(0, PI2); d = A([math.cos(a) * .6, 1, math.sin(a) * .6]); wood(m, "DF_Bark", smooth([[0, -.1, 0], d * size * .4 + r.normal(0, .06, 3), d * size * .8 + r.normal(0, .1, 3)], 5), [.035, .03, .022, .014, .006], 4, (1, .6), moss=.3)
    for j in range(46): o = nrm(r.normal(size=3) * [1, .7, 1] + [0, .35, 0]); p = A([0, size * .5, 0]) + o * size * r.uniform(.2, .5) * [1.25, .9, 1.25]; z = size * r.uniform(.36, .56); card(m, "leaf_old", p - o * z * .3, nrm(o + r.normal(0, .5, 3)), rnd_up(r), z, z, A([0, -.1, 0]), tone(r, .55 + .4 * p[1] / size), .2, .7, 1, .6, .3)
    return m
def log(seed, L, R):
    r = np.random.default_rng(seed); m = Mesh(); P = smooth([[-L / 2, R * .75, 0], [-L / 6, R * .62, r.normal(0, .3)], [L / 6, R * .55, r.normal(0, .3)], [L / 2, R * .4, 0]], 18)
    wood(m, "DF_Bark", P, R * np.linspace(1.08, .72, 18), 18, (4, .42), lambda a, i: 1 + .08 * np.sin(a * 5 + i * .4) + .05 * np.sin(a * 11 - i * .8) - (.35 if i in (0, 17) else 0), .95, .15)
    for e, i in ((-1, 0), (1, 17)): a = np.linspace(0, PI2, 13)[:-1]; c = P[i]; q = R * (.72 if i == 0 else .46); V = np.vstack([c + [-e * .35, 0, 0], np.stack([np.full(12, c[0]), c[1] + q * np.sin(a), c[2] + q * np.cos(a)], 1)]); m.add("DF_Bark", V, V[:, 1:] * .8, [[0, 1 + j, 1 + (j + 1) % 12] for j in range(12)], np.tile([e, 0., 0], (13, 1)), np.tile([.22, .1, .3, 0], (13, 1)))
    for j in range(5): x = r.uniform(-.4, .42) * L; c = A([np.interp(x, P[:, 0], P[:, k]) for k in range(3)]); a = r.uniform(.2, 2.9); d = A([r.uniform(-.3, .8), math.sin(a), math.cos(a)]); wood(m, "DF_Bark", smooth([c + d * R * .5, c + d * (R + .18), c + d * (R + r.uniform(.25, .75)) + r.normal(0, .07, 3)], 7), R * np.linspace(.32, .17, 7) * [1, 1, 1, 1, 1, .9, .15], 7, (1, .42), moss=.6)
    for j in range(16): x = r.uniform(-.45, .45) * L; c = A([np.interp(x, P[:, 0], P[:, k]) for k in range(3)]) + [0, R * .8, 0]; o = nrm(A([r.normal(0, .6), 1., r.normal(0, .9)])); z = r.uniform(.4, .8); card(m, "frond" if j % 2 else "ivy", c - [0, .05, r.normal(0, .15)], o, A([0, 1., .1]), z * (.45 if j % 2 else 1), z, c - [0, .6, 0], tone(r, .85), .45, .4, 2, .5)
    return m
def tangle(seed, n=4, span=2.6, thick=.105):
    """Long roots of a tree out of sight: they surface, fork, cross the path and sink again."""
    t = Tree(seed); r = t.r; m = Mesh(); a0 = r.uniform(0, PI2); t.moss, t.low, t.R0 = .55, .12, 1.
    for j in range(n):
        a = a0 + r.normal(0, .38) + (math.pi if j % 3 == 2 else 0); side = A([-math.sin(a0), 0, -math.cos(a0)]) * r.normal(0, .75); R = thick * r.uniform(.5, 1.15); d = A([math.cos(a), 0, -math.sin(a)]); t.root(a, 0, span * r.uniform(1., 1.7), R, 0, side - d * span * .75 + [0, -R * .5, 0])
    for j, (P, R, lv) in enumerate(t.roots):
        k = (20, 12, 7)[lv]; w = np.linspace(0, 1, k); g = seed + j * 1.7; wood(m, "DF_Bark", smooth(P, k), R * np.sin(np.clip(w * 3 + .35, 0, 1.571)) * (1 - w) ** .7 + .009, (9, 7, 5)[lv], (1, .6), lambda a, i, w=w, g=g: (1 + .14 * np.sin(a * 3 + w[i] * 9 + g) + .08 * np.sin(a * 5 - w[i] * 13)) * (1 + .20 * math.sin(w[i] * 19 + g) + .10 * math.sin(w[i] * 41 + g)), .42, .10)
    return m
def scanned(k):
    """A real root cut from a scanned forest floor by scan_roots.py, enlarged to suit old trees."""
    f = np.load(os.path.join(os.path.dirname(os.path.abspath(__file__)), "scans", "rootscan%d.npz" % k)); m = Mesh(); v = f["v"] * 2.1; m.add("DF_Roots", v, f["u"], f["i"], f["n"], np.tile([1., .25, .5, 0], (len(v), 1))); return m
def flat(kind, n, spread, lo, hi, seed, tint, lift=.012, tilt=.10, pull=.2):
    """Pictures of leaves lying on the ground, each at its own small height and tilt."""
    r = np.random.default_rng(seed); m = Mesh()
    for j in range(n):
        a, q = r.uniform(0, PI2), spread * math.sqrt(r.random()); z = r.uniform(lo, hi); d = nrm(A([math.cos(a), r.normal(0, tilt), math.sin(a)])); p = A([q * math.cos(j * 2.4), lift * (.4 + j % 5) + r.uniform(0, .006), q * math.sin(j * 2.4)]); card(m, kind, p - d * z * .5, d, A([r.normal(0, tilt), 1., r.normal(0, tilt)]), z, z, p - [0, 2., 0], tone(r, tint), 0., .1, 2, pull, .10)
    return m
def tufts(n, spread, lo, hi, seed, tint=1.):
    """A cushion of real moss: crossed small pictures leaning outward."""
    r = np.random.default_rng(seed); m = Mesh()
    for j in range(n): a = j * 2.4; q = spread * math.sqrt(j / n); p = A([q * math.cos(a), -.012, q * math.sin(a)]); z = r.uniform(lo, hi) * (1.15 - .5 * q / spread); d = nrm(A([.55 * q / spread * math.cos(a), 1., .55 * q / spread * math.sin(a)]) + r.normal(0, .12, 3)); b = r.uniform(0, PI2); card(m, "tuft", p, d, A([math.cos(b), 0, math.sin(b)]), z * 1.7, z, p - [0, .4, 0], tone(r, tint), .05, .15, 1, .85)
    return m
def debris(seed):
    """Fallen sticks, with a few fine twigs still on them."""
    r = np.random.default_rng(seed); m = Mesh()
    for j in range(7):
        a = r.uniform(0, PI2); L = r.uniform(.35, 1.5); R = r.uniform(.010, .030); p = A([r.normal(0, .5), R * .7, r.normal(0, .5)]); d = A([math.cos(a), 0, math.sin(a)]); q = [p + d * L * t + [r.normal(0, .03), abs(r.normal(0, .02)), r.normal(0, .03)] for t in np.linspace(0, 1, 5)]; wood(m, "DF_Bark", smooth(q, 8), R * np.linspace(1, .4, 8), 5, (1, .8), moss=.2)
        if j < 4: b = a + r.choice([-1, 1]) * .7; wood(m, "DF_Bark", smooth([q[2], q[2] + A([math.cos(b), .15, math.sin(b)]) * L * .25, q[2] + A([math.cos(b + .3), .1, math.sin(b + .3)]) * L * .45], 5), R * np.linspace(.6, .2, 5), 4, (1, .8), moss=.2)
    return m
def shrooms(seed):
    r = np.random.default_rng(seed); m = Mesh()
    for j in range(9):
        p = A([r.normal(0, .28), -.02, r.normal(0, .28)]); h = r.uniform(.10, .34); k = 9; b = p + [r.normal(0, .03), h, r.normal(0, .03)]; wood(m, "DF_Glow", [p, (p + b) / 2 + [.01, 0, 0], b], [h * .10, h * .075, h * .06], 6, (1, 1), moss=0)
        a = np.linspace(0, PI2, k + 1); q = h * r.uniform(.38, .55); rows = [(0., .42), (.55, .34), (.92, .12), (1., 0.), (.75, .02), (.2, .08)]; V = A([b + [q * x * math.cos(t), q * y, q * x * math.sin(t)] for x, y in rows for t in a]); N = A([[x * math.cos(t), (1.1 - x) if i < 4 else -1, x * math.sin(t)] for i, (x, y) in enumerate(rows) for t in a]); I = [w for i in range(5) for t in range(k) for w in ([i * (k + 1) + t, (i + 1) * (k + 1) + t, i * (k + 1) + t + 1], [i * (k + 1) + t + 1, (i + 1) * (k + 1) + t, (i + 1) * (k + 1) + t + 1])]
        m.add("DF_Glow", V, V[:, [0, 2]], I, N, np.tile([1., 1, 1, 0], (len(V), 1)))
    return m
def shaft(seed):
    """Soft beams of sunlight falling through a gap in the roof. The colours fade to nothing at the edges."""
    r = np.random.default_rng(seed); m = Mesh()
    for j in range(5):
        x, z = r.normal(0, 2.2, 2); w = r.uniform(.7, 1.9); H = 21.; g = r.uniform(.45, 1.); t = np.linspace(0, 1, 5); fade = A([0., .55, .9, .7, 0.]) * g; V, C, I = [], [], []
        for turn in (0, math.pi / 2):
            s = A([math.cos(turn + j), 0, math.sin(turn + j)])
            for e, c in ((-1, 0), (0, 1), (1, 0)):
                for i in range(5): V.append(A([x, t[i] * H, z]) + s * e * w * (1.2 - .4 * t[i])); C.append([1, 1, 1, fade[i] * c])
        for b in (0, 15):
            for c in (0, 5):
                for i in range(4): o = b + c + i; I += [[o, o + 1, o + 5], [o + 1, o + 6, o + 5]]
        m.add("DF_Shaft", V, np.zeros((30, 2)), I, np.tile([0., 1, 0], (30, 1)), C)
    return m

if __name__ == "__main__":
    os.makedirs(MD, exist_ok=True); G = {}; only = sys.argv[2:]
    def want(n): return not only or n in only
    for n, a, k in (("ancient0", (301, 38, 1.9, 10, 13.5, 2.2, (1.2, 3.6, .30, .95)), dict(ivy=230, fern=16)), ("ancient1", (302, 46, 2.5, 11, 15.5, -1.6, None), dict(ivy=300, ivytop=11, fern=20)), ("ancient2", (317, 33, 2.1, 10, 14.5, 3.4, (4.0, 2.4, .36, 1.25)), dict(ivy=200, fern=18))):
        if want(n): three(G, n, ancient(*a), "DF_Bark", "leaf_old", 2.1, 2.7, sides=72, rings=60, **k)
    for i, (H, R, c) in enumerate(((30, .68, 6.2), (35, .85, 7.0), (26, .55, 5.4))):
        if want("canopy%d" % i): three(G, "canopy%d" % i, canopy(410 + i, H, R, c), "DF_Bark", "leaf_old", 2.1, 2.7, sides=36, rings=34, beard=("moss", .5, 1.3), ivy=60, ivytop=7)
    for i, (H, R) in enumerate(((84, 3.1), (100, 3.8))):
        if want("titan%d" % i): three(G, "titan%d" % i, titan(520 + i, H, R), "DF_Redwood", "needle_old", 3.6, 1.6, sides=88, rings=72, beard=("moss", .8, 2.4), ivy=170, ivytop=8, fern=18, flat=.5, droop=.34)
    if want("ground"):
        G["fernbig0"] = fern(19, 1.35, 1); G["fernbig1"] = fern(14, .98, 2); G["ivybed"] = flat("creeper", 14, .62, .32, .6, 3, .72, .022, .2, .3)
        G["shrub0"], G["shrub1"] = shrub(7, 1.7), shrub(8, 2.5); G["log0"], G["log1"] = log(5, 9.5, .62), log(6, 6.5, .42); G["tangle0"], G["tangle1"], G["tangle2"] = tangle(9), tangle(21, 3, 3.2, .13), tangle(34, 5, 1.7, .06)
        G["rootscan0"], G["rootscan1"] = scanned(0), scanned(1); G["mosstuft0"] = tufts(22, .34, .07, .13, 4); G["litter0"], G["litter1"] = flat("litter", 6, .75, .8, 1.3, 5, .8, .008, .04), flat("litter", 3, .4, .6, 1., 6, .7, .008, .04); G["creeper0"] = flat("creeper", 9, .38, .20, .38, 7, .72, .016, .16, .3); G["debris0"] = debris(8)
        G["glowcaps"] = shrooms(3); G["shaft0"] = shaft(2)
    write(os.path.join(MD, "GiantTrees.glb"), G)
