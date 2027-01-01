"""Every town's own houses and landmarks. build(name) fills a Kit at the current detail level.

Reference Art followed: River City Overview and Riverside Townspeople (river, quay), Snowy Mountain City (ridge),
Snowy Fortress Bridges and Mountain Village People (frost), Forest Settlement Overview (alder),
Hearthhaven Training Square (haven); the World Map picture for bay, fen and vale."""
import math
import numpy as np
import townkit as T
from townkit import *

LIST = {}
def model(name, seed):
    def keep(fn): LIST[name] = (seed, fn); return fn
    return keep

RED, BLUE, GREEN, WINE, TEAL, OCHRE, NAVY = (.30, .035, .025), (.035, .075, .20), (.040, .10, .045), (.23, .028, .030), (.025, .11, .12), (.36, .20, .045), (.022, .035, .09)
WARM, DARKSTONE, GREY, SAND = (.235, .215, .180), (.082, .083, .088), (.228, .210, .180), (.33, .285, .215)
COPPER, GILT = (.10, .235, .195), (.52, .33, .10)

# ---------------------------------------------------------------- larger pieces
def ring_faces(k, x0, x1, y0, y1, z, h):
    return [Face(k, (x0, y0, z), X, -Y, x1 - x0, h), Face(k, (x1, y0, z), Y, X, y1 - y0, h), Face(k, (x1, y1, z), -X, Y, x1 - x0, h), Face(k, (x0, y1, z), -Y, -X, y1 - y0, h)]

def crenels(f, z, tint, w=.95, gap=.70, h=1.0, out=.28, corbel=True, snowy=False, ring=False):
    """A projecting parapet: corbels, a string course and merlons with cap stones."""
    k = f.k; L = f.L + 2 * out
    f_ = Face(k, f.at(-out, z, out), f.u, f.n, L, .75); f_.fill("town_ashlar", tint, scale=4.); k.poly("town_shade", [f.at(-out, z, 0), f.at(f.L + out, z, 0), f.at(f.L + out, z, out), f.at(-out, z, out)], A(tint) * .5, 1., -Z)
    k.poly("town_stone", [f.at(-out, z + .75, out), f.at(f.L + out, z + .75, out), f.at(f.L + out, z + .75, out - .5), f.at(-out, z + .75, out - .5)], A(tint) * .9, 1.5, Z); k.poly("town_ashlar", [f.at(-out, z, out - .5), f.at(f.L + out, z, out - .5), f.at(f.L + out, z + .75, out - .5), f.at(-out, z + .75, out - .5)], A(tint) * .8, 4., -f.n)
    if corbel and T.D == 0:
        for i in range(int(f.L / .62) + 1): k.box("town_stone", f.at(min(f.L, i * .62), z - .17, out * .45), (.24, out * 1.05, .34), (f.u, f.n, Z), tint=tint, skip="yZ")
    m = max(2, int(round((L + gap) / (w + gap)))); step = (L - w) / (m - 1)
    for i in range(m - ring):
        c = f.at(-out + w / 2 + i * step, z + .75 + h / 2, out - .25); k.box("town_stone", c, (w, .5, h), (f.u, f.n, Z), bevel=.04, jitter=.015, tint=tint, scale=1.6, skip="z")
        if T.D < 2: k.box("town_stone", c + Z * (h / 2 + .05), (w + .12, .62, .10), (f.u, f.n, Z), bevel=.02, tint=A(tint) * 1.08)
        if snowy and T.D < 2: k.box("town_snow", c + Z * (h / 2 + .15), (w + .06, .56, .11), (f.u, f.n, Z), bevel=.05, tint=SNOW, spread=0)

def slit(f, x, z, h=1.3, lit=False):
    f.k.box("town_glass" if lit else "town_shade", f.at(x, z, -.02), (.26, .10, h), (f.u, f.n, Z), tint=(.02, .02, .022), skip="y")
    if T.D == 0:
        for s in (-1, 1): f.k.box("town_stone", f.at(x + s * .24, z, .02), (.22, .10, h + .3), (f.u, f.n, Z), bevel=.03, tint=GREY, skip="y")

def square_tower(k, cx, cy, w, h, tint, roof=None, foot=3., snowy=0., win=(), banners=None, wall="town_ashlar", lit=True, belt=True):
    r = w / 2; F = ring_faces(k, cx - r, cx + r, cy - r, cy + r, 0, h)
    for f in F:
        hs = [window(f, f.L / 2, z, .9, 1.7, stone=A(tint) * 1.2, arch=True) for z in win]
        f.fill(wall, tint, hs, 4., .3, foot, grime=.2); quoins(f, A(tint) * 1.12, h=(.4, .62))
        base = Face(k, f.at(-.22, -foot, .22), f.u, f.n, f.L + .44, foot + 1.1); base.fill(wall, A(tint) * .88, scale=4.); k.poly("town_stone", [f.at(-.22, 1.1, .22), f.at(f.L + .22, 1.1, .22), f.at(f.L, 1.4, 0), f.at(0, 1.4, 0)], tint, 1.5)
        if not win: [slit(f, f.L / 2, h * t, lit=lit) for t in (.42, .74)]
        if belt and T.D < 2: k.box("town_stone", f.at(f.L / 2, h * .58, .04), (f.L + .16, .16, .22), (f.u, f.n, Z), bevel=.03, tint=A(tint) * 1.1, skip="y")
    if roof:
        kind, rise = roof; e = r + .55
        for f in F: sl = Slope(k, f.at(-.55, h - .12, .55), f.u, unit(-f.n * e + Z * rise), 2 * e, math.hypot(e, rise), (e, e)); cover(sl, kind); snow(sl, cover_=snowy) if snowy else None
        k.lathe("town_metal", (cx, cy, h + rise - .3), [(.13, 0), (.05, .3), (.10, .55), (.10, .62), (.02, .8), (0, 1.5)], 8, GILT); k.box("town_shade", (cx, cy, h - .1), (2 * e, 2 * e, .1), tint=A(tint) * .4)
    else:
        for f in F: crenels(f, h, tint, snowy=bool(snowy), ring=True)
        k.poly("town_stone", [f.at(0, h + .1) for f in F], A(tint) * .8, 1.6, Z)
        if snowy: k.poly("town_snow", [f.at(0, h + .2) for f in F], SNOW, 2., Z)
    if banners is not None: [banner(f, f.L / 2, h * .70, w * .26, h * .30, banners) for f in F[:2]]
    k.block((cx - r - .2, cy - r - .2, -foot), (cx + r + .2, cy + r + .2, h)); return F

def curtain(k, x0, x1, h, tint, thick=1.8, foot=3., buttress=5., snowy=False, wall="town_ashlar"):
    """A town wall along x with a walk on top, crenellated on the outside (-Y)."""
    out, back = Face(k, (x0, 0, 0), X, -Y, x1 - x0, h), Face(k, (x1, thick, 0), -X, Y, x1 - x0, h); out.fill(wall, tint, (), 4., foot=foot, grime=.22); back.fill(wall, tint, (), 4., foot=foot, grime=.22)
    k.poly("town_stone", [(x0, 0, h), (x1, 0, h), (x1, thick, h), (x0, thick, h)], A(tint) * (.95 if not snowy else 1), 1.6, Z)
    f = Face(k, (x0, 0, 0), X, -Y, x1 - x0, h); k_out = 0.
    crenels(Face(k, (x0 + .28, 0, 0), X, -Y, x1 - x0 - .56, h), h, tint, snowy=snowy)
    if T.D < 2:
        k.box("town_stone", ((x0 + x1) / 2, thick - .12, h + .18), (x1 - x0, .28, .36), bevel=.03, tint=tint)
        for x in np.arange(x0 + buttress / 2, x1, buttress):
            q = h * .72; w = .95; pts = lambda y: 0
            k.box(wall, (x, -.36, (q - foot) / 2), (w, .74, q + foot), tint=tint, scale=4., skip="YzZ", grain=2, spread=.05); k.poly("town_stone", [(x - w / 2, -.73, q), (x + w / 2, -.73, q), (x + w / 2, 0, q + .85), (x - w / 2, 0, q + .85)], A(tint) * 1.1, 1.5); [k.poly("town_stone", [(x + s * w / 2, -.73, q), (x + s * w / 2, 0, q), (x + s * w / 2, 0, q + .85)], tint, 1.5, X * s) for s in (-1, 1)]
    if snowy: k.poly("town_snow", [(x0, .3, h + .07), (x1, .3, h + .07), (x1, thick - .3, h + .07), (x0, thick - .3, h + .07)], SNOW, 2., Z)
    k.block((x0, -.3, -foot), (x1, thick + .05, h))

def arch_wall(k, y, w, h, half, spring, tint, thick, foot=3., n=-1, wall="town_ashlar"):
    """A wall face at y pierced by one round arch, with cut voussoirs."""
    f = Face(k, (-w / 2, y, 0), X, -Y, w, h) if n < 0 else Face(k, (w / 2, y, 0), -X, Y, w, h); c = w / 2; top = spring + half
    f.fill(wall, tint, [(c - half, c + half, -foot, top)], 4., .01, foot, grime=.2); m = (12, 8, 4)[T.D]
    for s in (-1, 1): k.poly(wall, [f.at(c + s * half, top)] + [f.at(c + s * half * math.cos(a), spring + half * math.sin(a)) for a in np.linspace(0, math.pi / 2, m)], tint, 4., f.n)
    v = 17 if T.D == 0 else 7
    if T.D < 2:
        for i in range(v):
            a = math.pi * (i + .5) / v; r = X * math.cos(a) + Z * math.sin(a); R = half + .30
            k.box("town_stone", (0, y + n * .05, spring) + r * (R + (.10 if i == v // 2 else 0)), (.62, R * math.pi / v - .02, .34), (r, np.cross(-Y * -n, r), Y * n), bevel=.03, jitter=.01, tint=A(tint) * 1.15, scale=1.4, skip="z")
        for s in (-1, 1): k.box("town_stone", (s * (half + .30), y + n * .05, spring / 2), (.62, .34, spring), bevel=.03, tint=A(tint) * 1.1, scale=1.4)
    return f

def passage(k, half, spring, y0, y1, tint, wall="town_ashlar"):
    m = (14, 8, 5)[T.D]; P = [(-half, -.5)] + [(half * math.cos(a), spring + half * math.sin(a)) for a in np.linspace(math.pi, 0, m)] + [(half, -.5)]; run = np.r_[0, np.cumsum(np.hypot(*np.diff(A(P), axis=0).T))]
    F = [[2 * i, 2 * i + 1, 2 * i + 3, 2 * i + 2] for i in range(len(P) - 1)]; V = [p for x, z in P for p in ((x, y0, z), (x, y1, z))]; k.add(wall, V, F, [A([(y0, run[i]), (y1, run[i]), (y1, run[i + 1]), (y0, run[i + 1])]) / 4. for i in range(len(P) - 1)], A(tint) * .75)

def gate(k, tint, h=9., towers=12., tw=6.5, half=2.4, roof=None, banners=None, snowy=0., wall="town_ashlar", doors=True):
    """Two towers and an arched passage between them, along x. The road runs along y."""
    d = 5.; w = 2 * half + 3.2; s_ = w / 2 + tw / 2 - .2; spring = 3.0
    for y, n in ((-d / 2, -1), (d / 2, 1)): f = arch_wall(k, y, w, h, half, spring, tint, d, n=n, wall=wall); crenels(Face(k, f.at(.3, 0), f.u, f.n, f.L - .6, h), h, tint, snowy=bool(snowy)); [slit(f, f.L / 2 + q, h - 1.7, 1.1, True) for q in (-1.3, 1.3)]
    passage(k, half, spring, -d / 2, d / 2, tint, wall); k.poly("town_stone", [(-w / 2, -d / 2, h + .05), (w / 2, -d / 2, h + .05), (w / 2, d / 2, h + .05), (-w / 2, d / 2, h + .05)], tint, 1.6, Z)
    for s in (-1, 1):
        square_tower(k, s * s_, 0, tw, towers, tint, roof, snowy=snowy, wall=wall, banners=None); k.block((s * half if s > 0 else -w / 2, -d / 2, -3), (w / 2 if s > 0 else -half, d / 2, h))
        if banners is not None: banner(Face(k, (s * s_ - tw / 2, -tw / 2, 0), X, -Y, tw, towers), tw / 2, towers * .78, 1.5, 4.6, banners)
        if doors: k.box("town_wood", (s * (half + .1) * .99, -.2, 2.0), (.16, half * 1.1, 4.2), tint=WOOD["brown"], scale=1.); [k.box("town_iron", (s * (half - .02), -.2, z), (.05, half * 1.1, .14), tint=IRON) for z in (.9, 2.1, 3.3)] if T.D == 0 else None
        k.mark("fire", (s * (half + 1.2), -tw / 2 - 1.1, 0))
    k.block((-half, -d / 2, spring + half), (half, d / 2, h))

def dome(k, c, r, h, tint=COPPER, ribs=16, mat="town_copper", drum=1.6, stone=SAND, lantern=True, windows=True, rib=None):
    """A dome on a windowed drum, with raised ribs and a gilt lantern."""
    x, y, z = c; n = (32, 16, 10)[T.D]
    k.lathe("town_ashlar", c, [(r * 1.02, -.6), (r * 1.02, drum)], n, stone, scale=4.); k.lathe("town_stone", (x, y, z + drum), [(r * 1.02, -.02), (r * 1.12, .05), (r * 1.12, .28), (r, .34)], n, A(stone) * 1.1, smooth=False)
    if windows and T.D < 2:
        m = 12 if r > 2.4 else 8
        for i in range(m):
            a = 2 * math.pi * (i + .5) / m; o = A([math.cos(a), math.sin(a), 0]); u = A([-math.sin(a), math.cos(a), 0]); q = c + o * r * 1.03; w = r * .24; k.box("town_glass", q + Z * drum * .48, (w, .06, drum * .62), (u, o, Z), tint=(.04, .05, .06), skip="y")
            for s in (-1, 1): k.box("town_stone", q + u * s * (w / 2 + .09) + Z * drum * .48, (.16, .22, drum * .74), (u, o, Z), tint=A(stone) * 1.15)
    ph = np.linspace(0, math.pi / 2 * .94, (11, 7, 4)[T.D]); prof = [(r * math.cos(a) ** .92, drum + .3 + h * math.sin(a)) for a in ph]
    k.lathe(mat, c, prof, n, tint, ribs=lambda j, i: A(tint) * ((.82, 1.12)[(j * ribs // n) % 2] if T.D < 2 else 1) * (1 - .25 * i / len(prof)))
    if T.D < 2:
        for i in range(ribs if T.D == 0 else 8):
            a = 2 * math.pi * i / (ribs if T.D == 0 else 8); o = A([math.cos(a), math.sin(a), 0]); P = [A(c) + o * (p + .02) + Z * q for p, q in prof]
            for p, q in zip(P, P[1:]): k.beam("town_metal", p, q, .11 if r > 2 else .07, .10, o + Z * .4, tint=rib if rib is not None else A(tint) * .6 + A(GILT) * .25, skip="yzZ", spread=0)
    if lantern:
        t = drum + .25 + h; q = max(.35, r * .16); k.lathe("town_stone", (x, y, z + t - .15), [(q * 1.2, 0), (q * 1.2, .15), (q, .2), (q, .2 + q * 1.8), (q * 1.25, .25 + q * 1.8)], 8, A(stone) * 1.1, smooth=False); k.lathe("town_metal", (x, y, z + t + .1 + q * 1.8), [(q * 1.25, 0), (q, q * .7), (.10, q * 1.4), (.06, q * 1.7), (.16, q * 1.9), (.16, q * 2.1), (0, q * 3.6)], 12, GILT)

def grand(k, x0, x1, y0, y1, floors, stone, roof, bays, trim=None, foot=2.5, wall="town_ashlar", cornice=True, wood=WOOD["dark"], front_only=(), bars=(.10, .08, .06), z=0., way=None):
    """A dressed-stone range: pilasters, tall windows, a cornice and a hipped roof (kind, rise)."""
    trim = A(stone) * 1.18 if trim is None else trim; h0 = z
    for i, h in enumerate(floors):
        for f in ring_faces(k, x0, x1, y0, y1, z, h):
            m = max(2, int(round(f.L / bays))); hs = [window(f, (j + .5) * f.L / m, h * .22 if i else .9, min(1.15, bays * .42), h * .60 if i else h * .52, wood, trim, arch=i == 0, bars=bars) for j in range(m) if not (f.n[1] < -.5 and any(a - 1.2 < f.at((j + .5) * f.L / m, 0)[0] < b + 1.2 for a, b in front_only) and i == 0)]
            if way and i == 0 and f.n[1] < -.5: hs.append((f.L / 2 - way[0] / 2, f.L / 2 + way[0] / 2, 0, way[1])); door(f, f.L / 2, way[0], way[1], WOOD["red"], A(trim) * 1.05, wide=True, steps=way[2], wall=(wall, stone, 4. if wall != "town_brick" else 1.4))
            f.fill(wall, stone, hs, 4. if wall != "town_brick" else 1.4, .28, foot if i == 0 else 0, grime=.18)
            if T.D < 2:
                for j in range(m + 1): (way and i == 0 and f.n[1] < -.5 and abs(j * f.L / m - f.L / 2) < way[0] / 2 + .5) or k.box("town_stone", f.at(min(f.L - .2, max(.2, j * f.L / m)), h / 2, .06), (.42, .16, h), (f.u, f.n, Z), bevel=.02, tint=trim, skip="yzZ", scale=1.6)
                k.box("town_stone", f.at(f.L / 2, h - .10, .12), (f.L + .4, .30, .22), (f.u, f.n, Z), bevel=.03, tint=trim, skip="y")
        z += h
    if roof:
        kind, rise = roof; ox = .45; w, d = x1 - x0 + 2 * ox, y1 - y0 + 2 * ox; r = min(w, d) / 2
        for f in ring_faces(k, x0 - ox, x1 + ox, y0 - ox, y1 + ox, z, 1): sl = Slope(k, f.at(0, 0), f.u, unit(-f.n * r + Z * rise), f.L, math.hypot(r, rise), (r, r)); cover(sl, kind)
        if T.D < 2:
            a, b = (A([x0 - ox + r, (y0 + y1) / 2, z + rise]), A([x1 + ox - r, (y0 + y1) / 2, z + rise])) if w > d else (A([(x0 + x1) / 2, y0 - ox + r, z + rise]), A([(x0 + x1) / 2, y1 + ox - r, z + rise]))
            k.beam("town_metal", a, b, .3, .16, Z, tint=A(trim) * .5) if np.linalg.norm(b - a) > .3 else None
    k.block((x0 - .1, y0 - .1, h0 - foot), (x1 + .1, y1 + .1, z)); return z

def stairs(k, x0, x1, y, n, tint, rise=.17, run=.34, cheek=True):
    """Steps climbing toward +Y up to y."""
    for i in range(n): k.box("town_stone", ((x0 + x1) / 2, y - run * (n - i - .5), rise * (i + 1) / 2 - .3), (x1 - x0, run + .02, rise * (i + 1) + .6), bevel=.02, tint=tint, scale=1.5, skip="z", spread=.08); k.block((x0, y - run * (n - i), -.3), (x1, y - run * (n - i - 1), rise * (i + 1)))
    if cheek:
        for x in (x0 - .25, x1 + .25): k.box("town_stone", (x, y - run * n - .1, .5), (.6, .6, 1.4), bevel=.04, tint=A(tint) * 1.1); k.beam("town_stone", (x, y - run * n, .55), (x, y, rise * n + .55), .5, .4, Z, tint=A(tint) * 1.05, scale=1.5); k.mark("fire", (x, y - run * n - .9, 0))

def pediment(k, x0, x1, y, z, tint, columns=4, h=5.4, deep=2.6):
    """A columned porch."""
    w = x1 - x0; k.box("town_stone", ((x0 + x1) / 2, y - deep / 2, .15), (w + .6, deep + .4, .9), bevel=.04, tint=tint, scale=1.6); k.block((x0 - .3, y - deep - .2, -.3), (x1 + .3, y, .6))
    for i in range(columns): x = x0 + .45 + (w - .9) * i / (columns - 1); k.lathe("town_stone", (x, y - deep + .45, .5), [(.44, 0), (.44, .16), (.36, .26), (.33, h * .5), (.29, h - 1.05), (.36, h - .95), (.44, h - .8), (.44, h - .7)], 14, tint); k.block((x - .35, y - deep + .1, 0), (x + .35, y - deep + .8, h))
    k.box("town_stone", ((x0 + x1) / 2, y - deep / 2, h + .15), (w + .3, deep + .1, .75), bevel=.03, tint=A(tint) * 1.05, scale=1.6); half = w / 2 + .25; P = .46
    f = Face(k, (x0 - .25, y - deep + .1, h + .5), X, -Y, w + .5, 1); gable_end(k, f, half, P, "ashlar", tint, None); gable_roof(k, (x0 + x1) / 2, y - deep + .2, y + .6, half, h + .5, P, "blue", over=.2, verge=None, ridge=False)
    for s in (-1, 1): k.beam("town_stone", ((x0 + x1) / 2 + s * (half + .2), y - deep + .02, h + .45), ((x0 + x1) / 2, y - deep + .02, h + .55 + half * P), .3, .3, Y, tint=A(tint) * 1.12)

def flag(k, c, h, colour):
    k.beam("town_wood", c, A(c, float) + Z * h, .08, .08, X, tint=WOOD["dark"]); p = A(c, float) + Z * (h - .1); m = (8, 4, 2)[T.D]
    k.sheet("town_cloth", [[p + X * 1.7 * i / m + Y * .16 * math.sin(i * 1.1) * i / m - Z * (t * (1 - .25 * i / m) + .1 * i / m) for i in range(m + 1)] for t in (1.05, .5, 0)], colour, 1., both=True)

# ================================================================ Rivers Bend, the river city
RIV = dict(stone=WARM, wood=WOOD["dark"], plaster=(.56, .49, .37), pattern="cross", flowers=[RED, (.55, .30, .04), (.45, .10, .30)])
@model("river_a", 11)
def _(k):
    F, S, t = house(k, 8.6, 9, [(3.3, "rubble"), (2.8, "timber"), (2.6, "timber")], dict(kind="clay", pitch=1.2, dormers=[(0, .45, .30), (1, .45, .30)]), [2, 4, 4], jetty=.35, shutters=WINE, doorway=dict(x=0), **RIV)
    chimney(k, 2.4, 6.4, .9, 9, t + .7, "town_brick", (.20, .085, .055)); sign(F[0][0], 2.3, 2.95, WINE); ivy(F[0][0], 7.6, 1.6, 4.6)
@model("river_b", 12)
def _(k):
    F, S, t = house(k, 11, 8.4, [(3.2, "rubble"), (2.7, "timber")], dict(kind="brownclay", pitch=1.15, along="x", dormers=[(0, .2, .28), (0, .5, .28), (0, .8, .28)]), [4, 6], jetty=.4, brick=.45, doorway=dict(x=-2.8), **RIV)
    chimney(k, -4.2, 4.2, 1., 6.5, t + 1., "town_brick", (.20, .085, .055)); awning(F[0][0], 5.6, 10.4, 2.75, 1.9, RED, stripe=(.52, .45, .33))
@model("river_c", 13)
def _(k):
    F, S, t = house(k, 9.4, 9, [(3.5, "ashlar"), (3.1, "ashlar"), (2.6, "timber")], dict(kind="slate", pitch=1.25, along="x", dormers=[(0, .3, .3), (0, .7, .3)]), [3, 4, 5], jetty=.0, doorway=dict(x=0, w=1.4, h=2.6), shutters=None, **{**RIV, "stone": SAND, "pattern": "close"})
    chimney(k, 3.6, 4.6, 1.1, 9, t + 1., tint=SAND); banner(F[1][0], 4.7, 2.6, .8, 2.3, NAVY)
@model("river_d", 14)
def _(k):                                                                  # a pair of narrow houses under two gables
    for x, w, fl, kd, sh, pl in ((-2.9, 5.6, [(3.1, "rubble"), (2.7, "timber"), (2.5, "timber")], "clay", TEAL, (.55, .44, .27)), (2.75, 5.4, [(2.9, "plaster"), (2.5, "timber"), (2.4, "timber")], "brownclay", GREEN, (.50, .47, .41))):
        with k.at((x, 0, 0)): F, S, t = house(k, w, 8.6, fl, dict(kind=kd, pitch=1.35, over=.28), [1, 2, 2], jetty=.0, shutters=sh, doorway=dict(x=-.9), **{**RIV, "plaster": pl}); chimney(k, 1.2, 6, .8, 8, t + .5, "town_brick", (.20, .085, .055), 1); sign(F[0][0], w - .7, 2.7, sh)
@model("river_e", 15)
def _(k):                                                                  # the inn with a gallery
    F, S, t = house(k, 10.6, 9.2, [(3.3, "rubble"), (2.9, "timber"), (2.5, "timber")], dict(kind="clay", pitch=1.1, along="x", hip=.4, dormers=[(0, .32, .3), (0, .68, .3)]), [4, 5, 5], jetty=.0, doorway=dict(x=0, w=1.5, h=2.6), shutters=GREEN, brick=.25, **{**RIV, "plaster": (.58, .42, .22)})
    gallery(F[1][0], .5, 10.1, .02, 1.25); chimney(k, 4.2, 6.6, 1.1, 8, t + .6, tint=WARM); sign(F[0][0], 7.6, 2.95, GREEN); ivy(F[0][0], 1.1, 1.8, 5.4)
@model("river_palace", 16)
def _(k):                                                                  # the domed guild palace
    st = SAND; z = grand(k, -15, 15, 0, 13, [4.8, 4.2], st, ("blue", 2.6), 2.7, front_only=[(-5, 5)])
    for s in (-1, 1):
        x = s * 17.5; h = grand(k, x - 4.2, x + 4.2, -3.5, 14, [4.8, 4.4], st, ("blue", 2.8), 2.7); dome(k, (x, 1, h + .6), 2.4, 2.9, ribs=12, drum=1.4, stone=st)
    grand(k, -5.2, 5.2, -1.6, 13.5, [5.2, 5.2, 2.2], st, None, 2.6, front_only=[(-5, 5)], way=(1.9, 3.9, 0)); pediment(k, -4.8, 4.8, -1.6, 0, A(st) * 1.15, 6, 6.2, 3.2)
    k.box("town_stone", (0, 6, 12.7), (10.9, 15.6, .4), bevel=.05, tint=A(st) * 1.15); dome(k, (0, 6, 13.0), 4.6, 5.0, ribs=20, drum=2.8, stone=st)
    for x in (-4.4, 4.4):
        for y in (-.8, 12.7): dome(k, (x, y, 12.9), .95, 1.2, ribs=8, drum=1.0, stone=st, windows=False)
    stairs(k, -4, 4, -4.8, 4, A(st) * 1.05, cheek=True); [banner(Face(k, (-15, 0, 0), X, -Y, 30, 9), x, 8.6, 1.0, 4.4, NAVY) for x in (5.45, 24.55)]
@model("river_cathedral", 17)
def _(k):                                                                  # grey stone, tall lancets, one great spire
    st = GREY; W, L, H = 8.5, 26., 11.5
    for f in ring_faces(k, -W / 2, W / 2, 0, L, 0, H):
        m = max(1, int(f.L / 4)); hs = []
        if f.n[1] < -.5:
            door(f, f.L / 2, 2.2, 4.0, WOOD["red"], A(st) * 1.2, wide=True, steps=3, lantern=True, wall=("town_ashlar", st, 4.)); hs = [(f.L / 2 - 1.1, f.L / 2 + 1.1, 0, 4.)]
        else: hs = [window(f, (j + .5) * f.L / m, 5.2, 1.5, 4.6, stone=A(st) * 1.2, arch=True) for j in range(m)] if abs(f.n[0]) > .5 else []
        f.fill("town_ashlar", st, hs, 4., .4, 3, grime=.15); quoins(f, A(st) * 1.1, h=(.4, .6))
        if abs(f.n[0]) > .5:
            for j in range(m + 1):                                         # stepped buttresses and pinnacles
                x = min(f.L - .4, max(.4, j * f.L / m)); [k.box("town_ashlar", f.at(x, q / 2 - 1, d / 2), (.8, d, q + 2), (f.u, f.n, Z), tint=A(st) * 1.05, scale=4., skip="yz", spread=.04) for q, d in ((9., .9), (5.4, 1.9))]; k.lathe("town_stone", f.at(x, 9, .5), [(.32, 0), (.32, 1.5), (.42, 1.6), (.05, 3.4), (0, 3.5)], 4, A(st) * 1.15, smooth=False)
    _, t = gable_roof(k, 0, 0, L, W / 2, H, 1.5, "slate", over=.3, verge=None)
    for f in (Face(k, (-W / 2, 0, H), X, -Y, W, 1), Face(k, (W / 2, L, H), -X, Y, W, 1)): gable_end(k, f, W / 2, 1.5, "ashlar", st, None)
    k.lathe("town_glass", (0, -.10, H - 1.2), [(1.75, 0), (0, .02)], 24, (.10, .05, .16), axis=-Y, smooth=False); k.lathe("town_stone", (0, .02, H - 1.2), [(1.75, 0), (1.8, .22), (2.15, .22), (2.2, 0)], 24, A(st) * 1.2, axis=-Y, smooth=False)
    [k.beam("town_stone", A([0, -.14, H - 1.2]), A([math.cos(a) * 1.8, -.14, H - 1.2 + math.sin(a) * 1.8]), .10, .10, -Y, tint=A(st) * 1.2, spread=0) for a in np.arange(12) * math.pi / 6] if T.D < 2 else None
    for s in (-1, 1): square_tower(k, s * 6.0, 1.9, 3.9, 14, st, ("slate", 5.4), win=(8.2,))
    square_tower(k, 0, L - 5, 6.4, 23, st, None, win=(14.6, 18.6))          # crossing tower and spire
    sp = 13.; [cover(Slope(k, f.at(0, 23.8), f.u, unit(-f.n * 2.7 + Z * sp), f.L, math.hypot(2.7, sp), (2.7, 2.7)), "slate") for f in ring_faces(k, -2.7, 2.7, L - 7.7, L - 2.3, 0, 1)]
    k.lathe("town_metal", (0, L - 5, 23.8 + sp - .4), [(.12, 0), (.2, .5), (.04, .8), (0, 2.4)], 8, GILT); k.block((-W / 2, 0, -3), (W / 2, L, H))
model("river_wall", 18)(lambda k: curtain(k, 0, 12, 8.6, GREY))
model("river_tower", 19)(lambda k: square_tower(k, 0, 0, 6.4, 13., GREY))
model("river_gate", 20)(lambda k: gate(k, GREY, banners=NAVY, half=2.8, h=9.4, towers=14.))

# ================================================================ Rivergate Quay
QUA = dict(foot=4.6, stone=SAND, wood=WOOD["black"], plaster=(.68, .64, .55), pattern="brace", flowers=[RED, (.60, .52, .42)])
@model("quay_a", 31)
def _(k): F, S, t = house(k, 8.2, 8.6, [(3.2, "ashlar"), (2.7, "timber"), (2.4, "timber")], dict(kind="clay", pitch=1.3, dormers=[(1, .5, .3)]), [2, 3, 3], jetty=.4, shutters=BLUE, doorway=dict(x=.0), **QUA); chimney(k, -2, 6, .9, 8, t + .6, "town_brick", (.20, .085, .055)); awning(F[0][0], .1, 2.7, 2.7, 1.5, (.60, .52, .38))
@model("quay_b", 32)
def _(k): F, S, t = house(k, 10.8, 8, [(3.0, "ashlar"), (2.7, "timber")], dict(kind="clay", pitch=1.2, along="x", dormers=[(0, .25, .3), (0, .75, .3)]), [3, 6], jetty=.45, doorway=dict(x=-2.6), **QUA); awning(F[0][0], 6, 10.4, 2.7, 1.8, RED); chimney(k, 3.4, 4, 1., 6, t + .8, tint=SAND)
@model("quay_c", 33)
def _(k):                                                                  # a merchant's warehouse with a hoist
    F, S, t = house(k, 9, 9.4, [(3.6, "ashlar"), (3.0, "timber"), (2.6, "timber")], dict(kind="brownclay", pitch=1.15), [2, 2, 2], jetty=.0, doorway=dict(x=0, w=2.2, h=2.9, wide=True), **{**QUA, "pattern": "close", "flowers": None})
    for i in (1, 2): f = F[i][0]; k.box("town_wood", f.at(4.5, 1.15, .06), (1.5, .10, 2.1), (X, -Y, Z), tint=WOOD["red"], scale=1.); [k.box("town_iron", f.at(4.5, z, .12), (1.45, .02, .07), (X, -Y, Z), tint=IRON) for z in (.5, 1.8)]
    p = A([0, 0, t - 1.0]); k.beam("town_wood", p + Y * .4, p - Y * 2., .24, .26, Z, tint=WOOD["dark"]); k.beam("town_wood", p - Y * .1 - Z * 1.2, p - Y * 1.4, .15, .15, X, tint=WOOD["dark"]); k.beam("town_cloth", p - Y * 1.8, p - Y * 1.8 - Z * 5.2, .04, .04, X, tint=(.25, .19, .11)); k.box("town_wood", p - Y * 1.8 - Z * 5.7, (.8, .8, .8), tint=WOOD["pale"], bevel=.02)
@model("quay_d", 34)
def _(k): F, S, t = house(k, 7.6, 8, [(2.9, "plaster"), (2.6, "plaster"), (2.3, "timber")], dict(kind="clay", pitch=1.25, along="x", dormers=[(0, .5, .3)]), [2, 3, 3], jetty=.0, shutters=TEAL, doorway=dict(x=-1.6), **QUA); ivy(F[0][0], 6.6, 1.7, 5.6); chimney(k, 2.6, 4, .9, 7, t + .7, "town_brick", (.20, .085, .055))
@model("quay_mill", 35)
def _(k):                                                                  # the water mill
    F, S, t = house(k, 9.5, 8.4, [(3.6, "ashlar"), (2.8, "upright")], dict(kind="brownclay", pitch=1.1, along="x"), [3, 3], jetty=.25, doorway=dict(x=1.6, w=1.5, h=2.5), wood_wall=WOOD["brown"], **{**QUA, "flowers": None}); c = A([-5.9, 4.2, 1.6]); R = 3.0; n = 20 if T.D == 0 else 12
    for sx in (-.75, .75):
        for i in range(n): a, b = 2 * math.pi * i / n, 2 * math.pi * (i + 1) / n; P = lambda a, r: c + X * sx + Y * math.cos(a) * r + Z * math.sin(a) * r; k.beam("town_wood", P(a, R), P(b, R), .10, .32, X * 0 + (P((a + b) / 2, 1) - c - X * sx), tint=WOOD["dark"]); k.beam("town_wood", P(a, .2), P(a, R), .12, .10, X, tint=WOOD["dark"]) if i % (n // 4 // 2 or 1) == 0 else None
    for i in range(n): a = 2 * math.pi * (i + .5) / n; o = Y * math.cos(a) + Z * math.sin(a); k.box("town_wood", c + o * (R - .15), (1.5, .06, .62), (X, np.cross(o, X), o), tint=WOOD["dark"])
    k.lathe("town_wood", c - X * 1.0, [(0, 0), (.24, .01), (.24, 2.6), (0, 2.6)], 10, WOOD["brown"], axis=X)

@model("quay_wall", 36)
def _(k):                                                                  # a stone embankment with bollards; the water side is -Y
    f = Face(k, (0, 0, 0), X, -Y, 12, .5); f.fill("town_ashlar", SAND, (), 4., foot=7, grime=.3); Face(k, (12, 1.4, 0), -X, Y, 12, .5).fill("town_ashlar", SAND, (), 4., foot=2)
    n = 10 if T.D == 0 else 2; [k.box("town_stone", ((i + .5) * 12 / n, .7, .58), (12 / n - .015, 1.6, .24), bevel=.03, tint=A(SAND) * 1.1, scale=1.5, spread=.12) for i in range(n)]
    [k.lathe("town_iron", (x, .5, .68), [(.17, 0), (.13, .1), (.12, .45), (.22, .52), (.22, .62), (0, .7)], 10, IRON) for x in (3, 9)]; [k.lathe("town_iron", (x, -.05, -1.2), [(.16, 0), (.2, .03), (.16, .06)], 10, IRON, axis=-Y) for x in (1.2, 6, 10.8)] if T.D == 0 else None; k.block((0, -.1, -7), (12, 1.5, .70))

# ================================================================ Ironridge, the mountain city
RID = dict(stone=DARKSTONE, wood=WOOD["black"], plaster=(.34, .32, .28), pattern="close", wood_wall=WOOD["dark"])
@model("ridge_a", 41)
def _(k): F, S, t = house(k, 8.8, 8.8, [(3.4, "block"), (2.9, "block")], dict(kind="slate", pitch=1.2, snow=.52, gable="block", dormers=[(0, .5, .32)]), [2, 3], doorway=dict(x=0, w=1.3, h=2.4), **RID); chimney(k, 2.6, 6.2, 1.1, 6, t + .9, tint=DARKSTONE, snowy=1); banner(F[1][0], 1.45, 2.5, .7, 2.2, WINE)
@model("ridge_b", 42)
def _(k): F, S, t = house(k, 11, 8.4, [(3.2, "block"), (2.7, "timber")], dict(kind="slate", pitch=1.1, along="x", snow=.46, dormers=[(0, .25, .3), (0, .75, .3)]), [4, 6], jetty=.35, doorway=dict(x=2.8), **RID); chimney(k, 0, 4.3, 1.2, 6, t + 1., tint=DARKSTONE, snowy=1); awning(F[0][0], .4, 4.8, 2.7, 1.8, (.22, .055, .035))
@model("ridge_c", 43)
def _(k): F, S, t = house(k, 7.8, 9, [(3.3, "rubble"), (2.8, "block"), (2.5, "timber")], dict(kind="slate", pitch=1.35, snow=.55), [2, 3, 3], jetty=.3, doorway=dict(x=-1.4), **RID); chimney(k, 2.2, 5, 1., 8, t + .5, tint=DARKSTONE, snowy=1); sign(F[0][0], 6.4, 2.9, WINE)
@model("ridge_forge", 44)
def _(k):                                                                  # a smithy with an open hearth and tall stacks
    F, S, t = house(k, 10.6, 8.4, [(4.2, "block")], dict(kind="slate", pitch=1.0, along="x", snow=.36), [0], doorway=dict(x=-3.6), **RID); f = F[0][0]
    k.box("town_shade", f.at(6.8, 1.3, .03), (3.4, .1, 2.6), (X, -Y, Z), tint=(.015, .012, .01)); k.box("town_flame", f.at(6.8, .95, .12), (1.7, .12, .35), (X, -Y, Z), tint=(1, .30, .05), spread=0); k.mark("torch", f.at(6.8, 1.3, .9)); [k.box("town_stone", f.at(6.8 + s * 1.9, 1.5, .25), (.5, .7, 3.), (X, -Y, Z), bevel=.04, tint=DARKSTONE) for s in (-1, 1)]; k.box("town_stone", f.at(6.8, 3.1, .25), (4.4, .75, .5), (X, -Y, Z), bevel=.04, tint=A(DARKSTONE) * 1.2)
    for x in (1.5, 3.4): chimney(k, x, 3.0, 1.4, 4.5, t + 2.6, tint=DARKSTONE, snowy=1)
@model("ridge_observatory", 45)
def _(k):
    ridge_terrace(k)
    with k.at((0, 6.5, 3.06)): observatory(k)
def observatory(k):                                                                  # brass and blue glass domes above the terrace
    st = (.155, .140, .115); BR, GL = (.30, .185, .070), (.045, .17, .26); z = grand(k, -9.5, 9.5, 0, 12, [4.6, 4.2], st, ("blue", 2.0), 2.7, trim=A((.20, .135, .062)), front_only=[(-3.4, 3.4)]); grand(k, -3.6, 3.6, -1.8, 13, [5., 5.2], st, None, 2.4, trim=A((.20, .135, .062)), front_only=[(-3.4, 3.4)], way=(2.0, 3.6, 3))
    dome(k, (0, 6, 10.2), 5.0, 5.2, GL, 24, "town_dome_glow", 2.4, st, rib=BR)
    for x, y, r in ((-7.2, 3.2, 2.1), (7.2, 3.2, 2.1), (-7.2, 9.6, 1.6), (7.2, 9.6, 1.6)): dome(k, (x, y, z + .3), r, r * 1.15, GL, 12, "town_dome_glow", 1.7, st, rib=BR)
    for s in (-1, 1): k.lathe("town_metal", (s * 10.6, 2, -1), [(.75, 0), (.75, 5.), (.95, 5.1), (.95, 5.4), (.6, 5.8), (.45, 12.), (.62, 12.1), (.62, 12.5), (.4, 12.5)], 16, BR); k.mark("smoke", (s * 10.6, 2, 12)); k.lathe("town_metal", (s * 10.4, -1.2, .1), [(.0, 0), (.8, .1), (1.15, .8), (1.0, 1.6), (.4, 2.1), (.3, 2.6), (.42, 2.7), (0, 2.9)], 16, BR)
@model("ridge_keep", 46)
def _(k):                                                                  # the black keep on its terrace, with banners
    st = DARKSTONE
    for f in ring_faces(k, -20, 20, 0, 24, 0, 7.5): f.fill("town_ashlar", st, (), 4., foot=4, grime=.2); crenels(Face(k, f.at(.3, 0), f.u, f.n, f.L - .6, 7.5), 7.5, st, snowy=True)
    k.poly("town_stone", [(-20, 0, 7.4), (20, 0, 7.4), (20, 24, 7.4), (-20, 24, 7.4)], A(st) * 1.2, 1.6, Z); k.block((-20, 0, -4), (20, 24, 7.5))
    for x in (-20, 20):
        for y in (0, 24): square_tower(k, x, y, 6.5, 14, st, snowy=1, banners=WINE)
    for x in (-9, 9): square_tower(k, x, 9, 6, 20, st, snowy=1, banners=WINE)
    square_tower(k, 0, 15, 13, 24, st, snowy=1, win=(16.,), banners=None); square_tower(k, -4.2, 18, 5.2, 31, st, snowy=1)
    for x in (-4.4, 4.4): banner(Face(k, (-6.5, 8.5, 0), X, -Y, 13, 24), 6.5 + x, 21, 1.9, 7.5, WINE)
    with k.at((0, -.6, 0)): f = arch_wall(k, -1.4, 9.5, 9.5, 2.0, 3.2, A(st) * 1.15, 2); crenels(Face(k, f.at(.3, 0), f.u, f.n, f.L - .6, 9.5), 9.5, st, snowy=True); k.box("town_wood", (0, -1.2, 2.6), (4.2, .12, 5.4), tint=WOOD["dark"], scale=1.); [Face(k, (s * 4.75, -1.4 if s > 0 else .6, 0), Y * s, X * s, 2, 9.5).fill("town_ashlar", st, (), 4., foot=3) for s in (-1, 1)]; k.block((-4.7, -1.4, -3), (4.7, .6, 9.5))
    [k.mark("fire", (s * 3.4, -3.4, 0)) for s in (-1, 1)]; [flag(k, (x, y, 26), 5, WINE) for x, y in ((5.6, 9.4), (5.6, 20.6))]; flag(k, (-4.2, 18, 33), 5, WINE)
model("ridge_wall", 47)(lambda k: curtain(k, 0, 12, 8.6, DARKSTONE, snowy=True))
model("ridge_tower", 48)(lambda k: square_tower(k, 0, 0, 6.8, 13.5, DARKSTONE, snowy=1, banners=WINE))

# ================================================================ Frostmere, the high village
FRO = dict(stone=(.145, .143, .145), wood=WOOD["dark"], plaster=(.44, .40, .33), wood_wall=(.135, .085, .050), bars=WOOD["dark"])
@model("frost_a", 51)
def _(k): F, S, t = house(k, 8.6, 8, [(2.8, "rubble"), (2.5, "log")], dict(kind="shingle", pitch=1.35, over=.8, snow=.86), [2, 3], jetty=.0, doorway=dict(x=0, w=1.2, h=2.2), **FRO); gallery(F[1][0], .3, 8.3, .05, 1.2, WOOD["brown"]); chimney(k, 2.2, 5.6, 1.1, 5, t + .8, tint=FRO["stone"], snowy=1)
@model("frost_b", 52)
def _(k): F, S, t = house(k, 9.6, 7.6, [(3.0, "log")], dict(kind="shingle", pitch=1.45, along="x", over=.7, snow=.9, dormers=[(0, .3, .28), (0, .7, .28)]), [3], doorway=dict(x=.0, w=1.2, h=2.2), **FRO); chimney(k, -3.4, 3.8, 1.3, 3, t + .9, tint=FRO["stone"], snowy=1)
@model("frost_c", 53)
def _(k): F, S, t = house(k, 8.2, 8, [(3.0, "rubble"), (2.5, "upright")], dict(kind="shingle", pitch=1.5, over=.65, snow=.82), [2, 3], jetty=.35, doorway=dict(x=-1.3), **FRO); chimney(k, -2.2, 5.6, 1., 5, t + .5, tint=FRO["stone"], snowy=1); sign(F[0][0], 6.7, 2.6, NAVY)
@model("frost_hold", 54)
def _(k):                                                                  # the hold: a great stair, a carved door between braziers, a tower over it
    st = (.15, .15, .155); f = Face(k, (-9, 0, 0), X, -Y, 18, 9); base = 2.4
    for g in ring_faces(k, -9, 9, 0, 12, 0, 10): g.fill("town_ashlar", st, (), 4., foot=4, grime=.2); quoins(g, A(st) * 1.15, h=(.45, .7)); crenels(Face(k, g.at(.3, 0), g.u, g.n, g.L - .6, 10), 10, st, snowy=True); [slit(g, x, 7.2, 1.5, True) for x in np.arange(2, g.L, 3.4)]
    k.poly("town_snow", [(-9, 0, 10.2), (9, 0, 10.2), (9, 12, 10.2), (-9, 12, 10.2)], SNOW, 2., Z); k.block((-9, 0, -4), (9, 12, 10)); square_tower(k, 5.2, 7, 6.6, 21, st, snowy=1, win=(13, 17)); square_tower(k, -7.4, 10, 5, 15, st, snowy=1)
    k.box("town_stone", (0, -1.9, base / 2 - .5), (13, 3.8, base + 1), bevel=.05, tint=A(st) * 1.1, scale=1.6); k.block((-6.5, -3.8, -.4), (6.5, 0, base))
    with k.at((0, -3.8, 0)): stairs(k, -2.6, 2.6, 0, 14, A(st) * 1.25)
    with k.at((0, 0, base)):
        for i, (w, d) in enumerate(((3.4, .12), (2.9, .35), (2.4, .6))): arch_wall(k, -1.0 + d, 7.4, 6.4, w / 2 + .1, 2.6, A(st) * (1.15 - i * .1), .3, 0, wall="town_ashlar") if i == 0 else None
        f2 = Face(k, (-3.7, -1.0, 0), X, -Y, 7.4, 6.4); door(Face(k, (-3.7, -.45, 0), X, -Y, 7.4, 6.4), 3.7, 3.0, 4.1, WOOD["black"], None, steps=0, lantern=False, wide=True); k.box("town_stone", (0, -.55, 6.5), (7.8, 1.3, .3), bevel=.04, tint=A(st) * 1.2); k.box("town_snow", (0, -.55, 6.72), (7.7, 1.2, .14), bevel=.05, tint=SNOW); [k.box("town_ashlar", (s * 3.65, -.5, 3.2), (.1, 1.0, 6.4), tint=st, scale=4.) for s in (-1, 1)]
        for s in (-1, 1): k.lathe("town_iron", (s * 5.2, -2.6, .0), [(.5, 0), (.12, .15), (.10, .7), (.62, 1.1), (.70, 1.45), (.62, 1.45), (.5, 1.2), (0, 1.15)], 14, IRON); k.lathe("town_flame", (s * 5.2, -2.6, 1.2), [(.45, 0), (.38, .35), (.15, .7), (0, 1.)], 9, (1, .42, .10)); k.mark("torch", (s * 5.2, -2.6, 2.0)); banner(Face(k, (-9, 0, 0), X, -Y, 18, 9), 9 + s * 6, 6.6, 1.5, 4.6, NAVY)
model("frost_wall", 55)(lambda k: curtain(k, 0, 12, 7.0, (.15, .15, .155), snowy=True))

# ================================================================ Alder Hollow, the forest settlement
ALD = dict(stone=(.20, .19, .165), wood=WOOD["brown"], plaster=(.60, .54, .42), pattern="brace", flowers=[(.45, .10, .30), (.50, .36, .05), (.18, .12, .45)])
@model("alder_a", 61)
def _(k): F, S, t = house(k, 8, 7.8, [(2.9, "rubble"), (2.6, "timber")], dict(kind="slate", pitch=1.3, dormers=[(0, .5, .32)], moss=.25), [2, 4], jetty=.35, shutters=GREEN, doorway=dict(x=0), **ALD); chimney(k, 2.2, 5.6, .95, 5, t + .7); ivy(F[0][0], .9, 1.6, 4.4)
@model("alder_b", 62)
def _(k): F, S, t = house(k, 9.8, 7.4, [(2.8, "timber"), (2.4, "timber")], dict(kind="brownclay", pitch=1.2, along="x", moss=.18, dormers=[(0, .3, .3), (0, .7, .3)]), [3, 5], jetty=.3, doorway=dict(x=-1.8), **ALD); chimney(k, 3.4, 3.7, 1., 5, t + .7); awning(F[0][0], 6.4, 9.4, 2.5, 1.6, OCHRE)
@model("alder_c", 63)
def _(k): F, S, t = house(k, 7.4, 7.6, [(2.7, "plaster"), (2.4, "timber")], dict(kind="shingle", pitch=1.45, moss=.4, over=.55), [2, 3], jetty=.3, shutters=TEAL, doorway=dict(x=1.2), **ALD); chimney(k, -2, 5, .9, 5, t + .5); sign(F[0][0], .9, 2.5, OCHRE)
@model("alder_d", 64)
def _(k): F, S, t = house(k, 9, 7.2, [(3.0, "rubble"), (2.4, "upright")], dict(kind="slate", pitch=1.25, along="x", moss=.35, hip=.35, dormers=[(0, .5, .3)]), [3, 4], jetty=.0, doorway=dict(x=0), wood_wall=(.16, .105, .062), **ALD); gallery(F[1][0], .4, 4.2, .02, 1.1); chimney(k, 3, 3.6, 1., 5, t + .7); ivy(F[0][0], 8, 1.7, 4.8)
@model("alder_academy", 65)
def _(k):                                                                  # brick, slate and domes of violet glass
    br = (.205, .085, .055); st = (.36, .33, .27); VI, TE, BR = (.20, .055, .42), (.04, .30, .27), (.30, .18, .07); z = grand(k, -11, 11, 0, 11, [4.2, 3.8, 3.0], br, ("slate", 3.4), 2.5, st, wall="town_brick", front_only=[(-2.6, 2.6)], bars=(.45, .42, .36))
    grand(k, -3.2, 3.2, -1.8, 11.5, [4.6, 4.2, 3.4], br, None, 2.1, st, wall="town_brick", front_only=[(-2.6, 2.6)], bars=(.45, .42, .36), way=(1.7, 3.3, 4))
    gable_end(k, Face(k, (-3.2, -1.8, 12.2), X, -Y, 6.4, 1), 3.2, .8, "brick", br, None); gable_roof(k, 0, -1.8, 5, 3.2, 12.2, .8, "slate", over=.25, verge=WOOD["dark"]); dome(k, (0, 6, 13.4), 3.6, 3.9, VI, 16, "town_dome_glow", 1.6, st, rib=BR)
    dome(k, (-7.4, 5.5, z + 1.2), 2.1, 2.5, VI, 12, "town_dome_glow", 1.6, st, rib=BR); dome(k, (7.4, 5.5, z + 1.2), 2.1, 2.5, TE, 12, "town_dome_glow", 1.6, st, rib=BR); dome(k, (12.6, 2.2, .3), 1.9, 2.2, TE, 12, "town_dome_glow", 2.6, st, rib=BR); k.block((10.6, .2, -2), (14.6, 4.2, 5)); [chimney(k, x, 9.6, 1.1, 10, 16.2, "town_brick", br, 3) for x in (-9, 9)]
@model("alder_hall", 66)
def _(k):                                                                  # the grey guild hall with flags and an arcade
    st = (.235, .232, .225); F, S, t = house(k, 18, 9.5, [(4.0, "ashlar"), (3.4, "ashlar")], dict(kind="slate", pitch=1.25, along="x", gable="ashlar", attic=False, dormers=[(0, .16, .3), (0, .84, .3)]), [7, 8], doorway=dict(x=0, w=2.0, h=3.2, wide=True, steps=3), **{**ALD, "stone": st, "flowers": None}, sag=.02)
    with k.at((0, -1.6, 0)): house(k, 6.6, 6, [(4.0, "ashlar"), (3.6, "ashlar"), (2.6, "ashlar")], dict(kind="slate", pitch=1.3, gable="ashlar"), [0, 3, 2], doorway=dict(x=0, w=2.0, h=3.2, wide=True, steps=3), sag=0, **{**ALD, "stone": st, "flowers": None}); [banner(Face(k, (-3.3, 0, 0), X, -Y, 6.6, 8), x, 7.4, .8, 3., WINE) for x in (.75, 5.85)]
    [flag(k, (x, 4.7, t - .3), 3.6, c) for x, c in ((-8.6, WINE), (-3.2, OCHRE), (3.2, BLUE), (8.6, WINE))]; chimney(k, -6, 6.6, 1.2, 7, t + .8, tint=st)
def palisade(k, L=12., h=5.2, wd=(.135, .078, .046)):
    """Forest wall: a stone foot, upright timbers and a roofed walk."""
    st = (.19, .18, .16); Face(k, (0, 0, 0), X, -Y, L, 1.5).fill("town_rubble", st, (), 3., foot=3); Face(k, (L, 1.9, 0), -X, Y, L, 1.5).fill("town_rubble", st, (), 3., foot=3)
    for f in (Face(k, (0, 0, 1.4), X, -Y, L, h - 1.4), Face(k, (L, 1.7, 1.4), -X, Y, L, h - 1.4)): boards(f, wd, (), True, spread=.3, wide=(.24, .34)); [k.beam("town_wood", f.at(0, z, .05), f.at(L, z, .05), .2, .16, f.n, tint=WOOD["dark"]) for z in (.25, h - 2.2)]
    [k.box("town_wood", (x, -.10, h / 2), (.30, .30, h), tint=WOOD["dark"], bevel=.02) for x in np.arange(0, L + .1, 3)]; k.box("town_wood", (L / 2, .95, h), (L, 2.9, .14), tint=WOOD["brown"], scale=1.2)
    m = int(L / .85) if T.D < 2 else 0; [k.box("town_wood", (.42 + i * L / max(m, 1), -.42, h + .62), (.56, .10, 1.2), tint=wd, bevel=.01, spread=.3) for i in range(m)]; k.beam("town_wood", (0, -.38, h + .45), (L, -.38, h + .45), .16, .10, Y, tint=WOOD["dark"]); rail(k, (0, 2.3, h), (L, 2.3, h), 1., WOOD["brown"], .5); k.block((0, -.2, -3), (L, 1.9, h))
model("alder_wall", 67)(palisade)
@model("alder_tower", 68)
def _(k):                                                                  # brick and timber turrets with pyramid roofs
    F = ring_faces(k, -2.1, 2.1, -2.1, 2.1, 0, 6.6); [(f.fill("town_brick", (.17, .082, .055), (), 1.4, foot=3, grime=.2), quoins(f, (.26, .24, .20)), slit(f, 2.1, 4.2, 1.2, True)) for f in F]
    for f in ring_faces(k, -2.45, 2.45, -2.45, 2.45, 6.6, 1.2): boards(f, (.135, .078, .046), ()); k.beam("town_wood", f.at(0, 1.2), f.at(4.9, 1.2), .2, .2, f.n, tint=WOOD["dark"]); [k.beam("town_wood", f.at(x, 1.2, -.1), f.at(x, 2.9, -.1), .2, .2, f.n, tint=WOOD["dark"]) for x in (.12, 2.45)]
    for f in ring_faces(k, -3.0, 3.0, -3.0, 3.0, 9.3, 1): cover(Slope(k, f.at(0, 0), f.u, unit(-f.n * 3 + Z * 3.4), 6, math.hypot(3, 3.4), (3, 3)), "brownclay")
    k.box("town_shade", (0, 0, 6.6), (4.8, 4.8, .1), tint=WOOD["dark"]); k.lathe("town_metal", (0, 0, 12.6), [(.1, 0), (.14, .2), (0, 1.2)], 6, GILT); k.block((-2.2, -2.2, -3), (2.2, 2.2, 7.8)); k.mark("lamp", (0, -2.5, 3))
@model("alder_gate", 69)
def _(k): gate(k, (.20, .10, .068), h=6.6, towers=8.2, tw=4.6, half=2.6, roof=("brownclay", 3.8), wall="town_brick", banners=WINE)
@model("alder_fountain", 70)
def _(k):
    st = (.30, .29, .265); n = 24; k.lathe("town_stone", (0, 0, 0), [(3.1, -.4), (3.1, .16), (2.75, .2), (2.7, .75), (2.8, .85), (2.45, .85), (2.4, .35), (0, .3)], n, st, smooth=False); k.lathe("town_water", (0, 0, .62), [(2.42, 0), (0, .01)], n, (.05, .10, .11), smooth=False); k.lathe("town_stone", (0, 0, .3), [(.6, 0), (.42, .3), (.32, 1.1), (.55, 1.3), (1.25, 1.65), (1.3, 1.78), (1.1, 1.74), (.3, 1.6), (.22, 2.3), (.5, 2.6), (.55, 2.7), (.2, 2.65), (.12, 3.1), (.2, 3.3), (0, 3.5)], n, A(st) * 1.1)
    k.lathe("town_water", (0, 0, 2.0), [(1.16, 0), (0, .01)], n, (.05, .10, .11), smooth=False); [k.lathe("town_ice", A([math.cos(a) * 1.28, math.sin(a) * 1.28, .7]), [(.05, 0), (.02, 1.35)], 5, (.6, .72, .78)) for a in np.arange(8) * math.pi / 4] if T.D < 2 else None; k.block((-2.5, -2.5, -.4), (2.5, 2.5, 1.2))

# ================================================================ Shadowfen, crooked houses under moss
FEN = dict(stone=(.105, .11, .092), wood=WOOD["black"], plaster=(.30, .28, .20), wood_wall=(.090, .075, .055), bars=WOOD["black"])
def stilts(k, w, d, h=1.0):
    for x in np.linspace(-w / 2 + .2, w / 2 - .2, 4):
        for y in (.1, d / 2, d - .1): k.lathe("town_wood", (x, y, -2.4), [(.20, 0), (.16, h + 2.4)], 8, WOOD["black"])
@model("fen_a", 71)
def _(k):
    with k.at((0, 0, .9)): F, S, t = house(k, 8, 7.6, [(2.7, "upright"), (2.2, "upright")], dict(kind="moss", pitch=1.5, over=.75, moss=.6), [2, 2], jetty=.4, foot=.2, doorway=dict(x=0, arch=False, steps=0), lean=.7, sag=.3, **FEN); chimney(k, 2, 5, .9, 4, t + .5, tint=FEN["stone"], pots=1)
    stilts(k, 8, 7.6); [k.box("town_wood", (0, -.35 - i * .34, .74 - i * .22), (1.7, .36, .08), tint=FEN["wood_wall"]) for i in range(4)]; ivy(F[0][0], 6.6, 1.8, 4.2, (.045, .065, .022))
@model("fen_b", 72)
def _(k): F, S, t = house(k, 9.4, 7.4, [(2.7, "rubble"), (2.0, "lap")], dict(kind="thatch", pitch=1.3, along="x", over=.65, dormers=[(0, .5, .3)]), [3, 3], jetty=.3, doorway=dict(x=-1.6), lean=-.6, sag=.35, **FEN); chimney(k, 3.2, 3.7, 1.1, 4, t + .7, tint=FEN["stone"]); ivy(F[0][0], 8.2, 2., 4.2, (.045, .065, .022), 44)
@model("fen_c", 73)
def _(k): F, S, t = house(k, 7, 7.8, [(2.6, "lap"), (2.3, "upright"), (1.9, "upright")], dict(kind="moss", pitch=1.7, over=.6, moss=.65), [2, 2, 1], jetty=.3, doorway=dict(x=1., arch=False), lean=.9, sag=.3, **FEN); chimney(k, -1.8, 5, .85, 6, t + .3, tint=FEN["stone"], pots=1); sign(F[0][0], .9, 2.4, (.10, .13, .04)); gallery(F[1][0], .3, 4, .02, 1., WOOD["black"])
@model("fen_hall", 74)
def _(k):                                                                  # the moss hall: a longhouse with crossed gable beams
    F, S, t = house(k, 11, 19, [(3.2, "log")], dict(kind="moss", pitch=1.5, over=1.1, moss=.7, gable="boards"), [2], doorway=dict(x=0, w=2.0, h=2.7, arch=False, wide=True), sag=.4, **{**FEN, "wood_wall": (.10, .078, .052)}); e = 6.6
    for y in (-1.15, 20.15): [k.beam("town_wood", (s * e, y, 3.2 - 1.1 * 1.5 + .1), (-s * 1.3, y, t + 1.3 * 1.5 + .1), .34, .14, Y, tint=WOOD["dark"]) for s in (-1, 1)]
    for s in (-1, 1): k.beam("town_wood", (s * 2.2, -1.1, -.3), (s * 2.2, -1.1, 3.2 + 3.3 * 1.5 - .6), .32, .32, Y, tint=WOOD["dark"], bevel=.03); k.mark("torch", (s * 2.7, -1.6, 2.2)); k.box("town_flame", (s * 2.6, -1.35, 2.2), (.13, .13, .2), tint=(1, .5, .16)); ivy(F[0][0], 5.5 + s * 4.6, 1.8, 3.2, (.045, .065, .022))

@model("fen_tower", 75)
def _(k):                                                                  # a log watchtower on legs
    w = (.095, .078, .055)
    for x in (-1.7, 1.7):
        for y in (-1.7, 1.7): k.beam("town_wood", (x * 1.25, y * 1.25, -2.4), (x, y, 10.4), .34, .34, X, tint=w, bevel=.03)
    for f in ring_faces(k, -1.95, 1.95, -1.95, 1.95, 0, 6.4): k.beam("town_wood", f.at(-.2, .6), f.at(4.1, 5.8), .2, .16, f.n, tint=w); k.beam("town_wood", f.at(4.1, .6), f.at(-.2, 5.8), .2, .16, f.n, tint=w)
    for f in ring_faces(k, -2.3, 2.3, -2.3, 2.3, 6.2, 1.5): boards(f, w, ()); k.beam("town_wood", f.at(0, 1.5), f.at(4.6, 1.5), .2, .2, f.n, tint=WOOD["black"])
    k.box("town_wood", (0, 0, 6.2), (4.6, 4.6, .16), tint=w)
    for f in ring_faces(k, -3., 3., -3., 3., 9.8, 1): cover(Slope(k, f.at(0, 0), f.u, unit(-f.n * 3 + Z * 3.2), 6, math.hypot(3, 3.2), (3, 3)), "moss", moss=.6)
    k.box("town_flame", (0, -2.5, 7.4), (.2, .2, .3), tint=(1, .5, .16)); k.mark("torch", (0, -2.7, 7.4)); [k.block((x - .3, y - .3, -2), (x + .3, y + .3, 6)) for x in (-2, 2) for y in (-2, 2)]

# ================================================================ Baywatch, the harbour
BAY = dict(stone=(.255, .245, .225), wood=(.40, .38, .33), plaster=(.62, .60, .54), flowers=[RED, (.60, .55, .45)], bars=(.42, .40, .36))
@model("bay_a", 81)
def _(k): F, S, t = house(k, 8.4, 8.2, [(2.9, "rubble"), (2.6, "lap")], dict(kind="shingle", pitch=1.1, dormers=[(1, .5, .3)]), [2, 3], jetty=.2, shutters=NAVY, doorway=dict(x=0), wood_wall=(.155, .245, .285), **BAY); chimney(k, 2.3, 5.8, 1., 5, t + .7, tint=BAY["stone"])
@model("bay_b", 82)
def _(k): F, S, t = house(k, 10.6, 7.8, [(2.9, "lap"), (2.4, "lap")], dict(kind="slate", pitch=1.05, along="x", dormers=[(0, .3, .3), (0, .7, .3)]), [4, 5], jetty=.0, doorway=dict(x=-1.3, arch=False), shutters=(.045, .15, .15), wood_wall=(.48, .46, .40), **BAY); gallery(F[1][0], .3, 10.3, .02, 1.2, (.40, .38, .33)); chimney(k, 4, 3.9, 1., 4, t + .8, "town_brick", (.20, .085, .055))
@model("bay_c", 83)
def _(k): F, S, t = house(k, 7.6, 8.4, [(2.8, "rubble"), (2.5, "lap"), (2.2, "lap")], dict(kind="shingle", pitch=1.25), [2, 3, 2], jetty=.0, doorway=dict(x=-1.4), wood_wall=(.36, .13, .085), **BAY); chimney(k, 2, 5, .9, 6, t + .5, tint=BAY["stone"]); awning(F[0][0], 4.2, 7.3, 2.5, 1.6, NAVY, stripe=(.60, .56, .48)); sign(F[0][0], 3.4, 2.7, NAVY)
@model("bay_loft", 84)
def _(k):                                                                  # net loft over an open boat store
    F, S, t = house(k, 10, 8.8, [(3.4, "upright"), (2.4, "upright")], dict(kind="shingle", pitch=1.0), [0, 3], jetty=.3, doorway=dict(x=0, w=3.2, h=2.9, arch=False, wide=True), wood_wall=(.20, .185, .160), **{**BAY, "flowers": None}); f = F[1][0]
    if T.D == 0:                                                           # drying nets and floats
        for i in range(15): k.beam("town_cloth", f.at(.6 + i * .25, 2.0, .12), f.at(.8 + i * .22, .1 - .5 * math.sin(i / 14 * math.pi), .16), .014, .014, -Y, tint=(.16, .13, .08))
        for j in range(9): k.beam("town_cloth", f.at(.6, 1.9 - j * .22, .13), f.at(4.1, 1.9 - j * .22, .13), .014, .014, -Y, tint=(.16, .13, .08))
    [k.lathe("town_cloth", f.at(5.6 + i * .5, .3, .2), [(0, 0), (.14, .06), (.16, .16), (.10, .28), (0, .3)], 9, (RED, OCHRE, (.6, .56, .48))[i % 3]) for i in range(6)]
@model("bay_light", 85)
def _(k):                                                                  # the lighthouse
    wh, rd = (.66, .64, .58), (.33, .05, .035); n = (28, 14, 8)[T.D]; H = 22.; r = lambda z: 3.3 - 1.35 * z / H; k.lathe("town_ashlar", (0, 0, 0), [(4.4, -3), (4.2, 1.6), (3.5, 1.8)], n, BAY["stone"], scale=4., smooth=False)
    for i in range(6): a, b = 1.6 + i * (H - 1.6) / 6, 1.6 + (i + 1) * (H - 1.6) / 6; k.lathe("town_plaster", (0, 0, 0), [(r(a), a), (r(b), b)], n, wh if i % 2 == 0 else rd, scale=2.6)
    k.lathe("town_stone", (0, 0, H), [(1.95, -.5), (2.7, 0), (2.7, .25), (0, .25)], n, BAY["stone"], smooth=False); k.lathe("town_glass", (0, 0, H + .25), [(1.35, 0), (1.35, 2.3)], 10, (.05, .06, .07), smooth=False); k.lathe("town_flame", (0, 0, H + .7), [(0, 0), (.5, .2), (.55, .8), (.3, 1.3), (0, 1.4)], 10, (1, .62, .25)); k.lathe("town_copper", (0, 0, H + 2.5), [(1.75, 0), (1.5, .3), (.7, 1.3), (.12, 1.9), (.25, 2.2), (0, 2.6)], n, rd)
    if T.D < 2: [k.beam("town_iron", A([math.cos(a) * R, math.sin(a) * R, H + .2]), A([math.cos(a) * R, math.sin(a) * R, H + h]), .07, .07, X, tint=IRON) for R, h, m in ((2.55, 1.3, 16), (1.4, 2.6, 10)) for a in np.arange(m) * 2 * math.pi / m]; k.lathe("town_iron", (0, 0, H + 1.25), [(2.5, 0), (2.6, 0), (2.6, .07), (2.5, .07)], n, IRON)
    f = Face(k, (-3, -4.0, 0), X, -Y, 6, 4); door(f, 3, 1.2, 2.3, WOOD["brown"], BAY["stone"]); k.box("town_ashlar", (0, -3.6, 1.3), (2.6, .8, 3.0), tint=BAY["stone"], scale=4.); [slit(Face(k, (-1, -r(z) - .02, 0), X, -Y, 2, 1), 1, z, 1., True) for z in (6, 11, 16)]; k.block((-2.9, -3.9, -3), (2.9, 2.9, H)); k.mark("lamp", (0, 0, H + 1.4)); k.mark("beacon", (0, 0, H + 1.4))
@model("bay_pier", 86)
def _(k):                                                                  # ten metres of boarded jetty
    [k.box("town_wood", (0, .11 + i * .227, 0), (3.2, .215, .09), tint=(.21, .19, .16), spread=.3, jitter=.012, bevel=.006) for i in range(44 if T.D == 0 else 0)]
    if T.D: k.box("town_wood", (0, 5, 0), (3.2, 10, .09), tint=(.21, .19, .16), grain=0)
    for x in (-1.35, 1.35): k.beam("town_wood", (x, 0, -.18), (x, 10, -.18), .2, .24, X, tint=(.13, .11, .09)); [k.lathe("town_wood", (x * 1.16, y, -4.), [(.17, 0), (.15, 4.9 if y > 6 else 4.5), (0, 4.95 if y > 6 else 4.55)], 9, (.13, .11, .09)) for y in (.8, 5., 9.2)]
    k.block((-1.6, 0, -.3), (1.6, 10, .045))

# ================================================================ Greenvale, the farm village
VAL = dict(stone=(.27, .245, .20), wood=WOOD["brown"], flowers=[RED, (.55, .40, .05), (.35, .12, .40)], pattern="brace")
@model("vale_a", 91)
def _(k): F, S, t = house(k, 8.8, 7, [(2.6, "timber")], dict(kind="thatch", pitch=1.2, along="x", hip=.5, over=.6, dormers=[(0, .3, .22), (0, .7, .22)]), [3], doorway=dict(x=0, arch=False), shutters=GREEN, plaster=(.62, .55, .41), sag=.2, **VAL); chimney(k, 2.9, 3.5, 1., 3, t + .9, tint=VAL["stone"]); ivy(F[0][0], 1.0, 1.7, 2.6)
@model("vale_b", 92)
def _(k): F, S, t = house(k, 8, 7.4, [(2.5, "rubble"), (2.1, "timber")], dict(kind="thatch", pitch=1.3, over=.55), [2, 3], jetty=.25, doorway=dict(x=0), shutters=BLUE, plaster=(.60, .47, .27), sag=.2, **VAL); chimney(k, 2., 5, 1., 4, t + .7, tint=VAL["stone"])
@model("vale_c", 93)
def _(k): F, S, t = house(k, 9.6, 7, [(2.6, "plaster")], dict(kind="thatch", pitch=1.25, along="x", over=.6, dormers=[(0, .5, .24)]), [4], doorway=dict(x=-1.3), shutters=WINE, plaster=(.66, .60, .49), sag=.25, **VAL); chimney(k, -4.2, 3.5, 1.2, 1, t + .8, tint=VAL["stone"]); awning(F[0][0], 6.9, 9.3, 2.35, 1.3, (.55, .48, .34))
@model("vale_barn", 94)
def _(k):
    F, S, t = house(k, 9.4, 13, [(4.0, "upright")], dict(kind="shingle", pitch=1.0, over=.6), [0], sides=[2], doorway=dict(x=0, w=3.4, h=3.3, arch=False, wide=True, lantern=True), wood_wall=(.25, .070, .040), **{**VAL, "wood": (.40, .36, .28), "flowers": None})
    for s in (-1, 1): k.beam("town_wood", F[0][0].at(4.7 - 1.65 * s, .1, .02), F[0][0].at(4.7, 3.2, .02), .18, .06, -Y, tint=(.40, .36, .28))
@model("vale_mill", 95)
def _(k):                                                                  # the windmill
    n = (24, 12, 8)[T.D]; H = 10.5; k.lathe("town_rubble", (0, 0, 0), [(3.9, -3), (3.7, 1.6)], n, VAL["stone"], scale=3., smooth=False); k.lathe("town_plaster", (0, 0, 1.6), [(3.65, 0), (3.05, 4.5), (2.6, H - 1.6)], n, (.64, .58, .46), scale=2.6)
    [k.lathe("town_wood", (0, 0, z), [(r, 0), (r + .10, .02), (r + .10, .2), (r, .22)], n, WOOD["brown"], smooth=False) for z, r in ((1.55, 3.65), (6.1, 3.0), (H - .2, 2.6))]; m = (20, 12, 8)[T.D]
    cols = ROOF["shingle"]; k.lathe("town_shingle", (0, 0, H), [(3.0, 0), (2.7, .7), (1.7, 2.1), (.3, 3.2), (0, 3.4)], n, np.mean(cols, 0), scale=3.4); f = Face(k, (-3, -3.55, 0), X, -Y, 6, 4); door(f, 3, 1.2, 2.2, WOOD["brown"], VAL["stone"])
    for z, r in ((5.0, 3.15), (8.2, 2.74)): g = Face(k, (-1, -r - .12, z), X, -Y, 2, 1.4); window(g, 1, .1, .75, 1.0, WOOD["brown"]); k.box("town_wood", (0, -r + .1, z + .6), (1.0, .4, 1.4), tint=WOOD["brown"], skip="y")
    hub = A([0, -4.1, H + 1.0]); k.lathe("town_wood", hub + Y * 2.6, [(.0, 0), (.24, 0), (.22, 2.9), (0, 3.0)], 10, WOOD["dark"], axis=-Y)
    for q in range(4):                                                     # sails: a stock, a lattice and stretched canvas
        a = math.pi / 2 * q + .42; o = X * math.cos(a) + Z * math.sin(a); s = np.cross(-Y, o); k.beam("town_wood", hub, hub + o * 8.2, .22, .18, -Y, tint=WOOD["dark"])
        for j in range(12 if T.D == 0 else 4): p = hub + o * (1.6 + j * (6.4 / (11 if T.D == 0 else 3))); k.beam("town_wood", p - s * .2, p + s * 1.7 + Y * .25, .06, .05, -Y, tint=WOOD["pale"])
        k.beam("town_wood", hub + o * 1.6 + s * 1.7 + Y * .25, hub + o * 8. + s * 1.7 + Y * .25, .06, .06, -Y, tint=WOOD["pale"]); k.sheet("town_cloth", [[hub + o * (1.7 + 6.2 * i / 8) + s * (.1 + 1.5 * j / 3) + Y * (.10 + .2 * j / 3 + .06 * math.sin(i * 1.3)) for i in range(9)] for j in range(4)], (.60, .53, .40), 1., both=True)
    k.block((-2.7, -2.7, -3), (2.7, 2.7, H))

# ================================================================ Hearthhaven
HAV = dict(stone=(.25, .235, .205), wood=WOOD["dark"], plaster=(.50, .44, .33), pattern="brace", brick=.55)
@model("haven_a", 101)
def _(k): F, S, t = house(k, 6.8, 8.5, [(3.1, "rubble"), (2.8, "timber")], dict(kind="slate", pitch=1.1, over=.5, dormers=[(0, .5, .3)]), [2, 4], jetty=.45, doorway=dict(x=0), **HAV); chimney(k, -1.6, 6, .95, 6, t + .9, tint=HAV["stone"]); sign(F[0][0], 5.6, 2.7, WINE)
@model("haven_b", 102)
def _(k): F, S, t = house(k, 7.6, 7, [(2.9, "rubble"), (2.6, "timber"), (2.2, "timber")], dict(kind="slate", pitch=1.05, over=.5), [2, 4, 3], jetty=.35, doorway=dict(x=0), shutters=(.10, .055, .03), **HAV); chimney(k, 2, 5, .95, 7, t + .7, tint=HAV["stone"])
@model("haven_c", 103)
def _(k): F, S, t = house(k, 7.4, 7.6, [(3.0, "rubble"), (2.7, "timber")], dict(kind="slate", pitch=1.15, along="x", dormers=[(0, .3, .3), (0, .7, .3)]), [2, 4], jetty=.4, doorway=dict(x=0), **HAV); chimney(k, -2.4, 3.8, 1.1, 5, t + .8, tint=HAV["stone"]); awning(F[0][0], 4.8, 7.2, 2.6, 1.5, (.55, .47, .34)); ivy(F[0][0], .9, 1.5, 4.8)
@model("haven_castle", 104)
def _(k):                                                                  # the castle that stands over the square
    st = (.24, .228, .20); curtain(k, -26, 26, 9, st)
    for x in (-26, 26): square_tower(k, x, 1, 7, 15, st)
    n = (28, 14, 8)[T.D]; H = 19; k.lathe("town_ashlar", (-14, 9, 0), [(5.2, -4), (5., 1.5), (4.5, 2.), (4.5, H - .6), (5.1, H), (5.1, H + .9), (4.6, H + .9), (4.6, H + .1), (0, H + .1)], n, st, scale=4., smooth=False); [k.box("town_stone", (-14 + math.cos(a) * 4.85, 9 + math.sin(a) * 4.85, H + 1.4), (.5, 1.05, 1.0), ([math.cos(a), math.sin(a), 0], [-math.sin(a), math.cos(a), 0], Z), bevel=.04, tint=st) for a in np.arange(16) * math.pi / 8]; k.block((-18, 5, -4), (-10, 13, H))
    square_tower(k, 9, 12, 13, 22, st, win=(9., 15.)); square_tower(k, 16.5, 16, 5.4, 27, st, ("clay", 6.5), win=(21.,))
    with k.at((-3, 5, 0)): house(k, 11, 9, [(9, "ashlar"), (3, "timber")], dict(kind="clay", pitch=1.2, along="x", dormers=[(0, .3, .3), (0, .7, .3)]), [3, 6], jetty=.4, sag=0, **HAV)
    flag(k, (9, 12, 24), 5, WINE)

# ================================================================ Yards: the clutter people live among, placed between and behind the houses
def barrel(k, x, y, z=0., h=.95, r=.31, tint=(.14, .088, .05)):
    c = k.vary(tint, .15); k.lathe("town_wood", (x, y, z), [(0, 0), (r * .82, 0), (r * .96, h * .25), (r, h * .5), (r * .96, h * .75), (r * .82, h), (r * .74, h), (r * .72, h - .05), (0, h - .05)], (16, 10, 6)[T.D], c)
    if T.D == 0: [k.lathe("town_iron", (x, y, z), [(r * a + .004, h * b), (r * a + .012, h * b), (r * a + .012, h * b + .05), (r * a + .004, h * b + .05)], 16, IRON, smooth=False) for a, b in ((.90, .10), (.985, .32), (.985, .63), (.90, .85))]

def crate(k, x, y, z=0., s=.7, turn=0., tint=(.21, .155, .10)):
    with k.at((x, y, z), turn):
        k.box("town_wood", (0, 0, s / 2), (s - .04, s - .04, s - .03), tint=A(tint) * .7, scale=1.)
        if T.D < 2: [k.box("town_wood", (a * (s / 2 - .04), b * (s / 2 - .04), s / 2), (.09, .09, s), tint=tint) for a in (-1, 1) for b in (-1, 1)]; [k.box("town_wood", (0, b * (s / 2 - .015), z_), (s, .035, .11), tint=tint, jitter=.004) for b in (-1, 1) for z_ in (.08, s / 2, s - .08)]; [k.box("town_wood", (b * (s / 2 - .015), 0, z_), (.035, s, .11), tint=tint, jitter=.004) for b in (-1, 1) for z_ in (.08, s / 2, s - .08)]

def sacks(k, x, y, n=4, tint=(.30, .235, .145)):
    for i in range(n):
        a = i * 1.3; r = .30 + .04 * math.sin(i); z = 0 if i < 3 else .42; k.lathe("town_cloth", (x + (.36 * math.cos(a * 1.7) if i < 3 else 0), y + (.34 * math.sin(a * 1.7) if i < 3 else 0), z), [(0, 0), (r * .85, .02), (r, .18), (r * .93, .42), (r * .55, .58), (r * .22, .64), (r * .34, .74), (0, .72)], (12, 8, 5)[T.D], k.vary(tint, .12))

def woodpile(k, x0, x1, y, h=1.3, d=.55):
    r = .085 if T.D == 0 else .2
    if T.D == 2: k.box("town_wood", ((x0 + x1) / 2, y, h / 2), (x1 - x0, d, h), tint=(.15, .10, .06)); return
    row = 0
    while r + row * r * 1.74 < h:
        for x in np.arange(x0 + r + (row % 2) * r, x1 - r, 2 * r):
            q = r * k.rng.uniform(.8, 1.02); c = k.vary((.105, .070, .042), .25); o = k.rng.uniform(-.04, .04); k.lathe("town_wood", (x, y + d / 2 + o, r + row * r * 1.74), [(q, 0), (q, d)], 7, c, axis=-Y, smooth=False); k.lathe("town_wood", (x, y - d / 2 + o - .001, r + row * r * 1.74), [(0, 0), (q, .001)][::-1], 7, k.vary((.33, .235, .13), .15), axis=-Y, smooth=False)
        row += 1
    [k.box("town_wood", (x, y, h * .55), (.10, .12, h * 1.15), tint=WOOD["dark"]) for x in (x0 - .05, x1 + .05)]

def shed(k, x0, x1, y0, y1, h=2.3, kind="shingle", tint=(.15, .115, .08)):
    """A lean-to, its high side at y1."""
    for x in (x0, (x0 + x1) / 2, x1): k.beam("town_wood", (x, y0, -.5), (x, y0, h), .16, .16, X, tint=WOOD["dark"]); k.beam("town_wood", (x, y1, -.5), (x, y1, h + .75), .16, .16, X, tint=WOOD["dark"])
    boards(Face(k, (x1, y1, 0), -X, Y, x1 - x0, h + .6), tint, (), True, .5); boards(Face(k, (x0, y1, 0), -Y, -X, y1 - y0, h), tint, (), True, .5); k.beam("town_wood", (x0 - .2, y0, h), (x1 + .2, y0, h), .16, .18, Z, tint=WOOD["dark"])
    run = y1 - y0 + .7; cover(Slope(k, (x0 - .35, y0 - .45, h - .10), X, unit(Y * run + Z * .95), x1 - x0 + .7, math.hypot(run, .95)), kind, moss=.4)

def bed(k, x, y, w, d, seed=0):
    k.box("town_shade", (x, y, .09), (w, d, .3), tint=(.045, .030, .020)); [k.beam("town_wood", (x - w / 2, y + s * d / 2, .14), (x + w / 2, y + s * d / 2, .14), .07, .3, Y, tint=WOOD["grey"]) for s in (-1, 1)]; [k.beam("town_wood", (x + s * w / 2, y - d / 2, .14), (x + s * w / 2, y + d / 2, .14), .07, .3, X, tint=WOOD["grey"]) for s in (-1, 1)]
    if T.D < 2:
        for i in range(int(w * d * (26 if T.D == 0 else 7))):
            p = A([x + k.rng.uniform(-.46, .46) * w, y + k.rng.uniform(-.44, .44) * d, .24]); a = k.rng.uniform(0, 6.28)
            for j in range(3): u = A([math.cos(a + j * 2.1), math.sin(a + j * 2.1), 0]); leaf(k, p + u * .07 + Z * k.rng.uniform(.03, .22), unit(u + Z * .9), np.cross(Z, u), k.rng.uniform(.10, .19) * (1 if T.D == 0 else 1.7), (((.065, .115, .030), (.105, .140, .050), (.050, .090, .045))[(seed + int(p[0] * 2)) % 3]))

def fence(k, a, b, h=1.1, tint=WOOD["grey"]):
    a, b = A(a, float), A(b, float); L = np.linalg.norm(b - a); u = (b - a) / L; n = np.cross(u, Z)
    for i in range(int(L / 1.8) + 1): k.beam("town_wood", a + u * min(L, i * 1.8) - Z * .5, a + u * min(L, i * 1.8) + Z * (h + .1), .12, .12, n, tint=tint)
    for z in (.35, h - .2): k.beam("town_wood", a + Z * z, b + Z * z, .09, .06, n, tint=tint)
    if T.D < 2: [k.box("town_wood", a + u * x + n * .05 + Z * (h / 2 + k.rng.uniform(-.05, .06)), (.12, .03, h), (u, n, Z), tint=tint, spread=.3, jitter=.01) for x in np.arange(.1, L, .19 if T.D == 0 else .5)]

def ladder(k, x, y0, y1, h):
    [k.beam("town_wood", (x + s * .22, y0, 0), (x + s * .22, y1, h), .06, .08, X, tint=WOOD["pale"]) for s in (-1, 1)]; [k.beam("town_wood", (x - .22, y0 + (y1 - y0) * t, h * t), (x + .22, y0 + (y1 - y0) * t, h * t), .045, .045, Z, tint=WOOD["pale"]) for t in np.arange(.06, 1, .3 / h)] if T.D < 2 else None

def washing(k, x0, x1, y, h=2.35):
    [k.beam("town_wood", (x, y, -.4), (x, y, h + .1), .09, .09, X, tint=WOOD["grey"]) for x in (x0, x1)]; k.beam("town_cloth", (x0, y, h), (x1, y, h), .02, .02, Z, tint=(.3, .26, .2)); x = x0 + .3
    while x < x1 - .7:
        w, l = k.rng.uniform(.45, .85), k.rng.uniform(.7, 1.25); c = ((.62, .59, .52), (.17, .22, .30), (.33, .12, .08), (.42, .36, .24))[k.rng.integers(4)]; m = (6, 3, 2)[T.D]; k.sheet("town_cloth", [[(x + w * i / m, y + .05 * math.sin(i * 1.4 + x) * t, h - l * t) for i in range(m + 1)] for t in (1, .5, 0)], c, 1., both=True); x += w + k.rng.uniform(.08, .3)

@model("yard_wood", 201)
def _(k): shed(k, -2.2, 1.6, .2, 1.9); woodpile(k, -2., 1.35, 1.35, 1.5); woodpile(k, 2.1, 3.4, 1.4, .8); barrel(k, 2.3, .4); k.lathe("town_wood", (.6, -.6, 0), [(.34, 0), (.32, .5), (0, .51)], 14, (.13, .09, .055)); k.beam("town_wood", (.6, -.6, .5), (.95, -.75, 1.05), .045, .045, X, tint=WOOD["pale"]); k.box("town_iron", (.61, -.6, .56), (.20, .05, .13), tint=IRON); k.block((-2.3, .1, -.5), (3.5, 2., 2.4))
@model("yard_garden", 202)
def _(k): [bed(k, 0, y, 5.4, 1.1, i) for i, y in enumerate((.8, 2.4))]; fence(k, (-3.2, -.2, 0), (-.8, -.2, 0)); fence(k, (.8, -.2, 0), (3.2, -.2, 0)); fence(k, (-3.2, -.2, 0), (-3.2, 3.4, 0)); fence(k, (3.2, 3.4, 0), (3.2, -.2, 0)); barrel(k, 2.75, .25); [k.block((a, -.3, -.5), (b, -.1, 1.1)) for a, b in ((-3.2, -.8), (.8, 3.2))]; [k.block((x - .1, -.2, -.5), (x + .1, 3.4, 1.1)) for x in (-3.2, 3.2)]
@model("yard_stores", 203)
def _(k): [crate(k, x, y, z, s, t) for x, y, z, s, t in ((-1.2, .8, 0, .8, 8), (-.3, .9, 0, .75, -5), (-.75, .85, .8, .7, 20), (-1.3, 0, 0, .55, 33))]; [barrel(k, x, y, z) for x, y, z in ((.6, .9, 0), (1.3, .8, 0), (.95, .25, 0), (.95, .75, .95))]; sacks(k, 2.2, .6); k.block((-1.7, .3, -.3), (2.6, 1.3, 1.5))
@model("yard_washing", 204)
def _(k): washing(k, -2.8, 2.6, .9); k.lathe("town_wood", (-1., .1, 0), [(0, .08), (.44, .08), (.5, 0), (.56, .5), (.5, .5), (.46, .14), (0, .14)], 16, (.16, .11, .07)); k.lathe("town_water", (-1, .1, .38), [(.49, 0), (0, .01)], 16, (.10, .13, .13)); k.box("town_wood", (.6, .1, .42), (1.4, .36, .07), tint=WOOD["grey"]); [k.box("town_wood", (.6 + s * .55, .1, .2), (.08, .32, .4), tint=WOOD["grey"]) for s in (-1, 1)]; k.lathe("town_wood", (.7, .1, .46), [(0, 0), (.22, 0), (.29, .2), (.27, .2), (0, .12)], 12, (.24, .17, .09))
@model("yard_cartwright", 205)
def _(k):
    shed(k, -2.4, 2.4, .2, 2.4, 2.5, "brownclay"); [k.beam("town_wood", (-2 + .02 * i, 1. + .25 * (i % 4), .3 + .1 * (i // 4)), (1.9, 1. + .25 * (i % 4), .3 + .1 * (i // 4)), .22, .07, Z, tint=(.27, .20, .125), spread=.25) for i in range(12)]; [k.box("town_wood", (x, 1.4, .13), (.2, 1.3, .26), tint=WOOD["dark"]) for x in (-1.3, 1.3)]
    for cx, cy in ((-1.7, -.12), (2.75, .5)):                               # spare wheels leaning up
        c = A([cx, cy, .62]); n = 14 if T.D == 0 else 8; ax = unit(Y - Z * .2); e = np.cross(X, ax); P = lambda a, r: c + X * math.cos(a) * r + e * math.sin(a) * r; [k.beam("town_wood", P(6.2832 * i / n, .58), P(6.2832 * (i + 1) / n, .58), .08, .09, ax, tint=WOOD["brown"]) for i in range(n)]; [k.beam("town_wood", P(6.2832 * i / 7, .08), P(6.2832 * i / 7, .56), .05, .05, ax, tint=WOOD["brown"]) for i in range(7)]
    k.block((-2.5, .1, -.5), (2.5, 2.5, 2.5))
@model("yard_well", 206)
def _(k):
    st = (.23, .22, .19); k.lathe("town_rubble", (0, 0, 0), [(.95, -.8), (.95, .85), (.68, .85), (.68, .1), (0, .1)], 18, st, scale=3., smooth=False); k.lathe("town_stone", (0, 0, .85), [(1.02, 0), (1.02, .13), (.64, .13), (.64, 0)], 18, A(st) * 1.1, smooth=False); k.lathe("town_water", (0, 0, .45), [(.68, 0), (0, .01)], 18, (.03, .045, .05))
    [k.beam("town_wood", (s * .98, 0, -.3), (s * .98, 0, 2.5), .15, .15, X, tint=WOOD["dark"]) for s in (-1, 1)]; k.lathe("town_wood", (-1.1, 0, 1.75), [(0, 0), (.09, 0), (.09, 2.2), (0, 2.2)], 10, WOOD["brown"], axis=X); k.beam("town_cloth", (.1, 0, 1.7), (.1, 0, 1.15), .03, .03, X, tint=(.25, .19, .11)); k.lathe("town_wood", (.1, 0, .82), [(0, 0), (.13, 0), (.17, .32), (.15, .32), (0, .1)], 10, (.17, .12, .075))
    gable_roof(k, 0, -.75, .75, .95, 2.45, .85, "shingle", over=.35, end_over=.15, moss=.5); k.block((-.95, -.95, -.8), (.95, .95, .98))
@model("yard_hay", 207)
def _(k):
    for x, y, r, h in ((-1.1, 1., 1.25, 2.3), (1.2, 1.2, .95, 1.6)): k.lathe("town_thatch", (x, y, 0), [(r * .92, 0), (r * 1.05, h * .3), (r * .9, h * .62), (r * .45, h * .9), (0, h)], (20, 12, 7)[T.D], (.30, .22, .10), scale=2.2)
    ladder(k, 2.5, .2, 1.1, 2.6); k.beam("town_wood", (.1, -.1, 0), (.15, .7, 1.5), .04, .04, X, tint=WOOD["pale"]); crate(k, 2.6, -.2, 0, .6, 12); k.block((-2.2, 0, -.3), (2., 2.1, 1.9))
@model("yard_wall", 208)
def _(k):                                                                  # a garden wall with a gate between two houses
    st = (.22, .205, .175)
    for x0, x1 in ((-2.6, -.6), (.6, 2.6)):
        for f in (Face(k, (x0, 0, 0), X, -Y, x1 - x0, 1.9), Face(k, (x1, .4, 0), -X, Y, x1 - x0, 1.9)): f.fill("town_rubble", st, (), 3., foot=1.5, grime=.3)
        k.box("town_stone", ((x0 + x1) / 2, .2, 1.97), (x1 - x0 + .1, .56, .15), bevel=.03, tint=A(st) * 1.1); k.block((x0, 0, -1.5), (x1, .4, 2.))
    [k.box("town_stone", (s * .68, .2, 1.15), (.32, .5, 2.6), bevel=.04, tint=A(st) * 1.15) for s in (-1, 1)]; boards(Face(k, (-.52, .12, .06), X, -Y, 1.04, 1.8), (.13, .09, .055), (), True, spread=.2); ivy(Face(k, (-2.6, 0, 0), X, -Y, 2, 1.9), .7, 1.5, 1.9); k.block((-.6, 0, -.5), (.6, .4, 1.9))

@model("town_smoke", 210)
def _(k):                                                                  # a chimney's plume: crossed cards, thin at the pot and leaning with the wind
    n = (9, 6, 4)[T.D]
    for i in range((3, 2, 2)[T.D]):
        a = math.pi * i / (3, 2, 2)[T.D]; u = A([math.cos(a), math.sin(a), 0]); P, UV = [], []
        for j in range(n + 1): t = j / n; c = A([2.6 * t ** 1.6, .5 * t * math.sin(t * 4), 7. * t]); w = .22 + 1.15 * t ** .8; P += [c - u * w, c + u * w]; UV += [(i, t), (i + 1., t)]
        F = [[2 * j, 2 * j + 1, 2 * j + 3, 2 * j + 2] for j in range(n)]; UV = A(UV); k.add("town_smoke", A(P), F, [UV[f] for f in F], (.5, .5, .5), True)

def build(name, level):
    T.D = level; seed, fn = LIST[name]; k = Kit(seed); fn(k); return k

def ridge_terrace(k):                                                                  # the observatory's rock terrace with a broad stair
    st = A(DARKSTONE) * 1.25; h = 3.06
    for f in ring_faces(k, -13, 13, 0, 20.5, 0, h): f.fill("town_ashlar", st, (), 4., foot=3, grime=.25); [k.box("town_stone", f.at(x, h + .45, -.22), (.42, .42, .9), (f.u, f.n, Z), bevel=.05, tint=A(st) * 1.1) for x in np.arange(.3, f.L, 2.5) if not (f.n[1] < -.5 and abs(x - 13) < 3.4)]; [k.box("town_stone", f.at((a + b) / 2, h + .95, -.22), (b - a, .5, .16), (f.u, f.n, Z), bevel=.04, tint=A(st) * 1.15) for a, b in (((0, 9.7), (16.3, 26)) if f.n[1] < -.5 else ((0, f.L),))]
    k.poly("town_stone", [(-13, 0, h), (13, 0, h), (13, 20.5, h), (-13, 20.5, h)], A(st) * 1.05, 1.6, Z); stairs(k, -2.6, 2.6, 0, 18, A(st) * 1.2); k.block((-13, .02, -.4), (13, 20.5, h))

model("fen_wall", 76)(lambda k: palisade(k, 12., 4.8, (.095, .078, .055)))
