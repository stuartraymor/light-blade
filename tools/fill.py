"""Fills each town out: more houses along back lanes, hamlets outside the gates, sheds, wells, gardens and stores
between them. Writes fill.json, which plans.py adds to the hand-placed buildings. Run: python3 fill.py"""
import sys, json, random, math, os
here = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [here, "/root/work"]
json.dump({}, open(here + "/fill.json", "w"))
import plan as P, plans as Q
from sites import *; import towns as W
YARD = {"yard_wood": (-2.6, 3.6, -.9, 2.3), "yard_garden": (-3.4, 3.4, -.4, 3.5), "yard_stores": (-1.9, 2.8, -.5, 1.6), "yard_washing": (-3, 2.8, -.5, 1.4), "yard_cartwright": (-3., 3.5, -.6, 2.7), "yard_well": (-1.2, 1.2, -1.2, 1.2), "yard_hay": (-2.5, 3., -.6, 2.4), "yard_wall": (-2.7, 2.7, 0, .5)}
# Left open: streets and squares, the farms, homes, gardens and pens the game builds itself (DBHomesteads.cpp), cart roads.
KEEP = {"Rivers Bend": [(-120, 100, -7, 7), (-34, 100, -12, 12), (56, 70, -60, 60), (60, 96, -18, 18), (66, 90.5, -55, -34), (-24.5, -11.5, 5, 18.5), (0, 12, -23, -11)], "Ironridge": [(-100, 70, -8, 8), (-40, 70, -11, 11), (40, 76, -15, 15), (0, 12, -21, -9)],
        "Frostmere": [(-80, 100, -9, 9), (-22, 100, -13, 13), (-41.5, -20.5, -22, 18)], "Alder Hollow": [(-105, 60, -8, 8), (-12, 46, -20, 20), (15, 25, -100, 100)], "Rivergate Quay": [(-90, 130, -8, 8)],
        "Shadowfen": [(-90, 130, -9, 9), (-24.5, -11.5, 5, 18.5), (0, 12, -21, -9)], "Baywatch": [(-95, 46, -9, 9), (-40, 46, -11, 11), (0, 12, -21, -9)], "Greenvale": [(-30, 100, -14, 14), (-45, -4, -21, 32)], "Hearthhaven": []}
A = lambda a, b, y, yaw: ((a, y), (b, y), yaw)
# A lane is a line the house fronts stand on, and the way they face (0 = +Y).
LANES = {"Rivers Bend": (["river_a", "river_b", "river_c", "river_d", "river_e"], [A(-16, 113, 40.9, 180), A(-16, 113, -42.8, 0), ((108, -40), (108, 40), 90), ((-25, 14), (-25, 24), -90), A(70, 100, 33, 0), A(84, 112, -31, 180), A(-16, 60, 23.4, 0), A(-112, -40, 9, 180), A(-112, -40, -9, 0), A(-100, -44, 24, 0), A(-100, -44, -25, 180), ((55, 64), (52, 104), -90), ((71, 64), (76, 104), 90), ((55, -68), (50, -108), -90), ((71, -68), (74, -108), 90)]),
 "Ironridge": (["ridge_a", "ridge_b", "ridge_c"], [A(-16, 72, 35.6, 180), A(-16, 72, -35.6, 0), A(-90, -30, 11, 180), A(-90, -30, -11, 0), ((38, 16), (38, 34), 90), A(48, 72, 30, 0), A(-80, -34, 27, 0)]),
 "Frostmere": (["frost_a", "frost_b", "frost_c"], [A(-14, 98, 30, 0), A(-14, 98, 38, 180), A(-14, 56, 31.5, 0), A(-14, 98, -26, 180), A(-14, 90, -31, 0), A(-70, -22, 14, 170), A(-70, -22, -14, 8), A(98, 125, 14, 180)]),
 "Alder Hollow": (["alder_a", "alder_b", "alder_c", "alder_d"], [((-12, 32.5), (12, 34), 180), ((30, 34), (52, 32), 190), ((-12, -32.5), (12, -34), 0), ((30, -34), (52, -32), -10), ((54, 20), (72, 16), 165), ((54, -20), (72, -16), 15), ((-32, 17), (-14, 21), 180), ((-32, -19), (-24, -19), 0), A(-96, -46, 11, 175), A(-96, -46, -11, 5), ((10, 54), (6, 90), -90), ((30, 54), (33, 90), 90), ((10, -54), (6, -90), -90), ((30, -54), (33, -90), 90)]),
 "Rivergate Quay": (["quay_a", "quay_b", "quay_c", "quay_d"], [((-88, 25), (-14, 30), 183), ((-88, -27), (-14, -24), 0), ((-60, 42), (0, 46), 180), ((-20, -40), (6, -38), 0), ((88, 24), (125, 16), 170), ((86, -30), (125, -36), 5), ((2, 58), (22, 60), 180)]),
 "Shadowfen": (["fen_a", "fen_b", "fen_c"], [A(-22, 70, -25, 180), A(-14, 60, 36, 180), A(-18, 40, -28.5, 0), A(-80, -34, 11, 183), A(-80, -34, -12, -4), ((62, 24), (72, 18), 170), A(82, 120, 13, 180)]),
 "Baywatch": (["bay_a", "bay_b", "bay_c"], [A(-44, 60, -26, 180), A(-44, 60, -30, 0), A(-44, 70, 44, 180), A(40, 70, 30, 0), A(-90, -42, 13, 184), A(-90, -42, -13, -3), ((74, -20), (74, 40), 90)]),
 "Greenvale": (["vale_a", "vale_b", "vale_c"], [A(-20, 60, 42, 0), A(50, 90, -12, 10), A(70, 100, 12, 170), A(-20, 90, -36, 0), A(-60, -20, 34, 180), A(-20, 70, -24, 180), ((74, -4), (90, 24), 80)]),
 "Hearthhaven": (["haven_a", "haven_b", "haven_c"], [A(-14, 32, 56, 180), A(-14, 32, -54, 0)])}
GAP = {"Rivers Bend": (.35, 1.9), "Ironridge": (.4, 2.4), "Rivergate Quay": (1., 5), "Frostmere": (2.5, 7), "Alder Hollow": (2., 5.5), "Shadowfen": (1.5, 5), "Baywatch": (1.5, 5), "Greenvale": (5, 13), "Hearthhaven": (2, 6)}
YARDS = {"Rivers Bend": 34, "Ironridge": 16, "Frostmere": 18, "Alder Hollow": 22, "Rivergate Quay": 22, "Shadowfen": 16, "Baywatch": 20, "Greenvale": 16, "Hearthhaven": 6}
MIX = {"Ironridge": "wood stores cartwright well wood wall", "Frostmere": "wood wood stores hay well cartwright", "Baywatch": "washing stores wood stores garden well", "Shadowfen": "wood stores garden wood well"}
rect = lambda x0, x1, y0, y1: [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]
def turned(r, x, y, yaw, s=1.):
    c, q = math.cos(math.radians(yaw)), math.sin(math.radians(yaw)); return [(x + s * (u * c + v * q), y + s * (u * q - v * c)) for u, v in r]   # house frame: across, back is +v
def feet(m, x, y, yaw, s): return [turned(rect(*YARD[m]), x, y, yaw, s if not isinstance(s, tuple) else s[0])] if m in YARD else P.quads(m, x, y, yaw, s)
need = {m for h, _ in LANES.values() for m in h}
for m in need: P.S.setdefault(m, W.build(m, 2).solid)
extent = {m: (min(c[0] - h[0] for c, h, _ in P.S[m]), max(c[0] + h[0] for c, h, _ in P.S[m])) for m in need}
box = lambda q: (min(p[0] for p in q), max(p[0] for p in q), min(p[1] for p in q), max(p[1] for p in q))
out = {}
for town, (houses, lanes) in LANES.items():
    rng = random.Random(town); taken = []; doors = []; new = []
    def note(m, x, y, yaw, s):
        for q in feet(m, x, y, yaw, s): taken.append((box(q), q))
        if not any(k in m for k in ("wall", "tower", "yard", "fountain")): doors.append(turned(rect(-1.6, 1.6, -3., -.2), x, y, yaw)); doors[-1] = (box(doors[-1]), doors[-1])
    for t in Q.PLANS[town]: note(*t)
    keep = [rect(*k) for k in KEEP[town]]; z0 = float(elev(*P.world(town, 0, 0)))
    near = []; c0 = np.array(P.world(town, 0, 0))
    for r in J["roads"].values(): near += [(a[:2], b[:2]) for a, b in zip(r, r[1:]) if min(np.hypot(*(np.array(a[:2]) - c0)), np.hypot(*(np.array(b[:2]) - c0))) < 26000]
    def road(q):
        for p in q:
            w = np.array(P.world(town, *p)); v, u = idx(*w)
            if R[v, u] > 40: return True
            for a, b in near:
                a, b = np.array(a, float), np.array(b, float); d = b - a; t = np.clip(np.dot(w - a, d) / max(1., np.dot(d, d)), 0, 1)
                if np.hypot(*(a + d * t - w)) < 480: return True
        return False
    def free(q, e, d=True):
        b = box(q)
        for lot, against in ((taken, e), (doors if d else [], 0)):
            for c, r in lot:
                if c[0] < b[1] + e and c[1] > b[0] - e and c[2] < b[3] + e and c[3] > b[2] - e and P.hit(q, r, -against): return False
        return not any(P.hit(q, k, 0) for k in keep)
    def slope(q): h = [float(elev(*P.world(town, *p))) for p in q]; return (max(h) - min(h)) / 100
    def try_house(m, x, y, yaw, s, gap):
        f = feet(m, x, y, yaw, s); front = turned(rect(-1.6, 1.6, -3., -.2), x, y, yaw)
        if not all(free(q, gap) for q in f) or max(map(slope, f)) > 1.9 or any(map(road, f)) or not all(not P.hit(front, r, -.0) for _, r in taken): return False
        note(m, x, y, yaw, s); new.append((m, round(x, 2), round(y, 2), round(yaw, 1), s)); return True
    last = None
    for (x0, y0), (x1, y1), yaw in lanes:
        L = math.hypot(x1 - x0, y1 - y0); u = ((x1 - x0) / L, (y1 - y0) / L); t = 0.
        while t < L:
            order = rng.sample(houses, len(houses)); order.sort(key=lambda m: m == last); done = False; s = round(rng.uniform(.93, 1.07), 3); g = rng.uniform(*GAP[town]); w = yaw + rng.uniform(-3.5, 3.5); back = rng.uniform(0, .9)
            for m in order:
                lo, hi = extent[m]; half = (hi - lo) / 2 * s; c = math.radians(w + 90)
                if t + 2 * half > L + 4: continue
                x, y = x0 + u[0] * (t + half) - math.cos(c) * back, y0 + u[1] * (t + half) - math.sin(c) * back
                if try_house(m, x, y, w, s, .3): t += 2 * half + g; last = m; done = True; break
            if not done: t += .8
    n = len(new); base = [t for t in Q.PLANS[town] + new if not any(k in t[0] for k in ("wall", "tower", "gate", "fountain", "castle", "palace", "keep"))]
    kinds = MIX.get(town, "garden washing stores wood well cartwright hay garden wood stores").split(); count = {}
    for i in range(YARDS[town] * 60):
        if len(new) - n >= YARDS[town]: break
        m, x, y, yaw, s = rng.choice(base); k = "yard_" + rng.choice(kinds)
        if k == "yard_well" and count.get(k, 0) > 2 or k == "yard_hay" and town == "Rivers Bend": continue
        half = 5.; side = rng.choice((-1, 1)); a, b = rng.choice(((side * rng.uniform(half + 1, half + 5), rng.uniform(1, 8)), (rng.uniform(-3, 3), rng.uniform(9, 13)))); (px, py), = turned([(a, b)], x, y, yaw); w = yaw + rng.choice((0, 180, 90, -90)) + rng.uniform(-8, 8); q, = feet(k, px, py, w, 1.)
        if not free(q, .35) or slope(q) > .7 or road(q): continue
        note(k, px, py, w, 1.); new.append((k, round(px, 2), round(py, 2), round(w % 360, 1), 1.)); count[k] = count.get(k, 0) + 1
    out[town] = new; print(town, "houses", len(Q.PLANS[town]), "+", n, "yards", len(new) - n)
json.dump(out, open(here + "/fill.json", "w"), indent=0)
