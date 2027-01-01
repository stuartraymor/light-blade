"""Hearthhaven asset kit after 'Hearthhaven Training Square', and a picture of the square. Usage: build_hearthhaven.py <tex> <samples dir> <out> [quick]"""
import sys, os, math
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import housekit as H
from housekit import *
TEX, SAM, OUT = sys.argv[1:4]; QUICK = len(sys.argv) > 4; os.makedirs(OUT, exist_ok=True); reset(); M = materials(TEX); A = np.array; X, Y = A([1., 0, 0]), A([0, 1., 0]); KIT = {}
def piece(name, seed=1):
    def wrap(fn):
        H.K = Kit(seed); H.rng = H.K.rng; H.K.rng = H.rng; fn(H.K, H.rng); obs = H.K.finish(name, M, smooth=("canvas", "red", "sack", "fruit", "meat")); KIT[name] = obs
        for o in obs: bpy.context.collection.objects.unlink(o)
        return fn
    return wrap
G_ = (.78, .72, .66)
# ---------------- houses
def house(K, rng, w, l, G=3.1, U=2.8, bays=(5, 6), chim=True):
    J, P = H.J, H.PITCH; E = G + U; half = w / 2 + J; ov = .5; e = half + .30; ez = E - .30 * P; sl = e * math.sqrt(1 + P * P); ridge = E + half * P
    masonry((w, 0, 0), Y, X, l, G, doors=[(l * .35, .62, 2.25)]); masonry((0, 0, 0), X, -Y, w, G, doors=[(w * .5, .62, 2.25)]); masonry((0, 0, 0), Y, -X, l, G); masonry((0, l, 0), X, Y, w, G)
    frame((w + J, -J, G), Y, X, l + 2 * J, U, bays[1], set(range(1, bays[1], 2))); frame((-J, -J, G), Y, -X, l + 2 * J, U, bays[1], set(range(1, bays[1], 2))); frame((-J, -J, G), X, -Y, w + 2 * J, U, bays[0], {1, bays[0] - 2}); frame((-J, l + J, G), X, Y, w + 2 * J, U, bays[0], {1, bays[0] - 2})
    for s in (-1, 1):
        slates(A([w / 2 + s * e, -J - ov, ez]), Y, unit(-X * s + Z * P), l + 2 * J + 2 * ov, sl)
        for y, n in ((-J - ov, -1), (l + J + ov, 1)): verge(A([w / 2 + s * e, y, ez]), A([w / 2, y, ridge]), Y, None)
    k = int((l + 2 * J + 2 * ov) / .42)
    for i in range(k): K.box("slate", (w / 2, -J - ov + .21 + i * .42, ridge + .10), (.34, .44, .09), bevel=.03, jitter=.012, tint=pick(SLATE))
    for g, u, n in (((-J, -J, E), X, -Y), ((-J, l + J, E), X, Y)): H_gable(g, u, n, w + 2 * J)
    if chim: chimney(w * .28, l * .7, .95, E + .8, ridge + 1.1)
H_gable = gable
piece("house_a", 3)(lambda K, r: house(K, r, 6.2, 8.5)); piece("house_b", 8)(lambda K, r: house(K, r, 7.4, 7.0, 2.9, 2.6, (6, 5)))
# ---------------- smithy: stone hall with an open plank-roofed forge along the front
def smithy(K, rng):
    w, l, G, P = 10.5, 6.0, 3.3, H.PITCH; half = l / 2 + .15; e = half + .3; ez = G - .3 * P; ridge = G + half * P; sl = e * math.sqrt(1 + P * P)
    masonry((0, 0, 0), X, -Y, w, G, doors=[(1.4, .65, 2.3)]); masonry((w, 0, 0), Y, X, l, G); masonry((0, 0, 0), Y, -X, l, G, doors=[(3, .6, 2.2)]); masonry((0, l, 0), X, Y, w, G)
    for s in (-1, 1): slates(A([-.55, l / 2 + s * e, ez]), X, unit(-Y * s + Z * P), w + 1.1, sl); verge(A([-.55, l / 2 + s * e, ez]), A([-.55, l / 2, ridge]), X, None); verge(A([w + .55, l / 2 + s * e, ez]), A([w + .55, l / 2, ridge]), X, None)
    for i in range(27): K.box("slate", (-.55 + .21 + i * .43, l / 2, ridge + .10), (.44, .34, .09), bevel=.03, jitter=.012, tint=pick(SLATE))
    gable((0, -.15, G), Y, -X, l + .3); gable((w, -.15, G), Y, X, l + .3); chimney(3.0, 2.2, .85, G + .9, ridge + .9); chimney(7.6, .55, 1.25, G - .4, ridge + 1.0)
    a, b, d = 2.7, w + .9, 3.5; hi, lo = G - .02, 2.55                      # lean-to
    for x in np.linspace(a + .2, b - .2, 4): K.beam("grey", (x, -d + .25, 0), (x, -d + .25, lo - .1), .20, .20, X, tint=G_); K.beam("grey", (x, -d + .25, lo - .75), (x + (.6 if x < b - 1 else -.6), -d + .25, lo - .1), .12, .12, Y, tint=G_); K.beam("grey", (x, 0, hi - .16), (x, -d, lo - .12), .13, .15, X, tint=G_); K.box("stone", (x, -d + .25, .07), (.36, .36, .16), bevel=.03)
    K.beam("grey", (a, -d + .25, lo - .04), (b, -d + .25, lo - .04), .20, .18, Y, tint=G_); x = a
    while x < b:
        ww = rng.uniform(.17, .27); q = rng.uniform(-.12, .1); K.beam("grey", (x + ww / 2, .05, hi + .02 + rng.uniform(0, .03)), (x + ww / 2, -d - .3 + q, lo - .06 + rng.uniform(0, .03)), ww - .015, .035, Z, tint=A(G_) * rng.uniform(.75, 1.3)); x += ww
    f = A([7.6, -.55, 0]); K.box("stone", f + [0, 0, .42], (2.0, 1.1, .84), bevel=.05, tint=(.8, .75, .7))   # forge
    for s in (-1, 1):
        for i in range(5): K.box("stone", f + [s * .86, .1, .98 + i * .26], (.34, .9, .25), bevel=.03, jitter=.012, tint=pick(STONE))
    for i in range(6): K.box("stone", f + [-.86 + i * .344, .1, 2.24], (.33, .92, .3), bevel=.03, jitter=.01, tint=pick(STONE))
    K.box("coal", f + [0, .3, 1.5], (1.4, .3, 1.3)); 
    for i in range(70): K.box("ember" if rng.random() < .5 else "coal", f + [rng.uniform(-.6, .6), rng.uniform(-.35, .25), .88 + rng.uniform(0, .10)], rng.uniform(.05, .13, 3), bevel=.01, jitter=.012)
    for i in range(9): x = rng.uniform(-.5, .5); K.box("glow", f + [x, .05, 1.08 + rng.uniform(0, .12) * (1 - abs(x))], (.05, .04, rng.uniform(.14, .34)), bevel=.015, jitter=.02)
    K.box("grey", (4.7, -.45, .86), (2.3, .75, .09), tint=G_); [K.box("grey", (4.7 + s * 1.0, -.45, .41), (.12, .6, .82), tint=G_) for s in (-1, 1)]; K.beam("grey", (3.5, -.10, 2.0), (6.0, -.10, 2.0), .10, .06, Y)
    for i in range(11): x = 3.65 + i * .215; h = rng.uniform(.35, .75); K.box("steel" if i % 3 else "iron", (x, -.19, 1.98 - h / 2), (.035, .02, h)); K.box("iron", (x, -.19, 1.98 - h), (rng.uniform(.07, .16), .03, .08))
    q = A([10.2, -1.2, 0]); lathe("iron", q, [(.36, 0), (.40, .1), (.40, .62), (.37, .62), (.36, .5), (0, .5)], 20)   # slack tub
piece("smithy", 5)(smithy)
def anvil(K, rng):
    lathe("grey", (0, 0, 0), [(.33, 0), (.30, .08), (.285, .5), (.27, .52), (0, .52)], 14, G_, .02); K.box("steel", (0, 0, .56), (.42, .28, .09), bevel=.02); K.box("steel", (0, 0, .67), (.22, .14, .16), bevel=.03); K.box("steel", (.02, 0, .81), (.56, .17, .14), bevel=.015); lathe("steel", (-.25, 0, .82), [(.075, 0), (.065, .10), (.04, .24), (.0, .36)], 12, axis=(-1, 0, .06))
piece("anvil")(anvil)
def barrel(K, rng, h=.95, r=.31, lid=True):
    pr = [(r * (.80 + .20 * math.sin(math.pi * t)), t * h) for t in np.linspace(0, 1, 9)]; lathe("grey", (0, 0, 0), pr, 16, (.80, .66, .52), .025); lathe("coal", (0, 0, 0), [(p - .008, z) for p, z in pr], 16); lathe("grey", (0, 0, h - .05), [(r * .80, 0), (0, .004)], 8, (.8, .68, .55)) if lid else lathe("fruit", (0, 0, h - .16), [(r * .8, 0), (0, .10)], 12)
    for t in (.07, .27, .73, .93): z = t * h; q = r * (.80 + .20 * math.sin(math.pi * t)); lathe("iron", (0, 0, z - .025), [(q + .001, 0), (q + .008, 0), (q + .009, .05), (q + .001, .05)], 24)
piece("barrel")(barrel); piece("tub")(lambda K, r: barrel(K, r, .5, .34, False))
def crate(K, rng):
    for s in (-1, 1):
        for i in range(4): K.box("grey", (s * .33, 0, .08 + i * .155), (.03, .62, .145), tint=G_, spread=.3); K.box("grey", (0, s * .30, .08 + i * .155), (.68, .03, .145), tint=G_, spread=.3)
    for i in range(4): K.box("grey", (-.255 + i * .17, 0, .625), (.16, .66, .03), tint=G_, spread=.3)
piece("crate")(crate)
def sack(K, rng):
    pr = [(.0, 0), (.24, .02), (.29, .16), (.27, .34), (.17, .46), (.09, .50), (.14, .58), (.10, .60)]; lathe("sack", (0, 0, 0), pr, 14); lathe("oak", (0, 0, .49), [(.095, 0), (.105, .012), (.095, .024)], 12)
piece("sack")(sack)
def cart(K, rng):
    for i in range(6): K.box("grey", (0, -.5 + i * .2, .72), (2.1, .19, .045), tint=G_, spread=.3)
    for s in (-1, 1):
        for i in range(2): K.box("grey", (0, s * .62, .84 + i * .20), (2.1, .04, .18), tint=G_, spread=.3)
        for x in (-.95, 0, .95): K.box("grey", (x, s * .66, .90), (.07, .05, .52), tint=G_)
        K.beam("grey", (.9, s * .45, .66), (2.7, s * .36, .30), .08, .09, Y, tint=G_); c = A([-.15, s * .80, .52])
        for i in range(12): a = i * np.pi / 6; r = A([math.cos(a), 0, math.sin(a)]); t = A([-r[2], 0, r[0]]); K.box("grey", c + r * .46, (.10, .075, .262), (r, Y, t), tint=G_); K.beam("grey", c + r * .08, c + r * .42, .045, .045, Y, tint=G_); K.box("iron", c + r * .515, (.012, .08, .275), (r, Y, t))
        lathe("grey", c - Y * .10, [(0, 0), (.09, 0), (.10, .1), (.09, .2), (0, .2)], 12, axis=Y)
    K.box("grey", (-1.04, 0, .92), (.04, 1.24, .36), tint=G_); K.beam("grey", (-.15, -.8, .52), (-.15, .8, .52), .08, .08, Z)
piece("cart")(cart)
def fence(K, rng):
    for z in (.32, .84): K.box("grey", (0, 0, z), (2.4, .05, .09), tint=G_)
    for i in range(12): K.box("grey", (-1.1 + i * .2, -.045, .55 + rng.uniform(-.05, .05)), (.10, .035, 1.1), tint=G_, jitter=.012, spread=.35)
    K.box("grey", (-1.2, 0, .65), (.15, .15, 1.35), tint=G_, jitter=.01)
piece("picket_fence")(fence)
def dummy(K, rng):
    K.beam("grey", (0, 0, 0), (0, 0, 1.25), .09, .09, X); [K.beam("grey", (0, 0, .04), (math.cos(a) * .38, math.sin(a) * .38, .03), .08, .07, Z) for a in np.arange(4) * np.pi / 2 + .4]; K.beam("grey", (-.62, 0, 1.38), (.62, 0, 1.38), .07, .07, Y)
    lathe("sack", (0, 0, .78), [(.10, 0), (.20, .05), (.185, .28), (.23, .55), (.21, .68), (.09, .76)], 14); lathe("sack", (0, 0, 1.52), [(.06, 0), (.125, .07), (.135, .16), (.10, .26), (0, .30)], 12)
    for s in (-1, 1): lathe("sack", (s * .16, 0, 1.38), [(.10, 0), (.085, .18), (.07, .34), (0, .36)], 10, axis=(s, 0, 0))
    for z, r in ((.95, .205), (1.22, .228), (1.53, .085)): lathe("leather", (0, 0, z), [(r, 0), (r + .012, .005), (r + .012, .04), (r, .045)], 14)
piece("training_dummy")(dummy)
def rack(K, rng):
    for s in (-1, 1): K.beam("grey", (s * 1.0, -.42, 0), (s * 1.0, .02, 1.15), .10, .10, X, tint=G_); K.beam("grey", (s * 1.0, .42, 0), (s * 1.0, -.02, 1.15), .10, .10, X, tint=G_)
    for y, z in ((-.24, .42), (0, 1.02)): K.beam("grey", (-1.1, y, z), (1.1, y, z), .09, .09, Y, tint=G_)
    for i in range(7):
        x = -.85 + i * .283; a, b = A([x, -.34, .12]), A([x, .06, 1.55 if i % 3 else 2.1]); d = unit(b - a)
        if i % 3: K.beam("steel", a, a + (b - a) * .70, .055, .010, Y, bevel=.003); K.beam("iron", a + (b - a) * .70 - X * .12, a + (b - a) * .70 + X * .12, .03, .03, Y); K.beam("leather", a + (b - a) * .71, a + (b - a) * .87, .032, .032, Y); K.box("iron", a + (b - a) * .89, (.05, .05, .05))
        else: K.beam("grey", a, b, .035, .035, Y); K.beam("steel", b, b + d * .28, .06, .014, Y, bevel=.003)
piece("weapon_rack")(rack)
def stall(col):
    def f(K, rng):
        w, d = 2.7, 2.0
        for x in (-1, 1): K.beam("grey", (x * w / 2, -d / 2, 0), (x * w / 2, -d / 2, 2.15), .10, .10, X, tint=G_); K.beam("grey", (x * w / 2, d / 2, 0), (x * w / 2, d / 2, 2.65), .10, .10, X, tint=G_); K.beam("grey", (x * w / 2, -d / 2, 2.12), (x * w / 2, d / 2, 2.62), .07, .07, Z)
        for y, z in ((-d / 2, 2.12), (d / 2, 2.62)): K.beam("grey", (-w / 2, y, z), (w / 2, y, z), .07, .07, Z)
        gx, gy = np.linspace(-w / 2 - .18, w / 2 + .18, 25), np.linspace(-d / 2 - .22, d / 2 + .12, 15); g = [[(x, y, 2.40 + (y / d) * .5 + .05 - .13 * (1 - (2 * abs(x) / w - 1) ** 2 if abs(x) < w / 2 else 0) * (1 - (2 * y / d) ** 2) + .012 * math.sin(x * 9 + y * 4)) for x in gx] for y in gy]; sheet(col, g)
        sheet(col, [[(x, -d / 2 - .22 - .02 * t, g[0][i][2] - .26 * t * (1 + .25 * math.cos(i * np.pi / 2))) for i, x in enumerate(gx)] for t in np.linspace(0, 1, 4)])
        for i in range(5): K.box("grey", (0, -.86 + i * .17, .86), (w - .1, .16, .05), tint=G_, spread=.3)
        for i in range(12): K.box("grey", (-w / 2 + .17 + i * .215, -.92, .43), (.20, .035, .84), tint=G_, spread=.35)
        for i in range(4):
            c = A([-1.0 + i * .66, -.52, .89]); K.box("grey", c + [0, 0, .05], (.52, .42, .11), tint=(.9, .7, .5))
            for j in range(18): lathe(("fruit", "meat", "sack", "fruit")[i], c + [rng.uniform(-.19, .19), rng.uniform(-.14, .14), .08 + rng.uniform(0, .07)], [(0, 0), (.040, .015), (.050, .045), (.03, .08), (0, .085)], 8, rng.uniform(.6, 1.3))
    return f
piece("stall_canvas", 2)(stall("canvas")); piece("stall_red", 3)(stall("red"))
def fire(K, rng, r=.62):
    for i in range(13): a = i * 2 * np.pi / 13; K.box("stone", (math.cos(a) * r, math.sin(a) * r, .09), (.24, .28, .2), ([math.cos(a), math.sin(a), 0], [-math.sin(a), math.cos(a), 0], Z), bevel=.05, jitter=.02, tint=pick(STONE))
    for i in range(7): a = i * .9; K.beam("coal", (math.cos(a) * .42, math.sin(a) * .42, .06), (-.05 * math.cos(a), -.05 * math.sin(a), .34), .09, .09, Z, jitter=.012)
    for i in range(40): K.box("ember", (rng.normal(0, .17), rng.normal(0, .17), .08), rng.uniform(.03, .08, 3), bevel=.008)
    for i in range(26): a, q = rng.uniform(0, 6.28), rng.random() ** .7 * .26; h = (.75 - 1.6 * q) * rng.uniform(.6, 1.2); p = A([math.cos(a) * q, math.sin(a) * q, .12]); lathe("glow" if i % 3 else "ember", p, [(0, 0), (.055, h * .2), (.045, h * .5), (.016, h * .8), (0, h)], 6)
def camp(K, rng):
    fire(K, rng)
    for s in (-1, 1): K.beam("iron", (s * .95, 0, 0), (s * .95, 0, 1.25), .045, .045, X)
    K.beam("iron", (-1.15, 0, 1.2), (1.15, 0, 1.2), .03, .03, Z)
    for i in range(4): lathe("meat", (-.42 + i * .28, 0, 1.2), [(0, -.13), (.09, -.09), (.115, 0), (.085, .10), (0, .13)], 10, axis=(.94, .1, .3))
piece("cook_fire")(camp)
def brazier(K, rng):
    K.box("stone", (0, 0, .38), (.85, .85, .76), bevel=.05, tint=(.9, .86, .8)); K.box("stone", (0, 0, .80), (1.0, 1.0, .12), bevel=.03, tint=(1, .96, .9))
    for i in range(12): a = i * np.pi / 6; K.beam("iron", (math.cos(a) * .22, math.sin(a) * .22, .88), (math.cos(a) * .42, math.sin(a) * .42, 1.25), .03, .02, Z)
    for r, z in ((.28, .98), (.42, 1.24)): lathe("iron", (0, 0, z), [(r, 0), (r + .02, 0), (r + .02, .04), (r, .04)], 24)
    for i in range(22): a, q = rng.uniform(0, 6.28), rng.random() ** .7 * .24; h = (.7 - 1.5 * q) * rng.uniform(.6, 1.2); lathe("glow" if i % 3 else "ember", (math.cos(a) * q, math.sin(a) * q, 1.02), [(0, 0), (.055, h * .2), (.045, h * .5), (.016, h * .8), (0, h)], 6)
piece("brazier")(brazier)
def lamp(K, rng):
    K.beam("grey", (0, 0, 0), (0, 0, 3.1), .17, .17, X, tint=G_); K.beam("grey", (-.15, 0, 2.95), (1.0, 0, 2.95), .13, .13, Y, tint=G_); K.beam("grey", (.05, 0, 2.35), (.6, 0, 2.9), .09, .09, Y, tint=G_); K.beam("iron", (.85, 0, 2.9), (.85, 0, 2.66), .02, .02, X); K.box("glow", (.85, 0, 2.45), (.12, .12, .24)); [K.box("iron", (.85, 0, z), (.26, .26, .05)) for z in (2.29, 2.63)]
    for i in (-1, 1):
        for j in (-1, 1): K.box("iron", (.85 + i * .10, j * .10, 2.46), (.02, .02, .32), bevel=0)
piece("lamp_post")(lamp)
def rampart(K, rng):
    masonry((0, 0, 0), X, -Y, 10, 6.2, course=(.32, .5), run=(.45, 1.0)); masonry((0, 2.0, 0), X, Y, 10, 6.2, course=(.32, .5), run=(.45, 1.0)); K.box("stone", (5, 1.0, 6.2), (10, 2.3, .22), bevel=.04)
    for i in range(6): K.box("stone", (.85 + i * 1.66, .10, 6.85), (.95, .5, 1.1), bevel=.05, jitter=.02, tint=pick(STONE)); K.box("stone", (.85 + i * 1.66, .10, 7.43), (1.05, .6, .12), bevel=.03)
    K.box("stone", (5, .10, 6.45), (10, .5, .4), bevel=.03)
piece("rampart_10m")(rampart)
def tower(K, rng):
    s = 5.2; h = 11.
    for o, u, n in (((0, 0, 0), X, -Y), ((s, 0, 0), Y, X), ((0, 0, 0), Y, -X), ((0, s, 0), X, Y)):
        masonry(o, u, n, s, h, course=(.34, .55), run=(.45, 1.0)); o = A(o, float); K.box("coal", o + u * s / 2 + Z * h * .62 + n * .02, (.22, .04, 1.2), (u, n, Z))
        for i in range(7): K.box("stone", o + u * (i + .5) * s / 7 + Z * (h + .05) + n * .22, (.34, .55, .5), (u, n, Z), bevel=.05, tint=pick(STONE))
        K.box("stone", o + u * s / 2 + Z * (h + .5) + n * .32, (s + .9, .5, .5), (u, n, Z), bevel=.04)
        for i in range(4): K.box("stone", o + u * (.2 + i * (s - .4) / 3) + Z * (h + 1.25) + n * .32, (.85, .5, 1.05), (u, n, Z), bevel=.05, jitter=.02, tint=pick(STONE))
    K.box("stone", (s / 2, s / 2, h + .3), (s, s, .2))
piece("tower")(tower)
def steps(K, rng):
    for i in range(9):
        for j in range(5): K.box("stone", (-1.6 + j * .8, .16 + i * .32, (i + .5) * .18 - .02), (.79, .38, .19), bevel=.025, jitter=.012, tint=pick(STONE))
    for s in (-1, 1): K.beam("stone", (s * 2.2, -.1, .16), (s * 2.2, 3.1, 1.82), .42, .45, X, bevel=.05)
piece("steps")(steps)
def retain(K, rng):
    masonry((0, 0, 0), X, -Y, 4, 1.62, course=(.2, .34)); K.box("stone", (1, -.02, 1.80), (1.96, .55, .2), bevel=.05, jitter=.01, tint=(1, .97, .9)); K.box("stone", (3, -.02, 1.80), (1.96, .55, .2), bevel=.05, jitter=.01, tint=(.95, .92, .87))
piece("terrace_wall_4m")(retain)
def notice(K, rng):
    for s in (-1, 1): K.beam("grey", (s * 1.15, 0, 0), (s * 1.15, 0, 2.4), .13, .13, Y, tint=G_)
    for i in range(8): K.box("grey", (0, 0, .92 + i * .175), (2.2, .05, .165), tint=(1, .85, .7), spread=.3)
    for i in range(16): K.box("paper", (-.84 + (i % 6) * .33 + rng.uniform(-.05, .05), -.035, 1.18 + (i // 6) * .42), (rng.uniform(.2, .3), .004, rng.uniform(.26, .38)), bevel=0)
    K.box("grey", (0, 0, 2.42), (2.7, .3, .07), tint=G_)
piece("notice_board")(notice)
tri = {k: sum(len(p.vertices) - 2 for o in v for p in o.data.polygons) for k, v in KIT.items()}; print("pieces", len(KIT), tri)
if not QUICK:
    for k, v in KIT.items(): [bpy.context.collection.objects.link(o) for o in v]; export(f"{OUT}/{k}.glb", v); [bpy.context.collection.objects.unlink(o) for o in v]
# ---------------- the square
from mathutils import Matrix
rng = np.random.default_rng(3)
def put(name, x, y, yaw=0, z=0, s=1):
    for o in KIT[name]: q = bpy.data.objects.new(name, o.data); q.matrix_world = Matrix.Translation((x, y, z)) @ Matrix.Rotation(math.radians(yaw), 4, "Z") @ Matrix.Scale(s, 4); bpy.context.collection.objects.link(q)
def load(path, x, y, yaw, z=0, s=1):
    was = set(bpy.data.objects); bpy.ops.import_scene.gltf(filepath=path); new = [o for o in bpy.data.objects if o not in was]
    for o in new:
        if o.parent is None: o.matrix_world = Matrix.Translation((x, y, z)) @ Matrix.Rotation(math.radians(yaw), 4, "Z") @ Matrix.Scale(s, 4) @ o.matrix_world
    return new
T1 = 1.62                                            # terrace height
load(f"{SAM}/guild-hall/guild_hall.glb", 7.0, 25.5, -44, T1); put("smithy", -11.5, 11.0, -7); put("anvil", -4.9, 5.6, 25)
for n, x, y, a in (("house_a", -25.5, -3.5, 0), ("house_b", -26, 8, -4), ("house_a", -23.5, 19, -10), ("house_b", -14, 28, -25), ("house_a", -25, 31, -15), ("house_b", 24.0, 16.5, 62), ("house_a", 27, 33, 40)): put(n, x, y, a, T1 if x > 20 else 0)
for i in range(9): put("rampart_10m", -52 + i * 10 + (5 if i > 4 else 0), 50, 0, 1, 1.1)
for x in (-34, -8, 20, 40): put("tower", x, 47, 0, 1, 1.15)
for i in range(7): put("terrace_wall_4m", 5.2 + i * 4, 9.6 - i * .55, -8)
put("steps", 2.6, 7.5, -8); put("terrace_wall_4m", -3.0, 10.9, 0)
c = A([7.2, -1.2])                                   # training yard
for i in range(17):
    a = i * 2 * np.pi / 17 + .2
    if i in (8, 9): continue
    p = c + A([math.cos(a) * 7.4, math.sin(a) * 5.7]); t = math.degrees(math.atan2(math.cos(a) * 5.7, -math.sin(a) * 7.4)); put("picket_fence", *p, t + 180)
for x, y, a in ((3.8, .6, 20), (8.6, 2.0, -20), (6.4, -4.0, 5), (11.4, -1.4, 60)): put("training_dummy", x, y, a)
put("weapon_rack", 1.3, -5.2, -38); put("weapon_rack", 9.4, 3.4, 190); put("cart", 13.5, -8.2, 205); put("cart", 14, 13.5, 160, T1); put("notice_board", 14.4, 16.4, 20, T1)
for n, x, y, a in (("stall_canvas", -17.0, -4.5, 78), ("stall_red", -16.5, 2.4, 85), ("stall_canvas", -15.2, 8.6, 60), ("stall_canvas", 17.5, -3.6, -70), ("stall_red", -14, 17.0, 60), ("stall_canvas", -13.0, 22, 65)): put(n, x, y, a)
put("cook_fire", -11.6, -3.4, 30); put("brazier", -1.2, 8.2); put("lamp_post", -2.4, -4.0, 200); put("lamp_post", 1.2, 10.4, 0, T1)
for i in range(46):
    x, y = [(-15.4, -7.8), (-3.2, 8.4), (-13.9, 5.6), (16.0, -7.0), (15.5, .6), (-12.6, 9.4), (18, 14), (-15.6, 13.5)][i % 8]; n = ("barrel", "barrel", "crate", "sack", "tub")[rng.integers(5)]; k = i // 8; put(n, x + (k % 3) * .8 + rng.normal(0, .08), y + (k // 3) * .8 + rng.normal(0, .08), rng.uniform(0, 360), T1 if (x, y) == (18, 14) else 0)
# ground
P = Kit(9); r2 = P.rng; hz = lambda x, y: .10 * math.sin(x * .31) * math.cos(y * .27)
def soil(m, x0, x1, y0, y1, z, t): P.quad(m, [(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z)], 2, t)
soil("stone", -260, 260, -40, 260, -.06, (.36, .31, .25)); P.quad("stone", [(5.2, 9.75, T1 - .03), (33, 5.9, T1 - .03), (260, 5.9, T1 - .03), (260, 260, T1 - .03), (5.2, 260, T1 - .03)][:4], 2, (.42, .39, .34)); P.quad("stone", [(5.2, 9.75, T1 - .031), (260, 260, T1 - .031), (5.2, 260, T1 - .031)], 2, (.42, .39, .34))
for lvl, x0, x1, y0, y1 in ((0, -17, 2, -14, 40), (0, 2, 5, -14, -7.5), (T1, 5.6, 24, 10.0, 22)):
    y = y0
    while y < y1:
        d = r2.uniform(.24, .36); x = x0 - r2.random()
        while x < x1:
            w = r2.uniform(.28, .55); inside = ((x - c[0]) / 9.2) ** 2 + ((y - c[1]) / 7.4) ** 2 < 1 and lvl == 0; edge = (y - 10.2 + (x - 5) * .139) < 0 and lvl > 0
            if not inside and not edge and r2.random() > .05: P.box("stone", (x + w / 2, y + d / 2 + .03 * math.sin(x * 2), lvl + r2.uniform(-.045, -.012)), (w - .035, d - .035, .10), bevel=.028, jitter=.012, tint=A(STONE[r2.integers(5)]) * .78)
            x += w
        y += d
for a in np.linspace(2.0, 5.6, 34): q = c + A([math.cos(a) * 9.3, math.sin(a) * 7.5]); P.box("stone", (*q, .03), (.30, .68, .2), ([math.cos(a), math.sin(a), 0], unit([-math.sin(a) * 9.3, math.cos(a) * 7.5, 0]), Z), bevel=.03, jitter=.012, tint=(1, .96, .9))
P.finish("ground", M)
if os.path.isdir(f"{SAM}/meadow/pieces"):
    src = {n: [o for o in load(f"{SAM}/meadow/pieces/{n}.glb", 0, 0, 0, -500) if o.type == "MESH"][0] for n in ("fir0", "fir1", "grass0", "grass1", "weed0")}
    def pl(n, x, y, s, z=0): o = bpy.data.objects.new(n, src[n].data); o.location = (x, y, z); o.scale = (s, s, s); o.rotation_euler = (0, 0, rng.uniform(0, 6.28)); bpy.context.collection.objects.link(o)
    for i in range(150): pl(("fir0", "fir1")[i % 2], rng.uniform(-90, 90), rng.uniform(64, 120), rng.uniform(.6, 1.1), -.3)
    for i in range(900): a = rng.uniform(0, 6.28); q = rng.normal(1.0, .10); x, y = c[0] + math.cos(a) * 8.3 * q, c[1] + math.sin(a) * 6.5 * q; y < 8.2 and pl(("grass0", "grass1", "grass0", "weed0")[i % 4], x, y, rng.uniform(.35, .8), -.05)
b = load(f"{SAM}/blacksmith/blacksmith.glb", -5.6, 6.1, 40)
from dresskit import aim
ar = [o for o in b if o.type == "ARMATURE"][0]
for q, w_, d in (("upperarm_l", "lowerarm_l", (.35, -.25, -.9)), ("lowerarm_l", "hand_l", (.5, -.7, -.45)), ("upperarm_r", "lowerarm_r", (-.35, .1, -.9)), ("lowerarm_r", "hand_r", (.2, -.95, .15))): aim(ar, q, w_, d)
def light(p, w, c_=(1, .45, .16)): l = bpy.data.lights.new("l", "POINT"); l.energy = w; l.color = c_; l.shadow_soft_size = .3; o = bpy.data.objects.new("l", l); o.location = p; bpy.context.collection.objects.link(o)
night = os.environ.get("NIGHT"); k = 5 if night else 1
for p in ((-4.2, 9.2, 1.7), (-11.6, -3.4, .9), (-1.2, 8.2, 1.7)): light(p, 110 * k)
if night:
    for p in ((-2.9, -4.2, 2.4), (2, 10.4, 4.0), (8, 17, 4), (14, 17, 4), (-15, 3, 2), (-15, -4, 2), (-13, 18, 2), (16, -4, 2), (-8, 44, 5), (22, 45, 5)): light(p, 260)
kw = dict(sun=(40, 0, 160), sun_power=.12, sun_colour=(.5, .62, 1), sky=(.05, .08, .17), sky_power=.35, exposure=.6) if night else dict(sun=(48, 0, -52), sun_power=6.2, sun_colour=(1, .85, .64), sky=(.50, .62, .80), sky_power=.8, exposure=.28)
shoot(f"{OUT}/hearthhaven_{'night' if night else 'square'}.png", (-4.5, -25.5, 11.5), (1.0, 8.0, 2.6), 27, (1200, 675) if QUICK else (1600, 900), 20 if QUICK else 56, **kw)
