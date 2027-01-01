"""Scary old trees for the dark heart of the forest, after Reference Art "Whisperfang Dark Forest".

Usage: python build_haunted.py <folder>      (needs build_forest.py beside it, numpy and pillow)
Writes models/HauntedTrees.glb. Same materials, vertex colours and level names as build_forest.py.
"""
import math, os, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_forest as b
from build_forest import A, PI2, nrm, smooth, wood, card, tone
HI = dict(k=1.3, n=1.7, lv=9, cards=1., big=1., ivy=1.)
wrap = lambda a: (a + math.pi) % PI2 - math.pi

class Haunted(b.Tree):
    def face(s, holes):
        """Holes are (angle, height, half width in radians, half height, depth). They get a swollen lip, like healed bark."""
        s.holes = holes; old = s.f
        def f(a, h):
            q = old(a, h)
            for x, y, w, t, z in holes: r = np.sqrt((wrap(a - x) / w) ** 2 + ((h - y) / t) ** 2); q = q + .26 * np.exp(-((r - 1.25) / .38) ** 2) - z * np.exp(-r ** 4)
            return q
        s.f = f
    def vines(s, n, top, seed):
        """Ropes of old root that wind up the trunk."""
        r = np.random.default_rng(seed); s.ropes = []
        for i in range(n):
            a = i * PI2 / n + r.uniform(-.3, .3); tw = r.uniform(.10, .26) * r.choice([1, 1, -1]); h1 = top * r.uniform(.45, 1); hs = np.linspace(-.2, h1, 16); P = [s.surface(a + tw * h + .16 * math.sin(h * 1.1 + i), max(h, 0), 1.0)[0] + [0, min(h, 0), 0] for h in hs]; s.ropes.append((A(P), s.R0 * r.uniform(.07, .17)))
    def mesh(s, lod, *a, **k):
        keep = b.LOD; b.LOD = (HI, *keep[1:])
        try: m = super().mesh(lod, *a, **k)
        finally: b.LOD = keep
        S = m.S["DF_Bark"]; V = S["v"][0]; c = S["c"][0]
        for x, y, w, t, z in s.holes:
            p, o = s.surface(x, y, .8); R = s.R0 * w * 1.05; c[:, 0] *= 1 - .96 * np.exp(-(np.linalg.norm((V - p) * [1, R / t, 1], axis=1) / R) ** 4)
        for P, R in s.ropes:
            if lod < 2: wood(m, "DF_Bark", smooth(P, (34, 14)[lod]), R * (1.25 - np.linspace(0, 1.05, (34, 14)[lod])), (8, 5)[lod], (1, .6), (lambda a, i: 1 + .12 * np.sin(a * 3 + i * .5)) if lod == 0 else None, .5, .5)
        if lod == 0:                            # bare twigs, thin and crooked
            r = np.random.default_rng(s.seed + 77)
            for P, R, R1, lv in s.limbs:
                if lv > 1: continue
                for _ in range(5 if lv == 0 else 2):
                    i = r.integers(2, len(P)); p = P[i]; d = nrm(r.normal(size=3) + [0, -.15, 0]); Q = [p]
                    for _ in range(4): d = nrm(d + r.normal(0, .5, 3)); Q.append(Q[-1] + d * r.uniform(.35, .75))
                    wood(m, "DF_Bark", smooth(Q, 7), np.linspace(.055, .008, 7), 4, (1, .6), moss=.25)
        return m

def haunted(seed, H, R, bend, arms, face, twist=.20):
    t = Haunted(seed); r = t.r; hs = np.linspace(0, H * .5, 14); w = hs / hs[-1]; ph = r.uniform(0, 6)
    P = np.stack([bend * (w ** 1.4) + .55 * R * np.sin(w * 5.5 + ph) * np.sqrt(w), hs, .55 * R * np.sin(w * 4.5 + ph + 1.8) * np.sqrt(w)], 1); P[:, [0, 2]] -= P[0, [0, 2]].copy()
    t.trunk(P, R * (1 - .22 * np.sqrt(w) - .26 * w ** 2), 9, .62, 1.5, None, twist, .45, .42, 11, .075); t.face(face); t.vines(11, H * .42, seed + 3)
    for i in range(7): a = i * PI2 / 7 + r.uniform(-.3, .3); t.root(a, R * 1.35, R * r.uniform(3.2, 5.2), R * r.uniform(.22, .36), 0)      # long roots over the path
    for i, (h, a, L, up) in enumerate(arms):    # few, heavy, low arms that arch out and dip
        d = A([math.cos(a), up, -math.sin(a)]); t.limb(t.height_at(h) + d * R * .2, d, L, R * (.46 - .02 * i), 0, 2, .05, .36, (5, 3))
    for i in range(3): a = i * 2.1 + ph; t.limb(P[-1] - [0, .5, 0], [math.cos(a) * .8, 1, math.sin(a) * .8], H * .46, R * .42, 0, 2, .13, .34, (4, 3))
    return t

if __name__ == "__main__":
    os.makedirs(b.MD, exist_ok=True); G = {}; hole = lambda a, h, w, t, z=.62: (a, h, w, t, z)
    # Angle 0 looks along +X of the file. Each face is turned toward the path by the game.
    sets = (("haunted0", 611, 30, 1.7, 2.8, [(7.4, .5, 11, .30), (8.0, 2.8, 9, .35), (9.6, 4.9, 9, .5), (11.5, 1.6, 8, .5)], [hole(-.36, 4.5, .17, .42), hole(.36, 4.7, .20, .50), hole(.03, 2.6, .24, .85, .72)]),
            ("haunted1", 623, 34, 2.1, -3.2, [(8.0, 2.9, 12, .22), (8.6, .1, 10, .32), (11.0, 4.4, 10, .45), (13.0, 1.5, 8, .55)], [hole(.05, 5.0, .25, .75, .70), hole(-.5, 1.5, .28, 1.35, .74)]),
            ("haunted2", 642, 26, 1.9, 3.6, [(7.0, .2, 11, .24), (7.8, 3.4, 10, .30), (8.6, 1.9, 8, .45)], [hole(-.34, 4.0, .15, .30), hole(.30, 3.8, .15, .36), hole(-.02, 1.7, .36, .95, .74)]))
    for n, seed, H, R, bend, arms, face in sets:
        t = haunted(seed, H, R, bend, arms, face)
        for lod in range(4): G[n + ("" if lod == 0 else "_lod%d" % lod)] = t.mesh(lod, "DF_Bark", "leaf_old", 1.7, 2.4, tint=.72, beard=("moss", .75, 2.6), ivy=300, ivytop=6., fern=14, inner=.45)
    t = haunted(655, 20, 1.2, 1.6, [(6.0, .4, 6.5, .45), (7.6, 2.7, 6, .5), (9.0, 4.6, 5, .6)], [hole(0, 3.6, .3, .7, .7)], .3); t.r = np.random.default_rng(1)
    for lod in range(4): G["deadtree0" + ("" if lod == 0 else "_lod%d" % lod)] = t.mesh(lod, "DF_Bark", "leaf_old", 1., 0., beard=("moss", .6, 2.2), ivy=40, ivytop=4., fern=6)
    b.write(os.path.join(b.MD, "HauntedTrees.glb"), G)
