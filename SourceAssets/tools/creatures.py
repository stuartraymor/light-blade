"""Living bodies for Light Blade's monsters: blended flesh over a skeleton, fur, horns, heads with working jaws, four-legged and two-legged builds."""
from monsterkit import *
from toonkit import cone, ball as eball, blend, surface
from scipy.spatial import cKDTree
def flesh(B, mat, parts, step, k, col, paint=None, lump=.0, freq=6., name=None, keep=True):
    """parts: (bone, 'c', a, b, ra, rb) tapered limbs or (bone, 'b', centre, radii) masses, melted together."""
    pts = np.concatenate([[A(p[2], float) - np.max(p[4]), A(p[2], float) + np.max(p[4]), A(p[3], float) - np.max(p[5]), A(p[3], float) + np.max(p[5])] if p[1] == "c" else [A(p[2], float) - np.max(p[3]), A(p[2], float) + np.max(p[3])] for p in parts]); D = lambda P: [cone(P, p[2], p[3], p[4], p[5]) if p[1] == "c" else eball(P, p[2], p[3]) for p in parts]
    v, f = surface(lambda P: blend(D(P), k), pts.min(0) - k - step, pts.max(0) + k + step, step); q = v[f]; n = np.zeros_like(v); fn = np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]); [np.add.at(n, f[:, i], fn) for i in range(3)]; n /= np.linalg.norm(n, axis=1, keepdims=True) + 1e-9
    if lump: v = v + n * (lump * (1 - 1.6 * np.abs(n3(v + B.off, freq))) + lump * .4 * n3(v + B.off, freq * 2.7, 8))[:, None]
    d = np.stack(D(v), 1); w = np.exp(-(d - d.min(1, keepdims=True)) / (k * .55)); w[w < .05] = 0; w /= w.sum(1, keepdims=True); W = {}
    for i, p in enumerate(parts): W[p[0]] = W.get(p[0], 0) + w[:, i]
    c = np.asarray(col, float) * (1 + .30 * n[:, 2:] + (.45 * (1 - 1.6 * np.abs(n3(v + B.off, freq))) if lump else 0) [:, None] if lump else 1 + .30 * n[:, 2:]) * np.ones((len(v), 3)); c = np.clip(c, .004, 1)
    if paint is not None: c = paint(v, n, c)
    B.add(mat, W, v, f, c, .35, freq * 1.5)
    if keep: B.skin = getattr(B, "skin", []); B.skin.append((v, n, W, f))
    return v, n
def skin_at(B): v = np.concatenate([s[0] for s in B.skin]); n = np.concatenate([s[1] for s in B.skin]); names = sorted({b for s in B.skin for b in s[2]}); W = np.concatenate([np.stack([np.broadcast_to(s[2].get(b, 0.), len(s[0])) for b in names], 1) for s in B.skin]); return v, n, names, W
def fur(B, mask, count, length, flow, col, wid=.006, lift=.35, seg=3, droop=.25, var=.5, mat="hair"):
    v, n, names, W = skin_at(B); w = np.clip(mask(v, n), 0, 1); w = w / w.sum(); r = B.rng; i = r.choice(len(v), count, p=w); P = v[i] + r.normal(0, .010, (count, 3)); N = n[i]; F = flow(P, N) if callable(flow) else np.broadcast_to(A(flow, float), P.shape); F = F - N * (F * N).sum(1, keepdims=True); F = F / (np.linalg.norm(F, axis=1, keepdims=True) + 1e-9) + r.normal(0, .18, (count, 3)); L = (length(P) if callable(length) else np.full(count, length)) * r.uniform(1 - var, 1 + var, count); S = np.cross(F, N); S /= np.linalg.norm(S, axis=1, keepdims=True) + 1e-9; V, C = [], []; tint = r.uniform(.5, 1.6, count)[:, None]; m = seg + 1
    for a in range(m): t = a / seg; q = P - N * .004 + (F * t + N * lift * (t - .45 * t * t) - A([0, 0, droop]) * t * t) * L[:, None]; h = S * (wid * (1 - t) ** .8 + .0003); V += [q - h, q + h]; C += [np.asarray(col) * tint * (.55 + .9 * t)] * 2
    V = np.stack(V, 1).reshape(-1, 3); C = np.stack(C, 1).reshape(-1, 3); f = [[o + 2 * a, o + 2 * a + 1, o + 2 * a + 3, o + 2 * a + 2] for o in range(0, count * 2 * m, 2 * m) for a in range(seg)]; WW = np.repeat(W[i], 2 * m, 0); keepb = [j for j in range(len(names)) if WW[:, j].max() > .05]; B.add(mat, {names[j]: np.where(WW[:, j] > .05, WW[:, j], 0) for j in keepb}, V, f, C, 0)
def nearest(B, p): v, n, names, W = skin_at(B); i = np.argmin(((v - A(p)) ** 2).sum(1)); return v[i], n[i], names[int(np.argmax(W[i]))]
def ridge(B, y): v, n, names, W = skin_at(B); q = np.nonzero((np.abs(v[:, 1] - y) < .045) & (np.abs(v[:, 0]) < .05))[0]; i = q[np.argmax(v[q, 2])]; return v[i], n[i], names[int(np.argmax(W[i]))]
def horn(B, bone, pts, r0, col, tip=None, rings=0, k=14, n=30, taper=.9, flat=1., mat="bone"): t = np.linspace(0, 1, 14); rr = r0 * (1 - t ** 1.15 * taper) ; rr[-1] = r0 * .03; B.tube(mat, bone, pts, np.stack([rr, rr * flat], 1), col, k, n, rough=r0 * .05, freq=5 / r0 * .15, shape=(lambda a, q: 1 + .11 * np.abs(np.sin(q * rings * np.pi))) if rings else None, tipcol=tip if tip is not None else np.asarray(col) * .45)
def antler(B, bone, base, d, size, r0, col, depth=3, bend=(0, 0, .5), n=3, mat="bone"):
    r = B.rng; d = unit(d); p1 = base + d * size * .5 + A(bend) * size * .10; p2 = base + d * size + A(bend) * size * .42; B.tube(mat, bone, [base, p1, p2], [r0, r0 * .78, r0 * .52 if depth else r0 * .04], col, 9, 11, rough=r0 * .10, freq=9, tipcol=np.asarray(col) * (1.1 if depth else .7))
    if depth:
        for i in range(n): t = r.uniform(.35, .95); q = (base * (1 - t) ** 2 + 2 * p1 * t * (1 - t) + p2 * t * t); antler(B, bone, q, unit(d * .5 + r.normal(0, .55, 3) + [0, 0, .45]), size * r.uniform(.45, .7), r0 * .55, col, depth - 1, bend, n - 1 if n > 2 else n, mat)
        antler(B, bone, p2, unit(d + A(bend) * .8), size * .6, r0 * .5, col, 0, bend, 0, mat)
class Head:
    """A head in its own space: x to its left, y forward, z up."""
    def __init__(s, B, base, fwd, scale, parent, up=(0, 0, 1), jaw=25):
        s.B = B; s.o = A(base, float); s.f = unit(fwd); s.s = unit(np.cross(A(up, float), s.f)); s.s = -s.s if False else s.s; s.u = np.cross(s.f, s.s); s.k = scale; s.h = B.bone("head", s.o, s.p(0, .5, 0), parent); s.ja = math.radians(jaw); s.j = None
    def p(s, x, y, z): return s.o + (s.s * x + s.f * y + s.u * z) * s.k
    def v(s, x, y, z): return s.s * x + s.f * y + s.u * z
    def hinge(s, y, z): s.jh = A([0, y, z], float); s.j = s.B.bone("jaw", s.p(0, y, z), s.pj(0, y + .5, z), "head")
    def pj(s, x, y, z): q = A([x, y, z], float) - s.jh; c, n = math.cos(s.ja), math.sin(s.ja); return s.p(*(s.jh + [q[0], q[1] * c + q[2] * n, -q[1] * n + q[2] * c]))
    def parts(s, L, jaw=False):
        P = s.pj if jaw else s.p; b = s.j if jaw else s.h; out = []
        for q in L: out += [(b, "c", P(*q[1]), P(*q[2]), q[3] * s.k, q[4] * s.k)] if q[0] == "c" else [(b, "b", P(*q[1]), np.abs(s.s * q[2][0]) * s.k + np.abs(s.f * q[2][1]) * s.k + np.abs(s.u * q[2][2]) * s.k)]
        return out
    def eye(s, x, y, z, r, col, mat="glow", lid=None):
        for q in (-1, 1): s.B.ball(mat, s.h, s.p(q * x, y, z), r * s.k, col, 14, 10, grain=0); lid is not None and s.B.tube("hide", s.h, [s.p(q * (x - r * .9), y + r * .9, z + r * .55), s.p(q * x, y + r * 1.1, z + r * 1.25), s.p(q * (x + r * 1.2), y + r * .1, z + r * 1.5)], A([.5, .75, .45]) * r * s.k, lid, 8, 10)
    def teeth(s, pts, n, L, r, col=(.50, .42, .27), jaw=False, down=True, big=()):
        P = s.pj if jaw else s.p; c = curve([P(*q) for q in pts], n); u = s.pj(0, 0, 1) - s.pj(0, 0, 0) if jaw else s.u
        for i, q in enumerate(c): l = L * s.k * (s.B.rng.uniform(.7, 1.15) if i not in big else 2.3); s.B.spike("bone", s.j if jaw else s.h, q, (-unit(u) if not jaw else unit(u)) + s.B.rng.normal(0, .06, 3), l, r * s.k * (1.5 if i in big else 1), A(col) * .8, A(col) * 1.25, s.f * -.15, 6, 5)
    def mouth(s, y, r, z=0, col=(.16, .020, .016)): s.B.ball("wet", s.h, s.p(0, y, z), A(np.abs(s.s) * r[0] + np.abs(s.f) * r[1] + np.abs(s.u) * r[2]) * s.k, A(col), 18, 12); s.B.tube("wet", s.j, [s.pj(0, y - r[1] * .4, z - r[2] * .3), s.pj(0, y + r[1] * .3, z - r[2] * .1), s.pj(0, y + r[1] * .95, z + r[2] * .05)], A([[.55, .2], [.5, .18], [.1, .06]]) * r[0] * s.k, A(col) * 1.9, 10, 12, s.u)
def claws(B, bone, c, d, n, spread, L, r, col=(.055, .045, .035), toe=None, tl=.0, tr=.0, drop=.35):
    """Toes fanning from c along d, each ending in a claw."""
    d = unit(d); s = unit(np.cross([0, 0, 1], d))
    for i in range(n):
        a = (i - (n - 1) / 2) * spread; q = d * math.cos(a) + s * math.sin(a); e = A(c) + q * tl
        if toe is not None: B.tube("hide", bone, [A(c), A(c) + q * tl * .55 + [0, 0, tr * .9], e], [tr * 1.05, tr * 1.1, tr * .85], toe, 9, 8, rough=tr * .06)
        B.spike("bone", bone, e, q + [0, 0, -drop * .5], L, r, col, A(col) * .5, (0, 0, -drop), 7, 6)
def quad(B, L, H, chest, waist, hip, legr, neck, tail, stride=(.0, .0, .0, .0), crouch=1., sprawl=0., legz=1.):
    """Four-legged build facing -y. Returns flesh parts and the foot positions."""
    B.bone("root", (0, 0, 0), (0, 0, .2)); y0, y1 = -L / 2, L / 2; zc, zh = H * .80, H * .82; P = []; B.bone("hips", (0, y1, zh), (0, y1 * .3, zh), "root"); B.bone("spine", (0, y1 * .3, zh), (0, y0 * .4, zc), "hips"); B.bone("chest", (0, y0 * .4, zc), (0, y0, zc), "spine"); B.bone("neck", (0, y0, zc + chest[2] * .25), A(neck[0]), "chest")
    P += [("chest", "b", (0, y0 * .72, zc), chest), ("spine", "b", (0, 0, (zc + zh) / 2 - .01 * H), waist), ("spine", "b", (0, y0 * .30, zc), (A(chest) + A(waist)) / 2), ("hips", "b", (0, y1 * .74, zh), hip), ("neck", "c", (0, y0 * .85, zc + chest[2] * .22), A(neck[0]) * [1, .5, .5] + A([0, y0 * .85, zc + chest[2] * .22]) * [0, .5, .5], neck[1], (neck[1] + neck[2]) / 2), ("neck", "c", A(neck[0]) * [1, .5, .5] + A([0, y0 * .85, zc + chest[2] * .22]) * [0, .5, .5], neck[0], (neck[1] + neck[2]) / 2, neck[2])]; feet = []
    for j, (nm, s, fr) in enumerate((("fl", 1, 1), ("fr", -1, 1), ("bl", 1, 0), ("br", -1, 0))):
        st = stride[j] * L; w = (chest[0] if fr else hip[0]) * .72; o = s * (w + sprawl * .5)
        if fr: J = [(s * w, y0 * .80, zc * .96), (s * (w * 1.08 + sprawl * .7), y0 * .80 + .13 * H * (1 - sprawl * .5) + st * .25, H * (.47 + .06 * (sprawl > 0))), (s * (w * 1.02 + sprawl), y0 * .80 + st * .8, H * .15), (s * (w * 1.04 + sprawl * 1.05), y0 * .80 - .09 * H + st, .035 * H)]
        else: J = [(s * w, y1 * .82, zh * .96), (s * (w * 1.12 + sprawl * .8), y1 * .82 - .16 * H + st * .4, H * .50), (s * (w * 1.05 + sprawl), y1 * .82 + .13 * H + st * .8, H * .24), (s * (w * 1.04 + sprawl * 1.05), y1 * .82 - .02 * H + st, .035 * H)]
        pr = "chest" if fr else "hips"; R = A([1.55, .95, .62, .60] if fr else [1.85, 1.05, .62, .62]) * legr
        for a in range(3): b = B.bone(f"{nm}_{('upper', 'lower', 'foot')[a]}", J[a], J[a + 1], pr); pr = b; P.append((b, "c", J[a], J[a + 1], R[a], R[a + 1]))
        P.append((pr, "b", A(J[3]) + [0, -.03 * H, .015 * H], A([1.0, 1.3, .62]) * legr)); feet.append((pr, A(J[3]) + [0, -.05 * H, 0]))
    if tail is not None:
        c = curve(tail[0], tail[3] if len(tail) > 3 else 6); pr = "hips"; rr = np.linspace(tail[1], tail[2], len(c))
        for i in range(len(c) - 1): b = B.bone(f"tail_{i}", c[i], c[i + 1], pr); pr = b; P.append((b, "c", c[i], c[i + 1], rr[i], rr[i + 1]))
    return P, feet
def biped(B, J, R, sp):
    """Two-legged build. J: joints for the left side (mirrored) and centre line. R: radii."""
    B.bone("root", (0, 0, 0), (0, 0, .2)); B.bone("pelvis", J["pelvis"], J["waist"], "root"); B.bone("spine", J["waist"], J["chest"], "pelvis"); B.bone("chest", J["chest"], J["neck"], "spine"); B.bone("neck", J["neck"], J["head"], "chest"); P = [("pelvis", "b", J["pelvis"], R["pelvis"]), ("spine", "b", J["waist"], R["waist"]), ("chest", "b", J["chest"], R["chest"]), ("neck", "c", J["neck"], J["head"], *R["neck"])]
    for s, sd in ((1, "l"), (-1, "r")):
        g = lambda n: A(J.get(n + "_" + sd, A(J[n]) * [s, 1, 1] if n in J else A(J.get(n + "_l")) * [s, 1, 1]), float); B.bone(f"clavicle_{sd}", A(J["chest"]) * [0, 1, 1] + [0, 0, .5 * R["chest"][2]], g("shoulder"), "chest")
        for ns, rs, pr in ((("shoulder", "elbow", "wrist", "hand"), R["arm"], f"clavicle_{sd}"), (("hip", "knee", "ankle", "toe"), R["leg"], "pelvis")):
            for a in range(3): nm = {"shoulder": "upperarm", "elbow": "lowerarm", "wrist": "hand", "hip": "thigh", "knee": "calf", "ankle": "foot"}[ns[a]]; b = B.bone(f"{nm}_{sd}", g(ns[a]), g(ns[a + 1]), pr); pr = b; m = (g(ns[a]) + g(ns[a + 1])) / 2; P.append((b, "c", g(ns[a]), g(ns[a + 1]), rs[a], rs[a + 1])); a < 2 and P.append((b, "b", g(ns[a]) * .62 + g(ns[a + 1]) * .38 + [0, .15 * rs[a] * (1 if a else -1), 0], np.full(3, rs[a] * sp)))
        P.append((f"clavicle_{sd}", "b", g("shoulder"), np.full(3, R["shoulder"])))
    return P
def hand(B, sd, w, d, L, r, col, claw, n=4, clawcol=(.05, .04, .032), palm=1.5, curl=.45, mat="hide"):
    """Long fingers from wrist w pointing along d."""
    d = unit(d); s = unit(np.cross(d, [0, 1, 0]) if abs(d[1]) < .9 else [1, 0, 0]); u = np.cross(s, d); b = f"hand_{sd}"; B.ball(mat, b, A(w) + d * L * .20, np.abs(s) * r * palm * 1.7 + np.abs(d) * L * .32 + np.abs(u) * r * palm, col, 16, 10, r * .1, 12)
    for i in range(n + 1):
        th = i == n; a = (i - (n - 1) / 2) * .26 if not th else -1.0; q = unit(d * math.cos(a) + s * math.sin(a)); p0 = A(w) + d * L * (.36 if not th else .12) + s * r * 1.35 * ((i - (n - 1) / 2) if not th else -(n - 1) / 2 - .3); l = L * (.75 if not th else .5); p1 = p0 + q * l * .45 - u * r * .4; p2 = p1 + (q - u * curl) * l * .42; f = B.bone(f"finger{i}_{sd}", p0, p2, b); B.tube(mat, f, [p0 - q * l * .1, p1, p2], [r * 1.05, r * 1.12, r * .85, r * .95, r * .7], col, 9, 14, rough=r * .08, freq=20); B.spike("bone", f, p2 - q * r * .3, q - u * curl * 1.3, claw, r * .72, clawcol, A(clawcol) * .45, -u * .35, 8, 8)
def feather_moss(B, mask, n, L, col=(.055, .085, .018)): fur(B, mask, n, L, (0, 0, -1), col, .010, .15, 3, .9, .6, "leaf")
