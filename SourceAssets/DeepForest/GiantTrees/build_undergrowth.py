"""Young firs, moss banks, fern beds, path roots, stones, dead limbs, great arching limbs and hanging boughs for the forest trail.

Usage: python build_undergrowth.py <folder>      (needs build_forest.py beside it)
Writes models/Undergrowth.glb. The firs have four levels of detail. Everything uses the kit's own pictures.
"""
import math, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
import build_forest as b
from build_forest import A, PI2, Mesh, card, nrm, smooth, wood, tone, rnd_up
UP = A([0, 1., 0]); TILE = {"fir": (0, 0, .5, 1), "thin": (.5, 0, .5, .5), "fuzz": (.5, .5, .24, .5)}
def spray(m, kind, *a):
    """A card with one of the pictures of fir_atlas.py, in a material of its own."""
    one = Mesh(); card(one, "needle_old", *a); S = one.S["DF_Leaves"]; x, y, w, h = TILE[kind]; u = S["u"][0]; u = np.stack([x + w * (u[:, 0] * 4 - 3), y + h * (u[:, 1] * 2)], 1)
    m.add("DF_Fir", S["v"][0], u, S["i"][0], S["n"][0], S["c"][0])

def fir(items, name, seed, H, low):
    """A young fir: tiers of boughs that leave the stem level, sag and lift at the tips."""
    r0 = np.random.default_rng(seed); boughs = []; h = low
    while h < H - .25:
        f = (h - low) / (H - low); reach = H * .27 * (1 - f) ** .85 * (.72 + .28 * min(1, f * 7)) + .16; turn = r0.uniform(0, PI2)
        for j in range(r0.integers(5, 8)): boughs.append((h + r0.normal(0, .05), turn + j * 2.4 + r0.uniform(-.25, .25), reach * r0.uniform(.72, 1.15), f))
        h += (.50 if H > 8 else .36) * r0.uniform(.8, 1.2) * (1 - .45 * f)
    for lod in range(4):
        r = np.random.default_rng(seed + lod); m = Mesh(); n = (18, 9, 5, 3)[lod]; w = np.linspace(0, 1, n); R = H * .0125 + .02
        P = np.stack([.03 * H * np.sin(w * 3 + seed) * w, w * H - .25 * (1 - w), .02 * H * np.cos(w * 2.5) * w], 1)
        wood(m, "DF_Bark", P, R * (1 - w * .93) + R * .9 * np.exp(-w * H * 2.2), (10, 6, 4, 3)[lod], (2, .8), None, .4, .55)
        at = lambda y: A([np.interp(y, P[:, 1], P[:, k]) for k in range(3)])
        for i, (y, a, L, f) in enumerate(boughs):
            if lod == 2 and i % 2 or lod == 3 and i % 4: continue
            d = A([math.cos(a), 0, math.sin(a)]); o = at(y); big = (1, 1.12, 1.55, 2.3)[lod]; side = A([-math.sin(a), 0, math.cos(a)]); sag = .17 + .22 * (1 - f); c = tone(r, .62 + .34 * f)
            if lod == 0 and L > .5: wood(m, "DF_Bark", smooth([o, o + d * L * .5 - UP * L * sag * .45, o + d * L * .92 - UP * L * sag * .8], 6), .011 * L * np.linspace(1.5, .3, 6) + .003, 4, (1, .6), moss=.55)
            lift = nrm(d + UP * .12)
            spray(m, "fir", o + d * .03, lift, UP, L * (.62, .72, 1.05, 1.6)[lod], L * 1.06, o - UP * L * .8, c, sag + .12, .7, (3, 2, 1, 1)[lod], .45, -.16 if lod < 2 else 0.)
            if lod < 2 and L > .6:          # twigs on both sides break the outline and hang a little
                k = (6 if L > 1.2 else 4) if lod == 0 else 2
                for q in range(k):
                    s = 1 if q % 2 else -1; t = .22 + .62 * (q + r.random() * .8) / k; p = o + d * L * t - UP * L * sag * t * t * .9; z = L * (.52 - .30 * t) * r.uniform(.8, 1.25) * (1 if lod == 0 else 1.25)
                    spray(m, "thin", p, nrm(d * r.uniform(.5, .9) + side * s * .9 - UP * r.uniform(.05, .40)), nrm(UP + r.normal(0, .22, 3)), z * .95, z * 1.1, o - UP * L, tone(r, r.uniform(.62, .95) * (.72 + .3 * f)), r.uniform(.15, .45), .8, 1, .45, -.15)
        for j in range((5, 3, 2, 1)[lod]):  # the leader
            a = j * 2.4; spray(m, "fir", at(H * (.99 - .012 * j)), nrm(UP + A([math.cos(a), 0, math.sin(a)]) * .45), A([math.cos(a), -.4, math.sin(a)]), .22, .34, at(H * .7), tone(r, 1.), 0., .8, 1, .4)
        items[name + ("" if lod == 0 else "_lod%d" % lod)] = m

def cushion(seed, size, height):
    """A bank of deep moss: many small domes grown into one another, thin and ragged at the rim."""
    r = np.random.default_rng(seed); m = Mesh(); rings, K = 15, 40; ph = r.uniform(0, PI2, 6); N1, N2, N3 = b.noise(seed, 3.2 / size), b.noise(seed + 1, 7.5 / size), b.noise(seed + 2, 17. / size)
    edge = lambda a: 1 + .20 * np.sin(2 * a + ph[0]) + .13 * np.sin(3 * a + ph[1]) + .08 * np.sin(5 * a + ph[2]) + .05 * np.sin(9 * a + ph[3])
    def top(q, a):
        x, z = q * size * edge(a) * np.cos(a), q * size * edge(a) * np.sin(a); p = np.stack([x, 0 * x, z], -1); return np.stack([x, height * (1 - q ** 2.4) * np.clip(.95 + .5 * N1(p) + .36 * np.abs(N2(p)) + .20 * np.abs(N3(p)), .3, 2) - .06 * np.clip((q - .86) / .14, 0, 1) - .008, z], -1)
    q = np.linspace(0, 1, rings) ** .8; a = np.linspace(0, PI2, K + 1); V = np.concatenate([top(np.full(K + 1, x), a) for x in q]); I = []
    for i in range(rings - 1):
        for j in range(K):
            o = i * (K + 1) + j
            if i: I.append([o, o + 1, o + K + 1])
            I.append([o + 1, o + K + 2, o + K + 1])
    N = np.zeros_like(V); T = V[np.array(I)]; fn = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0]); fn *= np.sign(fn[:, 1:2] + 1e-9)
    for c in range(3): np.add.at(N, np.array(I)[:, c], fn)
    e = np.arange(rings) * (K + 1); s = N[e] + N[e + K]; N[e] = s; N[e + K] = s; N[:K + 1] = UP
    sh = np.clip(.50 + .62 * V[:, 1] / height, .42, 1.); m.add("DF_Moss", V, V[:, [0, 2]] * 1.6, I, N, np.stack([sh, np.ones(len(V)), np.full(len(V), .5), np.zeros(len(V))], 1))
    for j in range(int(110 * size)):        # a fringe of single shoots along the rim and here and there on top
        q1 = A([r.uniform(.80, .97) if j % 3 else r.uniform(.1, .8)]); t = A([r.uniform(0, PI2)]); p = top(q1, t)[0]; z = r.uniform(.05, .10); d = nrm(UP + A([math.cos(t[0]), 0, math.sin(t[0])]) * .8 * q1[0] ** 2 + r.normal(0, .2, 3)); g = r.uniform(0, PI2)
        card(m, "tuft", p - d * .03, d, A([math.cos(g), 0, math.sin(g)]), z * 1.8, z, p - [0, .5, 0], A([.62, .66, .50]) * r.uniform(.7, 1.1), .05, .12, 1, .9)
    return m

def root_web(seed, n, span, thick):
    """Old roots half sunk in the path. They run side by side, fork, and both ends always dive well under the soil."""
    r = np.random.default_rng(seed); m = Mesh(); jobs = []
    for j in range(n):
        side = (j - (n - 1) / 2) * span * .30 + r.normal(0, .08); jobs.append((A([-span * r.uniform(.42, .55), 0, side]), r.normal(0, .30), span * r.uniform(.8, 1.1), thick * r.uniform(.6, 1.15), 0))
    while jobs:
        p, a, L, R, lv = jobs.pop(0); k = (20, 12, 8)[lv]; P = [p]; turn = 0.
        for i in range(k - 1):
            turn = turn * .70 + r.normal(0, .12); a += turn; a -= .12 * a * (lv == 0); P.append(P[-1] + A([math.cos(a), 0, math.sin(a)]) * L / (k - 1))
        P = A(P); w = np.linspace(0, 1, k); rad = R * (1 - .62 * w) * (1 + .16 * np.sin(w * 17 + seed) + .10 * np.sin(w * 37 + lv)); ends = np.clip((.16 - w) / .16, 0, 1) ** 1.5 * (lv == 0) + np.clip((w - .78) / .22, 0, 1) ** 1.5
        P[:, 1] = -rad * .30 + .40 * rad * np.sin(w * 9 + seed + lv) - (rad * 1.5 + .13) * ends
        wood(m, "DF_Bark", P, rad, (8, 6, 5)[lv], (1, .7), lambda a, i, g=seed + lv: 1 + .13 * np.sin(a * 3 + i * .7 + g) + .07 * np.sin(a * 5 - i), .28, .03)
        if lv < 2:
            for q in range((2, 1)[lv]): i = int(k * r.uniform(.2, .7)); jobs.append((P[i] * [1, 0, 1], a * .3 + r.choice([-1, 1]) * r.uniform(.28, .62), L * r.uniform(.38, .6), rad[i] * .60, lv + 1))
    return m

def stones(seed, n, spread, lo, hi):
    """Worn stones, more than half of each under the soil, moss on their shoulders."""
    r = np.random.default_rng(seed); m = Mesh(); K, H = 14, 9
    for j in range(n):
        R = lo + (hi - lo) * r.random() ** 2.2; a = j * 2.4; q = spread * math.sqrt((j + .3) / n); c = A([q * math.cos(a), 0, q * math.sin(a)]); t = np.linspace(0, PI2, K + 1); u = np.linspace(0, math.pi, H)
        D = np.stack([np.sin(u)[:, None] * np.cos(t), np.cos(u)[:, None] * np.ones(K + 1), np.sin(u)[:, None] * np.sin(t)], -1).reshape(-1, 3); cut = nrm(r.normal(size=(9, 3))); rad = np.minimum(1, (r.uniform(.62, .9, 9) / np.maximum((D @ cut.T), .05)).min(1)); rad *= 1 + .05 * b.noise(seed * 9 + j, 4.)(D)
        V = D * rad[:, None] * R * [r.uniform(.9, 1.35), r.uniform(.5, .75), r.uniform(.8, 1.)]; g = r.uniform(0, PI2); V = np.stack([V[:, 0] * math.cos(g) - V[:, 2] * math.sin(g), V[:, 1], V[:, 0] * math.sin(g) + V[:, 2] * math.cos(g)], 1); I = []
        for i in range(H - 1):
            for k in range(K): o = i * (K + 1) + k; I += ([[o, o + 1, o + K + 1]] if i else []) + ([[o + 1, o + K + 2, o + K + 1]] if i < H - 2 else [])
        I = A(I); fn = np.cross(V[I[:, 1]] - V[I[:, 0]], V[I[:, 2]] - V[I[:, 0]])
        if (fn * V[I[:, 0]]).sum() < 0: I = I[:, [0, 2, 1]]; fn = -fn
        N = np.zeros_like(V)
        for k in range(3): np.add.at(N, I[:, k], fn)
        e = np.arange(H) * (K + 1); s = N[e] + N[e + K]; N[e] = s; N[e + K] = s; N[:K + 1] = UP; N[-K - 1:] = -UP; N = nrm(N); y = V[:, 1] - R * .12; P = V + c; P[:, 1] = y
        m.add("DF_Stone", P, np.stack([P[:, 0] + P[:, 1] * 1.5, P[:, 2] - P[:, 1] * 1.3], 1) * 1.1, I, N, np.stack([np.clip(.55 + 3. * y / (R + .02), .45, 1), np.clip(1.3 * N[:, 1] - .45 + .5 * b.N2(P * 2), 0, 1) * r.uniform(.3, 1), np.full(len(V), .5), np.zeros(len(V))], 1))
    return m

def arch(seed, L):
    """A great crooked limb along +X that reaches over the path, forked and hung with moss. Few leaves, mostly bare wood."""
    r = np.random.default_rng(seed); m = Mesh(); jobs = [(A([0., 0, 0]), A([1., .30, 0]), L, .024 * L, 0)]; tips = []; back = []
    while jobs:
        p, d, l, R, lv = jobs.pop(0); k = (22, 13, 8)[lv]; d = nrm(d); P = [p]; kink = A([0., 0, 0])
        for i in range(k - 1):
            if i % 3 == 0: kink = r.normal(0, (.085, .13, .15)[lv], 3) * [1, .6 if lv == 0 else 1, 1]
            f = i / k; d = nrm(d + kink - UP * ((.030 if f > .35 else 0.), .022, .035)[lv]); P.append(P[-1] + d * l / (k - 1))
        P = A(P); w = np.linspace(0, 1, k); rad = R * (1 - .80 * w ** .9) * (1 + .11 * np.sin(w * 21 + seed + lv) + .07 * np.sin(w * 47)); wood(m, "DF_Bark", P, rad, (11, 7, 4)[lv], (1, .45), (lambda a, i: 1 + .13 * np.sin(a * 3 + i * .5) + .08 * np.sin(a * 5 - i * .9)) if lv < 2 else None, (.95, .7, .4)[lv]); back.append((P, rad, lv)); tips.append((P[-1], d))
        if lv < 2:
            for q in range((10, 5)[lv]):
                f = (.20 if lv == 0 else .25) + .74 * (q + r.random() * .7) / (10, 5)[lv]; i = min(k - 2, int(f * k)); t = nrm(P[i + 1] - P[i]); s = nrm(np.cross(t, UP)) * (1 if q % 2 else -1); jobs.append((P[i], t * r.uniform(.5, .9) + s * r.uniform(.5, 1.) + UP * r.uniform(-.35, .55), l * r.uniform(.30, .52) * (1.2 - .6 * f), rad[i] * r.uniform(.42, .62), lv + 1))
    for j in range(64):
        P, rad, lv = back[0] if j % 2 else back[r.integers(1, 9)]; i = r.integers(1, len(P) - 1); e = r.uniform(0, PI2); z = r.uniform(.35, 1.25) * (1 if lv == 0 else .75); card(m, "moss", P[i] + [0, rad[i] * .3, 0], A([r.normal(0, .05), -1., r.normal(0, .05)]), A([math.cos(e), 0, math.sin(e)]), z * r.uniform(.30, .5), z, P[i] + UP, tone(r, r.uniform(.8, 1.1)), 0., .8, 3, .35)
    for p, d in tips:
        if r.random() < .62: z = r.uniform(.55, 1.0); card(m, "leaf_old", p - d * z * .35, nrm(d + r.normal(0, .35, 3) - UP * .15), rnd_up(r), z, z, p - UP * 2, tone(r, r.uniform(.5, .8)), .3, .9, 2, .5, .2)
    return m

def old_leaves(n, spread, lo, hi, seed):
    """Last year's leaves: brown and flat, not orange."""
    m = b.flat("litter", n, spread, lo, hi, seed, .8, .006, .03)
    for S in m.S.values(): S["c"] = [c * [.50, .74, 1., 1.] for c in S["c"]]
    return m

def fern_bed(seed, n, spread):
    """Several ferns of different age that grew into one another."""
    r = np.random.default_rng(seed); m = Mesh()
    for k in range(n):
        q = spread * math.sqrt(k / n); c = A([q * math.cos(k * 2.4 + .6), 0, q * math.sin(k * 2.4 + .6)]); age = r.uniform(.75, 1.45) * (1.1 - .35 * k / n); cnt = int(8 + 6 * age); dry = r.random() < .18
        for j in range(cnt):
            a = PI2 * j * .382 + r.uniform(-.3, .3); inner = j % 4 == 3; z = age * r.uniform(.68, 1.1) * (.7 if inner else 1); d = A([math.cos(a), r.uniform(2., 3.2) if inner else r.uniform(.95, 1.7), math.sin(a)]); tint = tone(r, .78 + .12 * age)
            card(m, "frond", c + [math.cos(a) * .04, -.05, math.sin(a) * .04], d, UP, z * r.uniform(.34, .44), z, c - [0, .9, 0], A(tint) * ([1.25, .86, .5] if dry and j % 2 else 1), r.uniform(.55, .9), .8, 5, .5, .16)
    return m

def dead_limb(seed, L):
    """A bare broken limb that juts from a trunk along +X, mossy on top, with moss hanging from it."""
    r = np.random.default_rng(seed); m = Mesh(); P = smooth([[0, 0, 0], [L * .35, .06 * L, r.normal(0, .05)], [L * .7, .02 * L, r.normal(0, .12)], [L, -.10 * L, r.normal(0, .2)]], 11); w = np.linspace(0, 1, 11); R = .032 * L + .015
    wood(m, "DF_Bark", P, R * (1 - .78 * w) * (1 + .12 * np.sin(w * 23)), 8, (1, .5), None, 1.0)
    at = lambda t: A([np.interp(t, w, P[:, k]) for k in range(3)])
    for j in range(7):
        t = r.uniform(.3, .95); s = r.choice([-1, 1]); d = nrm(A([.7, r.uniform(-.35, .5), s * r.uniform(.5, 1.1)])); l = L * r.uniform(.18, .42); wood(m, "DF_Bark", smooth([at(t), at(t) + d * l * .5 + r.normal(0, .03, 3), at(t) + d * l + [0, -.12 * l, 0]], 5), R * .42 * np.linspace(1, .18, 5) * (1 - .4 * t), 5, (1, .6), moss=.9)
    for j in range(11):
        t = r.uniform(.12, .97); e = r.uniform(-.5, .5); card(m, "moss", at(t) + [0, R * .2, 0], A([r.normal(0, .08), -1., r.normal(0, .08)]), A([math.sin(e), 0, math.cos(e)]), r.uniform(.22, .42), r.uniform(.25, .85) * (1.15 - .5 * t), at(t) + [0, .8, 0], tone(r, .7), 0., .7, 2, .35)
    return m

def bough(seed, L):
    """A long living fir bough along +X that hangs over the path."""
    r = np.random.default_rng(seed); m = Mesh(); n = 12; w = np.linspace(0, 1, n); P = smooth([[0, 0, 0], [L * .33, .05 * L, 0], [L * .68, -.05 * L, r.normal(0, .15)], [L, -.24 * L, r.normal(0, .2)]], n); R = .017 * L
    wood(m, "DF_Bark", P, R * (1 - .9 * w), 7, (1, .5), None, .8); at = lambda t: A([np.interp(t, w, P[:, k]) for k in range(3)])
    for j in range(30):
        t = .14 + .84 * (j + .5) / 30; s = 1 if j % 2 else -1; z = L * (.15 + .22 * math.sin(math.pi * min(1, t * .8 + .12))) * r.uniform(.8, 1.2); d = nrm(A([.62, -.10 - .30 * r.random(), s * r.uniform(.75, 1.05)]))
        if z > .5: wood(m, "DF_Bark", smooth([at(t), at(t) + d * z * .5, at(t) + d * z * .9 - UP * z * .12], 4), R * .22 * np.linspace(1, .3, 4), 4, (1, .6), moss=.5)
        spray(m, "fir", at(t), d, nrm(UP + r.normal(0, .2, 3)), z * .70, z * 1.15, at(t) - UP * 1.5, tone(r, r.uniform(.75, 1.1)), .30, .9, 2, .4, -.18)
        for e in (-1, 1, 1, -1):
            u = r.uniform(.2, .75); q = at(t) + d * z * u; c = nrm(np.cross(d, UP)) * e; spray(m, "thin", q, nrm(d * .8 + c * r.uniform(.5, .9) - UP * r.uniform(.15, .8)), nrm(UP + r.normal(0, .3, 3)), z * .50, z * r.uniform(.45, .65), q - UP, tone(r, r.uniform(.65, 1.)), .25, 1., 1, .35, -.1)
    for j in range(3): spray(m, "fir", at(.95), nrm(A([1, -.35, (j - 1) * .4])), UP, L * .13, L * .2, at(.8) - UP, tone(r, .95), .3, .9, 2, .4, -.15)
    for j in range(5): t = r.uniform(.1, .6); card(m, "moss", at(t), A([0, -1., 0]), A([.2, 0, 1.]), .3, r.uniform(.3, .8), at(t) + UP, tone(r, .65), 0., .7, 2, .3)
    return m

if __name__ == "__main__":
    os.makedirs(b.MD, exist_ok=True); G = {}
    fir(G, "fir0", 71, 5.2, .45); fir(G, "fir1", 88, 11.5, 1.1)
    G["mossbank0"], G["mossbank1"] = cushion(3, 1.05, .18), cushion(11, .55, .12)
    G["fernbank0"] = fern_bed(5, 7, .95)
    G["snag0"] = dead_limb(9, 2.6); G["bough0"] = bough(4, 5.)
    G["rootweb0"], G["rootweb1"], G["rootweb2"] = root_web(4, 4, 2.3, .085), root_web(15, 3, 2., .070), root_web(27, 5, 1.5, .036)
    G["stones0"], G["stones1"] = stones(6, 7, .75, .05, .30), stones(19, 12, .8, .025, .11)
    G["arch0"], G["arch1"] = arch(8, 8.), arch(23, 6.5); G["leaffall0"], G["leaffall1"] = old_leaves(6, .75, .7, 1.2, 5), old_leaves(3, .4, .5, .9, 6)
    b.write(os.path.join(b.MD, "Undergrowth.glb"), G)
