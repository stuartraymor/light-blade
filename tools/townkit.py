"""Building parts for the Light Blade towns. Metres, Z up, street side facing -Y, origin on the doorstep.

Every surface carries two UV sets: the first is the scanned texture in metres, the second
points into a colour table (T_TownTint), so each stone, tile or board has its own colour
without extra materials. D is the detail level: 0 beside the hero, 1 across a street, 2 far off.
"""
import math
import numpy as np
import bpy

A = np.array
X, Y, Z = A([1., 0, 0]), A([0, 1., 0]), A([0, 0, 1.])
D = 0
unit = lambda v: (lambda a: a / np.linalg.norm(a))(np.asarray(v, float))


def lut(c):
    """Colour (linear, 0 to 1) to its cell in the 512 x 512 colour table."""
    c = np.clip(np.asarray(c, float), 0, 1)
    s = np.where(c <= .0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - .055)
    r, g, b = np.rint(s * 63).astype(int)
    return (r + 64 * (b % 8) + .5) / 512, 1 - (g + 64 * (b // 8) + .5) / 512


def lut_image(path):
    from PIL import Image
    t = np.zeros((512, 512, 3), np.uint8)
    lv = np.rint(np.arange(64) / 63 * 255).astype(np.uint8)
    for b in range(64):
        y, x = 64 * (b // 8), 64 * (b % 8)
        t[y:y + 64, x:x + 64, 0] = lv[None, :]
        t[y:y + 64, x:x + 64, 1] = lv[:, None]
        t[y:y + 64, x:x + 64, 2] = lv[b]
    Image.fromarray(t).save(path)


class Kit:
    def __init__(self, seed=1):
        self.rng = np.random.default_rng(seed)
        self.parts, self.solid, self.marks, self.stack = {}, [], [], []

    # ---- raw surfaces
    def add(self, mat, pts, faces, uvs, tint, smooth=False):
        P = self.parts.setdefault(mat, dict(v=[], f=[], uv=[], c=[], s=[], n=0))
        pts = np.asarray(pts, float).reshape(-1, 3)
        for M, t in reversed(self.stack):
            pts = pts @ M.T + t
        P["v"].append(pts); P["f"] += [[i + P["n"] for i in f] for f in faces]; P["uv"] += [np.asarray(u, float) for u in uvs]
        tint = np.asarray(tint, float)
        P["c"] += [tint] * len(faces) if tint.ndim == 1 else list(tint)
        P["s"] += [smooth] * len(faces); P["n"] += len(pts)

    def at(self, origin, turn=0., scale=1.):
        """with k.at((x, y, z), degrees): everything inside is placed there."""
        kit, a = self, math.radians(turn); c, s = math.cos(a), math.sin(a)
        class Here:
            def __enter__(self): kit.stack.append((A([[c, -s, 0], [s, c, 0], [0, 0, 1.]]) * scale, A(origin, float)))
            def __exit__(self, *_): kit.stack.pop()
        return Here()

    def world(self, p):
        p = np.asarray(p, float)
        for M, t in reversed(self.stack): p = M @ p + t
        return p

    def block(self, lo, hi):
        """A solid volume for walking and the camera: centre, half size, turn in degrees."""
        lo, hi = A(lo, float), A(hi, float); M = np.eye(3)
        for R, _ in self.stack: M = M @ R
        scale = np.linalg.norm(M[:, 0]); self.solid.append((self.world((lo + hi) / 2), (hi - lo) / 2 * scale, math.degrees(math.atan2(M[1, 0], M[0, 0]))))

    def mark(self, kind, p): self.marks.append((kind, self.world(p)))

    def vary(self, tint, spread=.12, hue=.03):
        return np.asarray(tint, float) * self.rng.uniform(1 - spread, 1 + spread) * (1 + self.rng.uniform(-hue, hue, 3))

    def poly(self, mat, pts, tint, scale=2., n=None, spread=0., along=None):
        """A flat face. Texture V runs up the face, or along `along`."""
        p = np.asarray(pts, float); m = np.cross(p[1] - p[0], p[2] - p[0]); m = unit(m)
        if n is not None and m @ np.asarray(n, float) < 0: p = p[::-1]; m = -m
        v = np.asarray(along, float) if along is not None else (Z if abs(m[2]) < .93 else Y)
        v = unit(v - m * (v @ m)); u = np.cross(v, m)
        self.add(mat, p, [list(range(len(p)))], [np.stack([p @ u, p @ v], 1) / scale], self.vary(tint, spread, 0) if spread else tint)

    def box(self, mat, c, size, axes=None, bevel=0., jitter=0., tint=(.3, .3, .3), scale=1., spread=.16, skip="", grain=None):
        """axes: directions of x, y and z. skip: faces to leave out, from 'xXyYzZ' (capital is the positive side)."""
        size = np.asarray(size, float); R = np.eye(3) if axes is None else np.asarray(axes, float)
        if D: bevel = jitter = 0.
        h = size / 2; b = min(bevel, size.min() * .3); col = self.vary(tint, spread)
        sg = A([(i, j, k) for i in (-1, 1) for j in (-1, 1) for k in (-1, 1)], float)
        corner = sg * h
        if jitter: corner = corner + self.rng.uniform(-jitter, jitter, (8, 3))
        grain = int(np.argmax(size)) if grain is None else grain; off = self.rng.random(2) * 5
        pts, faces, uvs = [], [], []
        def face(p, axis):
            o = [q for q in range(3) if q != axis]
            if o[1] != grain and o[0] == grain: o.reverse()
            i = len(pts); pts.extend(p); faces.append(list(range(i, i + len(p)))); uvs.append(np.asarray(p)[:, o] / scale + off)
        def ring(axis, s):
            a, q = [k for k in range(3) if k != axis]; r = []
            for sa, sb in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                e = [0, 0, 0]; e[axis], e[a], e[q] = s, sa, sb; r.append(((e[0] + 1) * 4 + (e[1] + 1) * 2 + (e[2] + 1)) // 2)
            return r if (s > 0) == (axis != 1) else r[::-1]
        for axis in range(3):
            for s in (-1, 1):
                name = "xyz"[axis]; name = name.upper() if s > 0 else name
                if name in skip: continue
                r = ring(axis, s); p = corner[r]
                if b:
                    n = np.zeros(3); n[axis] = s; m = p.mean(0); q = p - (np.sign(p - m) * b * (1 - np.abs(n)))
                    base = p - n * b
                    face(q, axis)
                    for i in range(4):
                        j = (i + 1) % 4; face([base[i], base[j], q[j], q[i]], axis)
                else: face(p, axis)
        if np.linalg.det(R) < 0: faces, uvs = [f[::-1] for f in faces], [u[::-1] for u in uvs]   # a mirrored frame would turn the box inside out
        self.add(mat, np.asarray(pts) @ R + np.asarray(c, float), faces, uvs, col)

    def beam(self, mat, a, b, w, d, facing=(0, -1, 0), **kw):
        """A timber from a to b: w wide across the wall, d deep along `facing`."""
        a, b = np.asarray(a, float), np.asarray(b, float); L = np.linalg.norm(b - a)
        if L < .02: return
        z = (b - a) / L; y = np.asarray(facing, float); y = y - z * (y @ z)
        y = unit(y) if np.linalg.norm(y) > 1e-3 else unit(np.cross(z, X if abs(z[0]) < .9 else Y)); x = np.cross(y, z)
        self.box(mat, (a + b) / 2, (w, d, L), (x, y, z), **kw)

    def lathe(self, mat, c, prof, n=16, tint=(.3, .3, .3), axis=None, scale=1., smooth=True, arc=(0, 1), ribs=None, squash=1.):
        """Turned form. prof: (radius, height) pairs from the bottom up."""
        n = max(5, n // (1, 2, 3)[D]) if n > 6 else n
        pr = np.asarray(prof, float); m = len(pr); full = arc == (0, 1)
        t = 2 * np.pi * (arc[0] + (arc[1] - arc[0]) * np.arange(n + 1) / n)
        P = np.stack([np.cos(t)[:, None] * pr[:, 0], np.sin(t)[:, None] * pr[:, 0] * squash, np.repeat(pr[None, :, 1], n + 1, 0)], 2)
        if axis is not None:
            z = unit(axis); x = unit(np.cross(z, [.31, .2, .93])); P = P @ np.stack([x, np.cross(z, x), z])
        run = np.r_[0, np.cumsum(np.linalg.norm(np.diff(pr, axis=0), axis=1))]; r = max(pr[:, 0].max(), .01)
        F, U, C = [], [], []; tint = np.asarray(tint, float)
        for j in range(n):
            for i in range(m - 1):
                a, b = pr[i, 0] < 1e-4, pr[i + 1, 0] < 1e-4
                q = [(j, i), (j + 1, i), (j + 1, i + 1), (j, i + 1)]
                if a: q.pop(1)
                if b: q.pop(2 if not a else 1)
                F.append([k * m + l for k, l in q]); U.append(A([(t[k] * r / scale, run[l] / scale) for k, l in q])); C.append(tint if ribs is None else ribs(j, i))
        self.add(mat, P.reshape(-1, 3) + np.asarray(c, float), F, U, A(C), smooth)

    def sheet(self, mat, G, tint, scale=1.5, smooth=True, both=False):
        """A surface through a grid of points."""
        G = np.asarray(G, float); r, c = G.shape[:2]; F, U = [], []
        su = np.linalg.norm(G[0, -1] - G[0, 0]) / max(1, c - 1) / scale; sv = np.linalg.norm(G[-1, 0] - G[0, 0]) / max(1, r - 1) / scale
        for a in range(r - 1):
            for b in range(c - 1):
                F.append([a * c + b, a * c + b + 1, (a + 1) * c + b + 1, (a + 1) * c + b]); U.append(A([(b * su, a * sv), ((b + 1) * su, a * sv), ((b + 1) * su, (a + 1) * sv), (b * su, (a + 1) * sv)]))
        self.add(mat, G.reshape(-1, 3), F, U, tint, smooth)
        if both and mat != "town_cloth": self.add(mat, G.reshape(-1, 3), [f[::-1] for f in F], [u[::-1] for u in U], np.asarray(tint) * .8, smooth)

    # ---- finishing
    def bend(self, fn):
        """Old houses are never straight. fn takes and returns N x 3 points."""
        for P in self.parts.values(): P["v"] = [fn(v.copy()) for v in P["v"]]

    def finish(self, name, materials):
        if getattr(self, "post", None): self.bend(self.post)
        slots = sorted(self.parts); v, f, uv, tn, sm, mi, n = [], [], [], [], [], [], 0
        for k, m in enumerate(slots):
            P = self.parts[m]; v += P["v"]; f += [[i + n for i in q] for q in P["f"]]; n += P["n"]; uv += P["uv"]; sm += P["s"]; mi += [k] * len(P["f"])
            tn += [np.tile(lut(c), (len(q), 1)) for c, q in zip(P["c"], P["f"])]
        me = bpy.data.meshes.new(name); me.from_pydata(np.concatenate(v).tolist(), [], f)
        me.uv_layers.new(name="UVMap").data.foreach_set("uv", np.concatenate(uv).ravel()); me.uv_layers.new(name="Tint").data.foreach_set("uv", np.concatenate(tn).ravel())
        me.polygons.foreach_set("use_smooth", sm); me.polygons.foreach_set("material_index", mi)
        for m in slots: me.materials.append(materials[m])
        ob = bpy.data.objects.new(name, me); bpy.context.collection.objects.link(ob); return ob


# ---- colours, as the real average colour of the surface (linear)
WOOD = dict(dark=(.055, .038, .026), brown=(.115, .074, .045), grey=(.17, .15, .125), pale=(.26, .205, .145), red=(.12, .055, .035), black=(.030, .026, .023))
ROOF = dict(
    slate=[(.108, .115, .128), (.084, .089, .098), (.134, .138, .143), (.110, .106, .101), (.070, .074, .083)],
    clay=[(.190, .094, .060), (.155, .076, .050), (.225, .118, .078), (.130, .068, .048), (.180, .108, .076), (.118, .078, .060)],
    brownclay=[(.150, .082, .055), (.120, .066, .046), (.185, .105, .070), (.100, .062, .048), (.160, .096, .072)],
    shingle=[(.165, .140, .112), (.130, .110, .088), (.205, .175, .140), (.105, .086, .068), (.150, .118, .090)],
    moss=[(.100, .098, .062), (.075, .080, .046), (.125, .112, .080), (.064, .066, .044), (.110, .090, .066)],
    blue=[(.085, .135, .170), (.070, .110, .145), (.110, .155, .185), (.060, .092, .125)])
SNOW = (.66, .70, .76)
IRON = (.030, .029, .030)


# ---- walls
def grid(xs, holes, lo, hi):
    """Split a wall into rectangles around its openings."""
    cx = sorted({lo[0], hi[0], *[h[0] for h in holes], *[h[1] for h in holes]}); cz = sorted({lo[1], hi[1], *[h[2] for h in holes], *[h[3] for h in holes]})
    for a, b in zip(cx, cx[1:]):
        run = None
        for c, d in zip(cz, cz[1:]):
            m = ((a + b) / 2, (c + d) / 2); open_ = any(h[0] < m[0] < h[1] and h[2] < m[1] < h[3] for h in holes) or b - a < 1e-5
            if open_:
                if run: yield a, b, *run
                run = None
            else: run = (run[0], d) if run else (c, d)
        if run: yield a, b, *run


class Face:
    """One side of a storey: origin at its lower left seen from outside, u along it, n out of it."""
    def __init__(self, k, o, u, n, L, H): self.k, self.o, self.u, self.n, self.L, self.H = k, A(o, float), unit(u), unit(n), L, H
    def at(self, x, z, out=0.): return self.o + self.u * x + Z * z + self.n * out
    def fill(self, mat, tint, holes=(), scale=2., deep=.20, foot=0., z0=0., z1=None, grime=.0):
        k = self.k; z1 = self.H if z1 is None else z1
        for a, b, c, d in grid(None, holes, (0, z0 - foot), (self.L, z1)):
            cuts = [c, d]
            if grime and D < 2: cuts = sorted({c, d, *[q for q in (z0 + .55, z1 - .35) if c < q < d]})
            for e, f in zip(cuts, cuts[1:]):
                m = (e + f) / 2; g = 1 - grime * (1. if m < z0 + .5 else .55 if m > z1 - .36 else 0.)
                k.poly(mat, [self.at(a, e), self.at(b, e), self.at(b, f), self.at(a, f)], A(tint) * g, scale, self.n)
        if D < 2:
            for a, b, c, d in holes:                                     # the depth of the wall at each opening
                for p, q, m in (((a, c), (a, d), self.u), ((b, c), (b, d), -self.u), ((a, c), (b, c), Z), ((a, d), (b, d), -Z)):
                    k.poly(mat, [self.at(*p), self.at(*q), self.at(*q, -deep), self.at(*p, -deep)], A(tint) * .7, scale, m)


def quoins(f, tint, x_both=True, h=(.26, .40), z1=None):
    """Dressed corner stones, long and short by turns."""
    if D == 2: return
    k = f.k; z1 = f.H if z1 is None else z1
    for side in (0, 1):
        z, i = -.05, 0
        while z < z1 - .05:
            q = min(k.rng.uniform(*h), z1 - z); w = (.52, .30)[i % 2] if D == 0 else .4
            x = w / 2 - .035 if side == 0 else f.L - w / 2 + .035
            k.box("town_stone", f.at(x, z + q / 2, .0), (w, .07, q - .018), (f.u, f.n, Z), bevel=.018, jitter=.008, tint=tint, skip="y"); z += q; i += 1


def lattice(k, c, u, n, w, h, kind="lead"):
    """Glazing bars across a pane."""
    if D: return
    if kind == "lead":
        g = .185
        for s in (-1, 1):
            for i in range(-int((w + h) / g) - 1, int((w + h) / g) + 2):
                t = [(x, s * x + i * g) for x in (-w / 2, w / 2) if abs(s * x + i * g) <= h / 2] + [(s * (z - i * g), z) for z in (-h / 2, h / 2) if abs(z - i * g) < w / 2]
                if len(t) >= 2: k.beam("town_iron", c + u * t[0][0] + Z * t[0][1], c + u * t[1][0] + Z * t[1][1], .013, .012, n, tint=IRON, skip="yzZ", spread=0)
    else:
        for i in range(1, 3): k.beam("town_wood", c + u * (w * (i / 3 - .5)) - Z * h / 2, c + u * (w * (i / 3 - .5)) + Z * h / 2, .028, .03, n, tint=kind, skip="yzZ", spread=0)
        for i in range(1, 4): k.beam("town_wood", c - u * w / 2 + Z * h * (i / 4 - .5), c + u * w / 2 + Z * h * (i / 4 - .5), .028, .03, n, tint=kind, skip="yzZ", spread=0)


def window(f, x, z, w, h, wood=WOOD["dark"], stone=None, shutters=None, box=None, bars="lead", arch=False):
    """A real recess with glass at the back. Centre x, sill z. Returns the hole to leave in the wall."""
    k, u, n = f.k, f.u, f.n; c = f.at(x, z + h / 2, -.13)
    q = np.round(np.asarray(c, float) * 4); lit = math.sin(q[0] * 12.99 + q[1] * 78.23 + q[2] * 37.72) * 43758.5 % 1 < .24   # who is still up at night
    k.poly("town_glass" if lit else "town_pane", [c - u * w / 2 - Z * h / 2, c + u * w / 2 - Z * h / 2, c + u * w / 2 + Z * h / 2, c - u * w / 2 + Z * h / 2], (.035, .045, .055), 1., n)
    k.mark("window", f.at(x, z + h / 2, .4))
    if D < 2:
        for s in (-1, 1):
            k.box("town_wood", f.at(x + s * (w / 2 - .03), z + h / 2, -.085), (.075, .10, h), (u, n, Z), tint=wood, skip="yzZ"); k.box("town_wood", f.at(x, z + h / 2 + s * (h / 2 - .03), -.085), (w, .10, .075), (u, n, Z), tint=wood, skip="yxX")
        if w > .62: k.box("town_wood", f.at(x, z + h / 2, -.09), (.06, .08, h), (u, n, Z), tint=wood, skip="yzZ")
        lattice(k, c + n * .012, u, n, w - .08, h - .08, bars)
    if stone is not None and D < 2:
        for s in (-1, 1):
            m = 4 if D == 0 else 1
            for i in range(m): k.box("town_stone", f.at(x + s * (w / 2 + (.12 if i % 2 else .09)), z + h * (i + .5) / m, .01), (.24 if i % 2 else .18, .09, h / m - .012), (u, n, Z), bevel=.015, jitter=.006, tint=stone, skip="y")
        k.box("town_stone", f.at(x, z - .07, .05), (w + .42, .20, .14), (u, n, Z), bevel=.02, tint=A(stone) * 1.1, skip="y")
        if arch:
            m = 7 if D == 0 else 1
            for i in range(m):
                a = math.pi * (.16 + .68 * (i + .5) / m) if m > 1 else math.pi / 2; r = u * math.cos(a) + Z * math.sin(a); R = w * .62
                k.box("town_stone", f.at(x, z + h - R * .42, .015) + r * (R + .1), (.24, R * .68 * math.pi / m - .012 if m > 1 else w + .4, .10), (r, np.cross(n, r), n), bevel=.015, tint=stone, skip="z")
        else: k.box("town_stone", f.at(x, z + h + .11, .015), (w + .44, .10, .22), (u, n, Z), bevel=.018, tint=stone, skip="y")
    elif D < 2:
        k.box("town_wood", f.at(x, z - .05, .05), (w + .24, .22, .08), (u, n, Z), tint=wood, skip="y"); k.box("town_wood", f.at(x, z + h + .05, .03), (w + .2, .14, .10), (u, n, Z), tint=wood, skip="y")
    if shutters is not None:
        for s in (-1, 1):
            sw = w / 2 + .02; cx = x + s * (w / 2 + sw / 2 + .06); lean = k.rng.uniform(0, .12) if D == 0 else 0
            ax = unit(u - n * s * lean * 0 + n * .0); m = 3 if D == 0 else 1
            for i in range(m): k.box("town_wood", f.at(cx + (i - (m - 1) / 2) * sw / m, z + h / 2, .055), (sw / m - .008 * (m > 1), .035, h + .04), (ax, n, Z), tint=shutters, spread=.14, skip="y")
            if D == 0:
                for e in (.18, .82): k.box("town_wood", f.at(cx, z + h * e, .08), (sw - .03, .025, .075), (ax, n, Z), tint=A(shutters) * .8, skip="y"); k.box("town_iron", f.at(cx - s * sw * .2, z + h * e, .096), (sw * .55, .008, .028), (ax, n, Z), tint=IRON, skip="y")
    if box is not None and D < 2:
        k.box("town_wood", f.at(x, z - .13, .24), (w + .1, .22, .20), (u, n, Z), tint=WOOD["brown"], skip="yz"); blooms(k, f.at(x, z - .02, .25), u, n, w, box)
    return (x - w / 2, x + w / 2, z, z + h)


def blooms(k, c, u, n, w, colour, m=26):
    """Leaves and flowers spilling from a box."""
    if D: m = 7
    for i in range(m):
        p = c + u * k.rng.uniform(-w / 2, w / 2) + n * k.rng.uniform(-.06, .14) + Z * k.rng.uniform(-.10, .16); s = k.rng.uniform(.10, .19) * (1.9 if D else 1)
        a = unit(k.rng.normal(0, 1, 3) + n * 1.2 + Z * .6); b = unit(np.cross(a, Z + .1)); leaf(k, p, a, b, s, (.055, .115, .030))
        if i % 2 == 0: q = p + a * .05; k.poly("town_cloth", [q - b * .032, q - np.cross(a, b) * .032, q + b * .032, q + np.cross(a, b) * .032], A(colour) * k.rng.uniform(.7, 1.2), 1., a)


def leaf(k, p, n, u, s, tint):
    v = np.cross(n, u); q = [p - u * s - v * s, p + u * s - v * s, p + u * s + v * s, p - u * s + v * s]
    k.add("town_leaf", q, [[0, 1, 2, 3]], [A([(0, 0), (1, 0), (1, 1), (0, 1)])], k.vary(tint, .35, .1))


def ivy(f, x, w, h, tint=(.050, .095, .026), dense=34):
    """Climbing leaves, thick at the foot and thinning upward."""
    k = f.k; m = int(dense * w * h / (1, 3.2, 8)[D]); s = (.13, .24, .40)[D]
    for i in range(m):
        t = k.rng.random() ** 1.5; q = x + k.rng.normal(0, .30) * w * (1.25 - t) + math.sin(t * 5 + x) * w * .16
        if not .1 < q < f.L - .1: continue
        n = unit(f.n + k.rng.normal(0, .38, 3)); leaf(k, f.at(q, t * h + .06, k.rng.uniform(.04, .13)), n, unit(np.cross(n, k.rng.normal(0, 1, 3))), s * k.rng.uniform(.7, 1.3), A(tint) * (.7 + .6 * t))


def door(f, x, w, h, wood=WOOD["brown"], stone=(.24, .22, .19), arch=True, steps=1, lantern=True, wide=False, wall=None):
    """A plank door in a stone or timber surround, a step up and a lantern beside it."""
    k, u, n = f.k, f.u, f.n; spring = h - w / 2 if arch else h; m = (8 if wide else 6) if D == 0 else 1
    k.poly("town_shade", [f.at(x - w / 2, 0, -.14), f.at(x + w / 2, 0, -.14), f.at(x + w / 2, h, -.14), f.at(x - w / 2, h, -.14)], (.02, .017, .015), 1., n)
    for i in range(m):
        q = -w / 2 + (i + .5) * w / m; top = spring + math.sqrt(max(0, (w / 2) ** 2 - q * q)) * arch
        k.box("town_wood", f.at(x + q, top / 2, -.10), (w / m - .010 * (m > 1), .06, top), (u, n, Z), bevel=.006, tint=wood, skip="yz")
    if D < 2:
        if stone is not None:
            for s in (-1, 1):
                z, i = 0, 0
                while z < spring - .03:
                    q = min(k.rng.uniform(.28, .42), spring - z) if D == 0 else spring; ww = .30 if i % 2 else .22
                    k.box("town_stone", f.at(x + s * (w / 2 + ww / 2 - .01), z + q / 2, -.02), (ww, .26, q - .014), (u, n, Z), bevel=.022, jitter=.008, tint=stone, skip="y"); z += q; i += 1
            if arch:
                m = 9 if D == 0 else 5
                for i in range(m):
                    a = math.pi * (i + .5) / m; r = u * math.cos(a) + Z * math.sin(a)
                    k.box("town_stone", f.at(x, spring, -.01) + r * (w / 2 + .13), (.28 if i != m // 2 else .36, (w / 2 + .14) * math.pi / m - .010, .28), (r, np.cross(n, r), n), bevel=.022, jitter=.006, tint=A(stone) * 1.08, skip="z")
                k.poly("town_shade", [f.at(x - w / 2, spring, .002), f.at(x + w / 2, spring, .002), f.at(x + w / 2, spring, .001), f.at(x - w / 2, spring, .001)], (.02, .02, .02), 1.)
            else: k.box("town_stone", f.at(x, h + .14, .0), (w + .6, .24, .28), (u, n, Z), bevel=.02, tint=stone, skip="y")
        else:
            for s in (-1, 1): k.box("town_wood", f.at(x + s * (w / 2 + .08), h / 2, .0), (.17, .24, h), (u, n, Z), bevel=.012, tint=wood, skip="y")
            k.box("town_wood", f.at(x, h + .09, .02), (w + .5, .26, .19), (u, n, Z), bevel=.012, tint=wood, skip="y")
    f.k.mark("door", f.at(x, 0, .8 if f.at(x, 0)[2] < .4 else 1.9))
    if arch and wall:
        for s in (-1, 1):
            t = [math.pi / 2 * i / 5 for i in range(6)]; k.poly(wall[0], [f.at(x + s * w / 2, h)] + [f.at(x + s * w / 2 * math.cos(a), spring + w / 2 * math.sin(a)) for a in t], wall[1], wall[2], n)
    if D == 0:
        for z in (.34, spring * .86): k.box("town_iron", f.at(x - w * .06, z, -.062), (w * .84, .014, .06), (u, n, Z), tint=IRON, skip="y")
        k.lathe("town_iron", f.at(x + w * .32, spring * .52, -.05), [(0, 0), (.045, .01), (.05, .03), (.02, .05), (0, .05)], 8, IRON, axis=n)
    for i in range(steps): k.box("town_stone", f.at(x, -.02 - i * .17 + .02, .20 + .15 * i), (w + .55 + i * .35, .75 + i * .3, .17), (u, n, Z), bevel=.025, jitter=.012, tint=A(stone if stone is not None else (.22, .21, .19)) * .9, scale=1.4)
    if lantern: wall_lamp(f, x + w / 2 + .48, min(h + .02, 2.35))


def wall_lamp(f, x, z):
    k, u, n = f.k, f.u, f.n; c = f.at(x, z, .34); k.mark("lamp", f.at(x, z, .42))
    if D == 2: return
    k.box("town_iron", f.at(x, z + .20, .17), (.03, .36, .03), (u, n, Z), tint=IRON); k.box("town_flame", c, (.10, .10, .16), (u, n, Z), tint=(1, .55, .2), spread=0)
    if D == 0:
        for a in (-1, 1):
            for b in (-1, 1): k.box("town_iron", c + u * a * .075 + n * b * .075, (.014, .014, .24), (u, n, Z), tint=IRON)
        k.box("town_iron", c - Z * .125, (.19, .19, .03), (u, n, Z), tint=IRON); k.lathe("town_iron", c + Z * .11, [(.135, 0), (.05, .08), (.012, .10), (0, .14)], 4, IRON, smooth=False)


def infill(f, kind, tint, holes, bays, wood=WOOD["dark"], pattern="brace", brick=.0, foot=0.):
    """Timber framing with plaster or brick between the posts. `pattern` sets the town's own carpentry."""
    k, L, H = f.k, f.L, f.H; step = L / bays; mid = H * .36
    if brick and kind != "town_brick":                                    # some lower panels are brick
        cells = [i for i in range(bays) if k.rng.random() < brick]
        f.fill(kind, tint, holes, 2.6, .16, foot, grime=.28)
        for i in cells: Face(k, f.at(i * step, 0, .012), f.u, f.n, step, mid).fill("town_brick", (.225, .098, .062), [(h[0] - i * step, h[1] - i * step, h[2], h[3]) for h in holes if h[1] > i * step and h[0] < (i + 1) * step and h[2] < mid], 1.4, .02)
    else: f.fill(kind, tint, holes, 2.6 if kind != "town_brick" else 1.4, .16, foot, grime=.28)
    if D == 2:
        for i in range(bays + 1): k.beam("town_wood", f.at(i * step, 0, .02), f.at(i * step, H, .02), .2, .05, f.n, tint=wood, skip="yzZ")
        for z in (.1, H - .1): k.beam("town_wood", f.at(0, z, .02), f.at(L, z, .02), .2, .05, f.n, tint=wood, skip="yzZ")
        return
    T = lambda a, b, w, d=.10, o=.03: k.beam("town_wood", f.at(*a, o), f.at(*b, o), w, d, f.n, bevel=.010, jitter=.007, tint=wood, spread=.22, skip="y")
    T((-.06, .11), (L + .06, .11), .23, .14, .05); T((-.06, H - .11), (L + .06, H - .11), .22, .13, .05)
    clear = lambda a, b, z: not any(h[0] - .02 < b and h[1] + .02 > a and h[2] < z < h[3] for h in holes)
    for i in range(bays + 1): T((i * step, .2), (i * step, H - .2), .23 if i in (0, bays) else .165, .12)
    for i in range(bays):
        a, b = i * step + .08, (i + 1) * step - .08; full = not any(h[1] > a and h[0] < b for h in holes)
        if clear(a, b, mid): T((a, mid), (b, mid), .14)
        if pattern == "close":
            if full: [T((a + (b - a) * t, .2), (a + (b - a) * t, H - .2), .13) for t in (1 / 3, 2 / 3)]
        elif pattern == "cross":
            low = all(h[2] > mid - .02 for h in holes if h[1] > a and h[0] < b)
            if low: T((a, .22), (b, mid - .06), .115, .09); T((b, .22), (a, mid - .06), .115, .085)
            if full and i in (0, bays - 1): T((a, mid + .06), (b, H - .24), .13) if i == 0 else T((b, mid + .06), (a, H - .24), .13)
        elif pattern == "herring":
            if full:
                m = 4
                for j in range(m):
                    z0 = .3 + j * (H - .8) / m; s = (a, b) if i % 2 else (b, a); T((s[0], z0), (s[1], z0 + (b - a) * .62), .10, .085)
        else:
            if full and i in (0, bays - 1): T((a, .22) if i == 0 else (b, .22), (b, H - .24) if i == 0 else (a, H - .24), .15)
            elif full and k.rng.random() < .6: s = k.rng.random() < .5; T((a, mid if s else H - .24), (b, H - .24 if s else mid), .13, .09)


def boards(f, tint, holes, upright=True, foot=0., spread=.24, wide=(.17, .27), z0=0., top=None):
    """Sawn boards, each its own colour. top: a function of x giving the height under a sloping roof."""
    k = f.k; top = top or (lambda x: f.H)
    if D:
        if top(0) == top(f.L / 2): f.fill("town_wood", tint, holes, 1., .1, foot, z0)
        else: k.poly("town_wood", [f.at(0, z0), f.at(f.L, z0), f.at(f.L, max(z0 + .01, top(f.L))), f.at(f.L / 2, top(f.L / 2)), f.at(0, max(z0 + .01, top(0)))], tint, 1., f.n)
        return
    f_ = lambda a, b, c, d: k.box("town_wood", f.at((a + b) / 2, (c + d) / 2, k.rng.uniform(-.012, .012)), (b - a - .009, .05, d - c - (.0 if upright else -.03)), (f.u, f.n, Z) if upright else (f.u, unit(f.n + Z * .16), unit(Z - f.n * .16)), tint=tint, spread=spread, skip="y" + ("zZ" if upright else "xXZ"), scale=1.1)
    if upright:
        x = 0
        while x < f.L - .01:
            w = min(k.rng.uniform(*wide), f.L - x); w = f.L - x if f.L - x - w < .08 else w; zs = [(z0 - foot, top(x + w / 2))]
            for h in holes:
                if h[1] > x + .03 and h[0] < x + w - .03: zs = [s for a, b in zs for s in ((a, min(b, h[2])), (max(a, h[3]), b)) if s[1] - s[0] > .03]
            for a, b in zs:
                if b - a > .03: f_(x, x + w, a, b)
            x += w
        f.fill("town_shade", (.03, .025, .02), holes, 1., .1, foot, z0) if top(0) == top(f.L / 2) else None
    else:
        z = z0 - foot
        while z < f.H - .01:
            q = min(k.rng.uniform(.15, .21), f.H - z); xs = [(0, f.L)]
            for h in holes:
                if h[3] > z + .02 and h[2] < z + q - .02: xs = [s for a, b in xs for s in ((a, min(b, h[0])), (max(a, h[1]), b)) if s[1] - s[0] > .03]
            for a, b in xs:
                j = [a] + ([(a + b) / 2 + k.rng.uniform(-1, 1)] if b - a > 4 else []) + [b]
                for c, d in zip(j, j[1:]): f_(c, d, z, z + q)
            z += q
        f.fill("town_shade", (.03, .025, .02), holes, 1., .1, foot, z0)


def logs(f, tint, holes, r=.15, foot=0.):
    """Round logs laid up, with their ends crossing at the corners."""
    k = f.k; m = int(round((f.H + foot) / (2 * r * .93))); q = (f.H + foot) / m
    if D == 2: f.fill("town_wood", A(tint) * .85, holes, 1., .1, foot); return
    f.fill("town_shade", A(tint) * .35, holes, 1., .12, foot)
    for i in range(m):
        z = -foot + q * (i + .5); xs = [(-.28, f.L + .28)]
        for h in holes:
            if h[3] > z and h[2] < z: xs = [s for a, b in xs for s in ((a, min(b, h[0])), (max(a, h[1]), b)) if s[1] - s[0] > .05]
        for a, b in xs: k.lathe("town_wood", f.at(a, z, .02), [(0, -.01), (r * 1.02, 0), (r * k.rng.uniform(.95, 1.05), b - a), (0, b - a + .01)], 9 if D == 0 else 10, k.vary(tint, .2), axis=f.u)


# ---- roofs
class Slope:
    """One roof plane: eave corner p, along the eave r, up the slope s, with lengths L and S. in_ narrows it upward at each end (hips)."""
    def __init__(self, k, p, r, s, L, S, cut=(0., 0.)): self.k, self.p, self.r, self.s, self.L, self.S, self.cut = k, A(p, float), unit(r), unit(s), L, S, cut; n = np.cross(self.r, self.s); self.n = n if n[2] > 0 else -n
    def at(self, a, b, out=0.): return self.p + self.r * a + self.s * b + self.n * out
    def ends(self, b): return self.cut[0] * b / self.S, self.L - self.cut[1] * b / self.S


def cover(sl, kind, holes=(), moss=0.):
    """Slates, clay tiles or shingles laid one by one; a single scanned sheet from further off."""
    k = sl.k; cols = ROOF[kind]; wood = kind in ("shingle", "moss"); mean = np.mean(cols, 0) * .80  # the laid tiles shade each other
    a0, b0 = sl.ends(0); a1, b1 = sl.ends(sl.S)
    if D:
        k.poly("town_shingle", [sl.at(a0, 0, .06), sl.at(b0, 0, .06), sl.at(b1, sl.S, .06), sl.at(a1, sl.S, .06)], mean, 3.4, sl.n, along=sl.s)
        k.poly("town_shade", [sl.at(a0, 0, .06), sl.at(b0, 0, .06), sl.at(b0, 0, -.06), sl.at(a0, 0, -.06)], mean * .5, 1.); return
    k.poly("town_shade", [sl.at(a0, 0, .01), sl.at(b0, 0, .01), sl.at(b1, sl.S, .01), sl.at(a1, sl.S, .01)], mean * .3, 1., sl.n)
    k.poly("town_shade", [sl.at(a0, 0, -.05), sl.at(b0, 0, -.05), sl.at(b1, sl.S, -.05), sl.at(a1, sl.S, -.05)], A(WOOD["dark"]), 1., -sl.n)
    gap, w = (.27, (.20, .40)) if kind in ("slate", "blue") else (.30, (.14, .30)) if wood else (.235, (.19, .23))
    rows = int(math.ceil(sl.S / gap)); mat = "town_wood" if wood else "town_slate"
    P, F, U, C = [], [], [], []
    for r in range(rows):
        lo, hi = sl.ends(r * gap); x = lo - k.rng.uniform(0, .2); g = r * gap
        while x < hi:
            ww = k.rng.uniform(*w); a, b = max(lo, x), min(hi, x + ww); x += ww
            if b - a < .05 or (holes and any(h[0] < (a + b) / 2 < h[1] and h[2] < g + .1 < h[3] for h in holes)): continue
            y0 = g - .04 + k.rng.uniform(-.022, .022) * (1.4 if wood else 1); y1 = min(g + gap + .05, sl.S + .02); t = .030 if not wood else .026
            o = .052 + k.rng.uniform(0, .014); tw = k.rng.uniform(-.008, .008); a += .005; b -= .005
            q = [sl.at(a, y0, o + t + tw), sl.at(b, y0, o + t - tw), sl.at(b, y1, .03), sl.at(a, y1, .03), sl.at(a, y0, o + tw - .02), sl.at(b, y0, o - tw - .02)]
            i = len(P); P += q; F += [[i, i + 1, i + 2, i + 3], [i + 4, i + 5, i + 1, i], [i + 4, i, i + 3], [i + 1, i + 5, i + 2]]; of = k.rng.random(2) * 4
            uv = lambda *z: A([((a if e in (0, 3, 4) else b), (y0 if e in (0, 1) else y1 if e in (2, 3) else y0 - .05)) for e in z]) / .9 + of
            U += [uv(0, 1, 2, 3), uv(4, 5, 1, 0), uv(4, 0, 3), uv(1, 5, 2)]
            c = A(cols[k.rng.integers(len(cols))]) * k.rng.uniform(.78, 1.22)
            if moss and k.rng.random() < moss * (1.3 - g / sl.S): c = c * .55 + A((.050, .066, .022)) * k.rng.uniform(.6, 1.1)
            C += [c, c * .55, c * .6, c * .6]
    f = np.cross(P[1] - P[0], P[2] - P[0]) @ sl.n < 0
    if f: F = [q[::-1] for q in F]; U = [q[::-1] for q in U]
    k.add(mat, P, F, U, A(C))


def thatch(sl, tint=(.175, .132, .072), thick=.34):
    """A deep, soft reed roof with a combed edge."""
    k = sl.k; m, q = ((26, 13), (10, 5), (2, 2))[D]; G = []
    for j in range(q):
        t = j / (q - 1); lo, hi = sl.ends(t * sl.S)
        G.append([sl.at(lo + (hi - lo) * i / (m - 1), t * sl.S, thick * (1 - .10 * t) + (.03 * math.sin(i * 1.7 + j * .9) + k.rng.uniform(-.016, .016)) * (D == 0)) for i in range(m)])
    e = [[sl.at(sl.ends(0)[0] + (sl.ends(0)[1] - sl.ends(0)[0]) * i / (m - 1), d, o) for i in range(m)] for d, o in ((.10, -.02), (-.02, .06), (-.05, thick * .62))]
    k.sheet("town_thatch", [*e, *G] if np.cross(sl.r, sl.s) @ sl.n > 0 else [r[::-1] for r in [*e, *G]], tint, 3.2)
    if D < 2 and sl.cut[0] == 0:                                           # verge
        for a in (0, 1):
            x = sl.ends(0)[a]; x1 = sl.ends(sl.S)[a]; k.poly("town_thatch", [sl.at(x, 0, -.02), sl.at(x1, sl.S, -.02), sl.at(x1, sl.S, thick * .9), sl.at(x, 0, thick * .8)], A(tint) * .7, 3.2, sl.r * (-1, 1)[a])
    if D == 0:                                                             # ragged reed ends
        for i in range(int(sl.L * 11)):
            x = k.rng.uniform(0, sl.L); p = sl.at(x, -.03, k.rng.uniform(.03, thick * .7)); d = k.rng.uniform(.05, .13); k.poly("town_thatch", [p - sl.r * .012, p + sl.r * .012, p - sl.s * d - Z * .02], A(tint) * k.rng.uniform(.6, 1.3), 3.2)


def snow(sl, depth=.05, cover_=.8, seed=0., lift=.055):
    """Thin lying snow that has slid and thawed in streaks, so the slates show through, heavier toward the eave."""
    k = sl.k; st = (.27, .42, 1.1)[D]; m, q = max(2, int(sl.L / st)), max(2, int(sl.S / st)); ph = k.rng.random(8) * 9 + seed
    def h(a, b):
        v = .5 + .22 * math.sin(a * .8 + ph[0] + math.sin(b * .9 + ph[1])) + .17 * math.sin(b * 1.3 + ph[2] + a * .5)
        v += .17 * math.sin(a * 3.3 + ph[3] + .8 * math.sin(b * .8 + ph[5])) + .13 * math.sin(a * 6.1 + ph[4] + math.sin(b * 1.7 + ph[6])) + .07 * math.sin(b * 5.3 + ph[7] + a)
        return (v - (1 - cover_) * 1.05) * 1.7 * min(1., (sl.S - b) / .9 + .25)
    H = A([[h(sl.ends(j * sl.S / q)[0] + (sl.ends(j * sl.S / q)[1] - sl.ends(j * sl.S / q)[0]) * i / m, j * sl.S / q) for i in range(m + 1)] for j in range(q + 1)])
    P = [[sl.at(sl.ends(j * sl.S / q)[0] + (sl.ends(j * sl.S / q)[1] - sl.ends(j * sl.S / q)[0]) * i / m, j * sl.S / q - (.10 if j == 0 else 0), lift + depth * float(np.clip(H[j, i], -.8, 1)) if D == 0 else .055 + .30 * float(np.clip(H[j, i], -.5, .06))) for i in range(m + 1)] for j in range(q + 1)]
    c = m + 1; F = [[j * c + i, j * c + i + 1, (j + 1) * c + i + 1, (j + 1) * c + i] for j in range(q) for i in range(m) if H[j:j + 2, i:i + 2].max() > .02]
    if np.cross(sl.r, sl.s) @ sl.n < 0: F = [f[::-1] for f in F]
    p = A(P).reshape(-1, 3); k.add("town_snow", p, F, [np.stack([p[f] @ sl.r, p[f] @ sl.s], 1) / 2. for f in F], SNOW, True)
    if D == 0:                                                             # icicles and the lip over the eave
        lo, hi = sl.ends(0); x = lo
        while x < hi:
            if h(x, .1) > .05:
                L = k.rng.uniform(.08, .42); k.lathe("town_ice", sl.at(x, -.05, .02), [(.022, 0), (.014, -L * .5), (0, -L)][::-1], 5, (.55, .68, .76))
            x += k.rng.uniform(.12, .6)


def gable_roof(k, cx, y0, y1, half, eave, pitch, kind, over=.42, along="y", hip=0., verge=WOOD["dark"], holes=((), ()), snowy=0., moss=0., ridge=True, end_over=None):
    """Two slopes over a rectangle, ridge along `along`. (cx, y0..y1) is measured across/along the ridge."""
    end = over if end_over is None else end_over; R = X if along == "y" else Y; L = Y if along == "y" else X
    e = half + over; ez = eave - over * pitch; S = e * math.sqrt(1 + pitch * pitch); top = eave + half * pitch; out = []
    for i, s in enumerate((-1, 1)):
        p = R * (cx + s * e) + L * (y0 - end) + Z * ez; sl = Slope(k, p, L, unit(-R * s + Z * pitch), y1 - y0 + 2 * end, S, (hip, hip)); out.append(sl)
        if kind == "thatch": thatch(sl)
        else: cover(sl, kind, holes[i], moss)
        if snowy: snow(sl, cover_=snowy, seed=s, lift=.075 if kind != "thatch" else .36)
        if verge is not None and not hip and kind != "thatch" and D < 2:
            for y, n in ((y0 - end, -1), (y1 + end, 1)):
                a, b = R * (cx + s * e) + L * y + Z * (ez - .06), R * cx + L * y + Z * (top - .06); k.beam("town_wood", a, b, .27, .075, L * n, bevel=.012, tint=verge)
        if D == 0 and kind != "thatch":                                    # rafter feet
            for y in np.arange(y0 + .3, y1, .62): k.beam("town_wood", R * (cx + s * (half - .1)) + L * y + Z * (eave - .10 + .1 * pitch), R * (cx + s * (e - .06)) + L * y + Z * (ez - .06), .10, .13, L, tint=verge if verge is not None else WOOD["dark"], skip="zZ")
    if ridge:
        a, b = y0 - end + hip, y1 + end - hip; m = int((b - a) / .40) if D == 0 else 1
        if kind == "thatch":
            roll = lambda t: (math.sin(t) * .62, .52 - (1 - math.cos(t)) * .62 * pitch * .8 - .04)
            G = [[R * (cx + roll(t)[0]) + L * (a - .1 + (b - a + .2) * i / 12) + Z * (top + roll(t)[1] - (.05 * (i % 2) if abs(t) > 1.2 else 0)) for i in range(13)] for t in np.linspace(-1.35, 1.35, 9 if D == 0 else 3)]
            for s in (-1, 1):                                              # hip rolls
                for y, q in ((y0 - end, 1), (y1 + end, -1)):
                    if hip and D < 2: k.lathe("town_thatch", R * (cx + s * e) + L * y + Z * (ez + .12), [(.13, 0), (.17, S * .5), (.17, math.sqrt(e * e + hip * hip + (top - ez) ** 2))], 9, (.165, .125, .07), axis=unit(-R * s * e + L * q * hip + Z * (top - ez)), scale=3.2)
            k.sheet("town_thatch", G if along == "x" else G[::-1], (.20, .15, .085), 3.2, both=D == 0)
            for i, q in ((0, -1), (12, 1)): k.poly("town_thatch", [row[i] for row in G], (.12, .09, .05), 3.2, L * q)
        else:
            c = ROOF[kind]
            for i in range(m):
                y = a + (b - a) * (i + .5) / m
                for s in (-1, 1): k.box("town_slate" if kind not in ("shingle", "moss") else "town_wood", R * (cx + s * .085) + L * y + Z * (top + .085), (.21, (b - a) / m - .004, .045), (unit(R * s - Z * pitch), L, unit(R * s * pitch + Z)), jitter=.006, tint=c[k.rng.integers(len(c))] if D == 0 else np.mean(c, 0), skip="z")
            for s in (-1, 1):                                              # hip tiles
                for y, q in ((y0 - end, 1), (y1 + end, -1)):
                    if hip and D < 2:
                        a_, b_ = R * (cx + s * e) + L * y + Z * (ez + .06), R * cx + L * (y + q * hip) + Z * (top + .10); n_ = max(1, int(np.linalg.norm(b_ - a_) / .36)) if D == 0 else 1; up = unit(R * s * pitch * hip - L * q * e * pitch + Z * hip + Z * e)
                        for i in range(n_): k.beam("town_slate" if kind not in ("shingle", "moss") else "town_wood", a_ + (b_ - a_) * i / n_, a_ + (b_ - a_) * (i + 1.06) / n_, .30, .09, up, tint=A(c[k.rng.integers(len(c))]) * .9, bevel=.02 if D == 0 else 0)
            if snowy and D < 2: k.sheet("town_snow", [[R * (cx + d) + L * (a + (b - a) * i / 10) + Z * (top + .13 + (.09 - abs(d) * pitch * .9) + .03 * math.sin(i * 2.1)) for i in range(11)] for d in ((-.22, 0, .22) if along == "x" else (.22, 0, -.22))], SNOW)
    return out, top


def gable_end(k, f, half, pitch, kind="boards", tint=WOOD["brown"], wood=WOOD["dark"], holes=(), stone=None):
    """The triangle under a roof. f is a Face whose origin is the left eave corner."""
    top = lambda x: max(0., (half - abs(x - half)) * pitch)
    if kind == "boards": boards(f, tint, holes, top=top)
    else:
        mat = {"plaster": "town_plaster", "stone": "town_rubble", "brick": "town_brick", "block": "town_block", "ashlar": "town_ashlar"}[kind]
        for a, b, c, d in (grid(None, holes, (0, 0), (f.L, half * pitch)) if holes else [(0, f.L, 0, half * pitch)]):
            xs = sorted({a, b, *([half] if a < half < b else [])}); lo = [(x, c) for x in xs]; hi = [(x, min(d, top(x))) for x in xs[::-1]]
            for s in (a, b):                                                # where the slope crosses the top of this strip
                pass
            cross = [half - (half - d / pitch), half + (half - d / pitch)] if d < half * pitch else []
            pts = sorted({*xs, *[q for q in cross if a < q < b], *[q for q in (c / pitch, f.L - c / pitch) if a < q < b]}); pts = [q for q in pts if top(q) >= c - 1e-6]
            if len(pts) < 2: continue
            k.poly(mat, [f.at(x, c) for x in (pts[0], pts[-1])] + [f.at(x, min(d, top(x))) for x in pts[::-1] if min(d, top(x)) > c + 1e-4], tint, 1.4 if kind == "brick" else 2.6 if kind == "plaster" else 4. if kind == "ashlar" else 3., f.n)
    if wood is None or D == 2: return
    B = lambda a, b, w, d=.12: k.beam("town_wood", f.at(*a, .05), f.at(*b, .05), w, d, f.n, bevel=.012, jitter=.006, tint=wood, skip="y")
    rise = half * pitch; B((.1, .08), (f.L - .1, .08), .24, .16); clear = lambda x, z: not any(h[0] - .1 < x < h[1] + .1 and h[2] - .1 < z < h[3] + .1 for h in holes)
    if clear(half, rise * .4): B((half, .1), (half, rise - .15), .18)
    zc = rise * .58; B((half - (rise - zc) / pitch + .1, zc), (half + (rise - zc) / pitch - .1, zc), .17)
    if kind == "plaster" and D == 0:
        for i in range(1, int(half / .95) + 1):
            for s in (-1, 1):
                x = half + s * i * .95; z = top(x) - .12
                if z > .5 and not any(h[0] - .1 < x < h[1] + .1 for h in holes): B((x, .1), (x, z), .15)
        return
    for s in (-1, 1): B((half + s * half * .70, .15), (half + s * half * .16, zc - .05), .14)


def dormer(k, x, sl, b, w=1.15, h=1.05, kind="slate", wood=WOOD["dark"], tint=WOOD["brown"], snowy=0., wall="boards"):
    """A small gabled window standing on a slope, `x` along it and `b` up it."""
    out = unit(sl.n - Z * (sl.n @ Z)); u = np.cross(Z, out); foot = sl.at(x, b, .05); run = h / max(.3, -(sl.s @ out) and (sl.s[2] / -(sl.s @ out))) + .9
    f = Face(k, foot - u * w / 2, u, out, w, h); hole = window(f, w / 2, .18, w - .42, h - .34, wood)
    if wall == "boards": boards(f, tint, [hole])
    else: f.fill("town_plaster", tint, [hole], 2.6, .1)
    for s in (-1, 1): k.poly("town_wood", [foot + u * s * w / 2, foot + u * s * w / 2 + Z * h, foot + u * s * w / 2 + Z * h - out * run, foot + u * s * w / 2 - out * (run if D else .2)], A(tint) * .8, 1., u * s)
    P = .82; half = w / 2; gable_end(k, Face(k, foot - u * w / 2 + Z * h, u, out, w, 1), half, P, "boards", tint, None)
    e = half + .2
    for s in (-1, 1):
        q = Slope(k, foot + u * s * e + Z * (h - .2 * P) + out * .25, -out, unit(-u * s + Z * P), run + .45, e * math.sqrt(1 + P * P)); cover(q, kind)
        if snowy: snow(q, .05, snowy)
        if D == 0: k.beam("town_wood", foot + u * s * e + Z * (h - .2 * P) + out * .27, foot + Z * (h + half * P) + out * .27, .14, .05, out, tint=wood)


def chimney(k, x, y, w, z0, z1, mat="town_rubble", tint=(.21, .195, .17), pots=2, snowy=0., smoke=True):
    h = w / 2
    for u, n in ((X, -Y), (Y, X), (-X, Y), (-Y, -X)): Face(k, A([x, y, z0]) - u * h + n * h, u, n, w, z1 - z0).fill(mat, tint, scale=1.4 if mat == "town_brick" else 2.2)
    for g, q, z in ((.20, .13, z1 + .05), (.08, .10, z1 + .16)): k.box("town_stone", (x, y, z), (w + g, w + g, q), bevel=.02, jitter=.01, tint=A(tint) * .95)
    for i in range(pots):
        p = (x + (i - (pots - 1) / 2) * w * .5, y, z1 + .2); k.lathe("town_stone", p, [(.12, 0), (.10, .30), (.125, .32), (.125, .38), (.08, .38), (.08, .2)], 10, (.24, .11, .07))
    if snowy: k.box("town_snow", (x, y, z1 + .23), (w + .1, w + .1, .06), bevel=.02, tint=SNOW, spread=0)
    if smoke: k.mark("smoke", (x, y, z1 + .7))


# ---- things hung on houses
def sign(f, x, z, colour, emblem=(.55, .38, .10)):
    k, u, n = f.k, f.u, f.n
    if D == 2: return
    k.beam("town_iron", f.at(x, z, 0), f.at(x, z, 1.05), .035, .035, Z, tint=IRON); k.beam("town_iron", f.at(x, z - .42, 0), f.at(x, z, .55), .025, .025, u, tint=IRON)
    c = f.at(x, z - .47, .62); k.box("town_wood", c, (.05, .74, .60), (u, n, Z), bevel=.01, tint=colour, spread=.05); k.box("town_wood", c, (.035, .80, .66), (u, n, Z), tint=A(colour) * .5, spread=0)
    if D == 0:
        for s in (-1, 1): k.beam("town_iron", c + n * s * .28 + Z * .3, c + n * s * .28 + Z * .46, .012, .012, u, tint=IRON); k.lathe("town_metal", c + u * s * .024, [(.17, 0), (.15, .012), (.07, .02), (0, .03)], 12, emblem, axis=u * s)


def awning(f, x0, x1, z, reach, colour, drop=.55, stripe=None):
    k = f.k; m = ((max(6, int((x1 - x0) / .22))), 6, 2)[D]; q = (7, 3, 2)[D]
    w = x1 - x0; pt = lambda i, t: f.at(x0 + w * i / m, z - drop * t - .07 * math.sin(t * math.pi) * (1 + .5 * math.sin(i * .9)), reach * t)
    for i in range(m) if stripe is not None else [None]:
        r = range(i, i + 2) if i is not None else range(m + 1); c = colour if i is None or i % 2 else stripe
        G = [[pt(j, t) for j in r] for t in np.linspace(0, 1, q)]; G.append([f.at(x0 + w * j / m, z - drop - .20 - .05 * (j % 2), reach + .01) for j in r]); k.sheet("town_cloth", G[::-1], c, 1., both=True)
    if D < 2:
        for x in (x0 + .06, x1 - .06): k.beam("town_wood", f.at(x, 0, reach - .05), f.at(x, z - drop, reach - .05), .09, .09, f.n, tint=WOOD["brown"])
        k.beam("town_wood", f.at(x0, z - drop - .02, reach - .05), f.at(x1, z - drop - .02, reach - .05), .07, .07, Z, tint=WOOD["brown"])


def banner(f, x, z, w, h, colour, trim=(.50, .33, .08)):
    k = f.k; m, q = ((7, 9), (4, 4), (2, 2))[D]; tail = lambda i: .0 if D == 2 else .22 * w * 2 * abs(i / (m - 1) - .5)
    G = [[f.at(x + w * (i / (m - 1) - .5), z - h * t - tail(i) * -1 * (t == 1) * 1, .10 + .035 * math.sin(i * 1.4 + t * 5) * (D < 2)) for i in range(m)] for t in np.linspace(0, 1, q)]
    k.sheet("town_cloth", G[::-1], colour, 1.2, both=True)
    if D < 2:
        k.beam("town_wood", f.at(x - w * .62, z + .02, .10), f.at(x + w * .62, z + .02, .10), .06, .06, Z, tint=WOOD["dark"])
        e = min(1., .15 * (m - 1)); o = f.n * (.008 if D == 0 else .05)
        k.sheet("town_cloth", [[g[0] + o, g[0] + (g[1] - g[0]) * e + o] for g in G][::-1], trim, 1.2); k.sheet("town_cloth", [[g[-1] + (g[-2] - g[-1]) * e + o, g[-1] + o] for g in G][::-1], trim, 1.2)
        c = f.at(x, z - h * .40, .155); k.poly("town_cloth", [c + Z * w * .28, c - f.u * w * .2, c - Z * w * .28, c + f.u * w * .2], trim, 1., f.n)


def rail(k, a, b, h=.95, tint=WOOD["brown"], gap=.16):
    a, b = A(a, float), A(b, float); L = np.linalg.norm(b - a); n = unit(np.cross(b - a, Z))
    for z in (.12, h): k.beam("town_wood", a + Z * z, b + Z * z, .08, .09, n, tint=tint)
    m = max(1, int(L / (gap if D == 0 else 1.2)))
    if D < 2: [k.beam("town_wood", a + (b - a) * i / m + Z * .1, a + (b - a) * i / m + Z * h, .05, .05, n, tint=tint, skip="zZ") for i in range(m + 1)]


def gallery(f, x0, x1, z, deep=1.1, tint=WOOD["brown"], roof=None):
    """A timber balcony on brackets."""
    k = f.k; m = int((x1 - x0) / .2) if D == 0 else 1
    for i in range(m): k.box("town_wood", f.at(x0 + (x1 - x0) * (i + .5) / m, z, deep / 2), ((x1 - x0) / m - .008, deep, .06), (f.u, f.n, Z), tint=tint)
    a, b = f.at(x0 + .04, z, deep - .05), f.at(x1 - .04, z, deep - .05); rail(k, a, b, tint=tint)
    for x in (x0 + .04, x1 - .04): rail(k, f.at(x, z, .0), f.at(x, z, deep - .05), tint=tint)
    for x in np.linspace(x0 + .15, x1 - .15, max(2, int((x1 - x0) / 1.6) + 1)):
        k.beam("town_wood", f.at(x, z - .10, 0), f.at(x, z - .10, deep), .13, .13, f.u, tint=tint)
        if D < 2: k.beam("town_wood", f.at(x, z - .85, .03), f.at(x, z - .12, deep * .75), .11, .11, f.u, tint=tint)


# ---- the general house
def house(k, w, d, floors, roof, front, sides=None, jetty=.0, foot=2.4, stone=(.23, .215, .185), wood=WOOD["dark"], plaster=(.52, .46, .36), pattern="brace", brick=0., bays=1.25, shutters=None, flowers=None, doorway=None, bars="lead", quoin=True, wood_wall=None, sill=1.0, lean=0., sag=.05, extras=None):
    """floors: (height, wall) from the ground up. roof: dict(kind, pitch, along, over, hip, gable, dormers, snow, moss).
    front: windows per floor; doorway: dict(x, w, h). Returns the front Face of each floor and the roof slopes."""
    z, grow, fronts, rng = 0., 0., [], k.rng; sides = sides or [max(1, int(d / 3))] * len(floors)
    for i, (h, wall) in enumerate(floors):
        if i and jetty: grow += jetty
        x0, x1, y0, y1 = -w / 2 - grow, w / 2 + grow, -grow, d + grow; W, L = x1 - x0, y1 - y0
        F = [Face(k, (x0, y0, z), X, -Y, W, h), Face(k, (x1, y0, z), Y, X, L, h), Face(k, (x1, y1, z), -X, Y, W, h), Face(k, (x0, y1, z), -Y, -X, L, h)]; fronts.append(F)
        for s, f in enumerate(F):
            holes = []; n = front[i] if s == 0 else max(0, front[i] - 1) if s == 2 else sides[i]; timber = wall in ("timber",)
            nb = max(2, int(round(f.L / bays))); st = wall in ("rubble", "block", "ashlar", "brick", "plaster"); hh = min(1.35, h - sill - .55) if i or h > 2.9 else 1.0; ww = min(.95, f.L / max(n, 1) * .5)
            if s == 0 and i == 0 and doorway:
                q = dict(x=0., w=1.15, h=2.2); q.update(doorway); dx = W / 2 + q.pop("x"); q["arch"] = q.get("arch", True) and st; door(f, dx, stone=stone if st else None, wall={"rubble": ("town_rubble", stone, 3.), "block": ("town_block", stone, 2.8), "ashlar": ("town_ashlar", stone, 4.), "brick": ("town_brick", (.215, .090, .058), 1.4), "plaster": ("town_plaster", plaster, 2.6)}.get(wall), **q); holes.append((dx - q["w"] / 2, dx + q["w"] / 2, 0, q["h"]))
            for j in range(n):
                if timber: b = nb / n; cell = int((j + .5) * b); xw = (cell + .5) * f.L / nb; ww = min(ww, f.L / nb - .34)
                else: xw = (j + .5) * f.L / n
                if any(a - ww / 2 - .35 < xw < b + ww / 2 + .35 for a, b, *_ in holes[:1]) and s == 0 and i == 0 and doorway: continue
                holes.append(window(f, xw, max(sill, h * .36 + .07) if timber else sill, ww, min(hh, h - max(sill, h * .36) - .42), wood, A(stone) * 1.12 if st else None, shutters if (s == 0 or rng.random() < .5) and ww > .5 and f.L / max(n, 1) > 1.9 * ww + .2 else None, flowers[rng.integers(len(flowers))] if flowers and s == 0 and i and rng.random() < .75 else None, bars))
            g = foot if i == 0 else 0
            if timber: infill(f, "town_plaster", k.vary(plaster, .05, .01) if s == 0 else plaster, holes, nb, wood, pattern, brick, g)
            elif wall == "rubble": f.fill("town_rubble", stone, holes, 3.0, .24, g, grime=.3); quoins(f, A(stone) * 1.12) if quoin else None
            elif wall == "block": f.fill("town_block", stone, holes, 2.8, .24, g, grime=.3); quoins(f, A(stone) * 1.1) if quoin else None
            elif wall == "ashlar": f.fill("town_ashlar", stone, holes, 4., .24, g, grime=.25); quoins(f, A(stone) * 1.12) if quoin else None
            elif wall == "brick": f.fill("town_brick", (.215, .090, .058), holes, 1.4, .2, g, grime=.25); quoins(f, A(stone) * 1.2) if quoin else None
            elif wall == "plaster": f.fill("town_plaster", plaster, holes, 2.6, .2, g, grime=.34); quoins(f, stone) if quoin else None
            elif wall == "upright": boards(f, wood_wall or WOOD["grey"], holes, True, g)
            elif wall == "lap": boards(f, wood_wall or WOOD["grey"], holes, False, g)
            elif wall == "log": logs(f, wood_wall or WOOD["brown"], holes, foot=g)
            if wall in ("upright", "lap", "log") and D < 2 and wall != "log":
                for x in (.0, f.L): k.box("town_wood", f.at(x, h / 2, .02), (.18, .10, h), (f.u, f.n, Z), tint=wood)
            if i == 0 and D < 2 and wall not in ("rubble", "block", "ashlar"): f_ = Face(k, f.at(0, -foot, .05), f.u, f.n, f.L, foot + .32); f_.fill("town_rubble", A(stone) * .85, scale=2.6)
            if i and jetty and D < 2:                                      # joist ends and the underside
                m = int(f.L / .5) if D == 0 else 0
                for j in range(m + 1 if m else 0): k.box("town_wood", f.at(j * f.L / m, -.09, -jetty / 2 + .06), (.15, jetty + .3, .19), (f.u, f.n, Z), tint=wood, skip="y")
                k.poly("town_shade", [f.at(0, .0), f.at(f.L, 0), f.at(f.L, 0, -jetty - .1), f.at(0, 0, -jetty - .1)], A(wood) * .6, 1., -Z)
        z += h
    r = dict(kind="slate", pitch=1., along="y", over=.42, hip=0., gable="plaster" if floors[-1][1] == "timber" else "boards", dormers=(), snow=0., moss=0., tint=None, attic=True); r.update(roof)
    x0, x1, y0, y1 = -w / 2 - grow, w / 2 + grow, -grow, d + grow; half = (x1 - x0) / 2 if r["along"] == "y" else (y1 - y0) / 2
    a = (0., y0, y1) if r["along"] == "y" else ((y0 + y1) / 2, x0, x1); hip = r["hip"] * half
    slopes, top = gable_roof(k, *a, half, z, r["pitch"], r["kind"], r["over"], r["along"], hip, wood, snowy=r["snow"], moss=r["moss"])
    ends = [Face(k, (x0, y0, z), X, -Y, x1 - x0, 1), Face(k, (x1, y1, z), -X, Y, x1 - x0, 1)] if r["along"] == "y" else [Face(k, (x1, y0, z), Y, X, y1 - y0, 1), Face(k, (x0, y1, z), -Y, -X, y1 - y0, 1)]
    if hip:
        for f in ends:
            e = half + r["over"]; s0 = f.at(-r["over"], -r["over"] * r["pitch"], r["over"]); up = unit(-f.n * hip + Z * (half + r["over"]) * r["pitch"]); S = math.hypot(hip, e * r["pitch"]); sl = Slope(k, s0, f.u, up, f.L + 2 * r["over"], S, (e, e))
            thatch(sl) if r["kind"] == "thatch" else cover(sl, r["kind"], moss=r["moss"])
            if r["snow"]: snow(sl, cover_=r["snow"], lift=.36 if r["kind"] == "thatch" else .075)
    else:
        for f in ends:
            hs = [window(f, half, half * r["pitch"] * .16, .62, .85, wood)] if r["attic"] and half * r["pitch"] > 2.2 else []
            gable_end(k, f, half, r["pitch"], r["gable"], r["tint"] if r["tint"] is not None else (plaster if r["gable"] == "plaster" else stone if r["gable"] in ("stone", "block", "ashlar") else wood_wall or WOOD["brown"]), wood if r["gable"] in ("boards", "plaster") else None, hs)
    for side, x, b in r["dormers"]: dormer(k, x * slopes[side].L, slopes[side], b * slopes[side].S, kind=r["kind"] if r["kind"] != "thatch" else "shingle", wood=wood, snowy=r["snow"])
    k.block((-w / 2 - .06, -.06, -foot), (w / 2 + .06, d + .06, z))
    if sag or lean:
        H = top; ph = rng.random(3) * 6
        def old(v):
            t = np.clip(v[:, 2] / H, 0, 1.2); y = v[:, 1] if r["along"] == "y" else v[:, 0]; c = d / 2 if r["along"] == "y" else 0; q = (y - c) / ((d if r["along"] == "y" else w) / 2 + .6)
            v[:, 2] -= sag * np.clip(1 - q * q, 0, 1) * np.clip((v[:, 2] - z) / (H - z), 0, 1) * H * .35 * 0.35
            v[:, 0] += lean * t * H * .05 + .025 * np.sin(v[:, 2] * 1.1 + ph[0]) * t; v[:, 1] += .02 * np.sin(v[:, 0] * .8 + v[:, 2] + ph[1]) * t; return v
        k.post = old
    return fronts, slopes, top
