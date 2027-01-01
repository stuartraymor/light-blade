"""Rootcoil Serpent, after "Swordsman versus Rootcoil Serpent". Usage: build_serpent.py <tex dir> <out dir> [quick]
Exports a straight, rigged body for the game (one bone chain and a jaw) and renders the coiled pose of the picture."""
import sys, os, math
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lbkit import *
from scipy.interpolate import CubicSpline
from scipy.ndimage import gaussian_filter
from scipy.spatial import cKDTree
from PIL import Image
TEX, OUT = sys.argv[1:3]; QUICK = len(sys.argv) > 3; os.makedirs(OUT, exist_ok=True)
Z = np.array([0, 0, 1.])

def textures():
    n = 1024; r = np.random.default_rng(3); yy, xx = np.mgrid[0:n, 0:n] / n
    def fuzz(fx, fy, k=4):
        w = np.fft.fft2(r.standard_normal((n, n))); y, x = np.meshgrid(np.fft.fftfreq(n) * n, np.fft.fftfreq(n) * n, indexing="ij"); t = 0
        for o in range(k): l = np.real(np.fft.ifft2(w * np.exp(-(np.hypot(x / (fx * 2 ** o), y / (fy * 2 ** o)) - 1) ** 2 * 3))); t = t + l / l.std() * .55 ** o
        return np.clip(t / t.std() / 5 + .5, 0, 1)
    def put(name, c, h, rough, depth):
        dx, dy = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * depth, (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * depth; N = np.dstack([-dx, dy, np.ones_like(h)]); N /= np.linalg.norm(N, axis=2, keepdims=True)
        for a, s in ((c, "diff"), (N * .5 + .5, "nor_gl"), (np.dstack([np.clip(.55 + h * .6, 0, 1), rough, h * 0]), "arm")): Image.fromarray((np.clip(a, 0, 1) * 255).astype(np.uint8)).save(f"{TEX}/{name}_{s}.jpg", quality=92)
    a, b = fuzz(50, 4), fuzz(8, 8); h = .6 * a + .4 * b; put("lb_scale", (.42 + .5 * h)[..., None] * np.array([1, .93, .84]), h, .40 + .30 * b, 7)
    p = r.random((900, 2)); q = np.concatenate([p + [i, j] for i in (-1, 0, 1) for j in (-1, 0, 1)]); d, _ = cKDTree(q).query(np.c_[xx.ravel(), yy.ravel()], k=2); e = (d[:, 1] - d[:, 0]).reshape(n, n) * 30; h = np.clip(e, 0, .55) / .55
    put("lb_skin", (.42 + .42 * h * (.7 + .5 * b))[..., None] * np.array([1, .94, .86]), h ** .6, .42 + .25 * a, 12)
if not os.path.exists(f"{TEX}/lb_skin_diff.jpg"): textures()

LEN = 10.4; HEAD = 1.22
radius = CubicSpline([0, .25, .8, 1.8, 3, 6, 8, 9.4, 10.1, LEN], [.150, .165, .205, .262, .285, .285, .215, .125, .070, .022])
class Pose:
    def __init__(s, pts, ups):
        pts = np.array(pts, float); t = np.r_[0, np.cumsum(np.linalg.norm(np.diff(pts, axis=0), axis=1))]; c = CubicSpline(t, pts); f = c(np.linspace(0, t[-1], 3000)); d = np.r_[0, np.cumsum(np.linalg.norm(np.diff(f, axis=0), axis=1))]
        s.s = np.linspace(0, LEN, 1500); k = s.s / LEN * d[-1]; s.k = d[-1] / LEN; s.p = np.stack([np.interp(k, d, f[:, i]) for i in range(3)], 1); T = np.gradient(s.p, axis=0); T /= np.linalg.norm(T, axis=1, keepdims=True)
        u = np.stack([np.interp(np.linspace(0, 1, 1500), np.linspace(0, 1, len(ups)) if not isinstance(ups, tuple) else ups[0], np.array(ups if not isinstance(ups, tuple) else ups[1], float)[:, i]) for i in range(3)], 1); u = gaussian_filter(u, (25, 0)); u -= T * (u * T).sum(1, keepdims=True); u /= np.linalg.norm(u, axis=1, keepdims=True); s.T, s.U, s.R = T, u, np.cross(T, u)
    def frame(s, x):
        i = np.clip(np.asarray(x) / LEN * 1499, 0, 1498.999); j = i.astype(int); f = (i - j)[..., None]; g = lambda a: a[j] * (1 - f) + a[j + 1] * f
        T, U, R = g(s.T), g(s.U), g(s.R); return g(s.p), T, U, R
    def at(s, x, th, out=0.):      # th = 0 along the back, +-pi along the belly; the belly is a little flat
        x, th = np.asarray(x, float), np.asarray(th, float); p, T, U, R = s.frame(x); r = radius(x) + out; n = U * np.cos(th)[..., None] + R * np.sin(th)[..., None]
        return p + n * (r * (1 - .10 * np.maximum(0, -np.cos(th)) ** 3))[..., None], n, T

def serpent(pose, seed=6, jaw=27):
    K = Kit(seed); rng = K.rng; S = []                # S keeps the body position of each point, for skinning
    def add(mat, pts, faces, uv, tint, s, part=0): K.add(mat, pts, faces, uv, tint); S.append((mat, np.full(len(pts), s) if np.isscalar(s) else s, part))
    # under-body
    m, k = 420, 28; ss = np.linspace(0, LEN, m); th = np.linspace(0, 2 * np.pi, k, endpoint=False); A, B = np.meshgrid(ss, th, indexing="ij"); pts, _, _ = pose.at(A.ravel(), B.ravel(), -.012)
    F = [[i * k + j, i * k + (j + 1) % k, (i + 1) * k + (j + 1) % k, (i + 1) * k + j] for i in range(m - 1) for j in range(k)]; add("skin", pts, F, [np.array([[f[0] // k * .1, f[0] % k * .1], [f[0] // k * .1, f[0] % k * .1 + .1], [f[0] // k * .1 + .1, f[0] % k * .1 + .1], [f[0] // k * .1 + .1, f[0] % k * .1]]) for f in F], (.05, .035, .028), A.ravel())
    # scales: each is a small keeled shield overlapping the next one back
    shape = np.array([[0, -.55, .0], [.52, -.10, .10], [.44, .36, .55], [0, .70, 1.0], [-.44, .36, .55], [-.52, -.10, .10], [0, -.08, .85], [0, .34, 1.3]]); tri = [[0, 1, 6], [1, 2, 7, 6], [2, 3, 7], [3, 4, 7], [4, 5, 6, 7], [5, 0, 6]]
    x = .02; row = 0
    while x < LEN - .06:
        r = float(radius(x)); size = np.clip(r * .34, .012, .098); belly = 2.18; count = max(7, int(round(2 * belly * r / size / .92)))
        for j in range(count):
            t = -belly + (j + (.5 if row % 2 else 0) + .25) * 2 * belly / count; w = 2 * belly * r / count * 1.14; h = size * 1.28; back = math.cos(t)
            q = shape * [w, h, size * (.24 + .16 * max(0, back))]; p, n, _ = pose.at(x + q[:, 1], t + q[:, 0] / r, q[:, 2]); side = np.clip((abs(t) - 1.25) / .9, 0, 1)
            c = np.array([.150, .098, .072]) * (1 - side) + np.array([.42, .27, .155]) * side; c = c * rng.uniform(.62, 1.45) * (1 - .35 * max(0, back) ** 2); c = c * [1, rng.uniform(.94, 1.05), rng.uniform(.88, 1.1)]
            o = rng.random(2) * 5; add("scale", p, tri, [shape[f][:, :2] * .16 + o for f in tri], c, x)
        x += size * .80; row += 1
    # belly plates
    x = .03
    while x < LEN - .1:
        r = float(radius(x)); w = np.clip(r * .60, .02, .16); tt = np.linspace(-1, 1, 11); rows = [(-.10, -.012), (.10, .020), (.80, .040), (1.06, .030)]; P = []
        for b, o in rows: P.append(pose.at(x + (b - .22 * tt ** 2) * w, np.pi + tt * 1.02, o * (r / .26) * (1 - .55 * np.abs(tt) ** 4))[0])
        F = [[i * 11 + j, i * 11 + j + 1, i * 11 + j + 12, i * 11 + j + 11] for i in range(3) for j in range(10)]; o = rng.random(2) * 5; c = np.array([.92, .66, .39]) * rng.uniform(.74, 1.16)
        add("scale", np.concatenate(P), F, [np.array([[f // 11 * .10, f % 11 * .055] for f in q]) + o for q in F], c, x); x += w
    # thorns along the back
    def thorn(base, n, lean, L, w, s, part=0, tint=(.24, .175, .125)):
        n, lean = unit(n), unit(lean); side = unit(np.cross(n, lean)); P = []; rings = 6
        for i in range(rings):
            f = i / (rings - 1); c = base + n * L * (f * .9 - .10) + lean * L * .75 * f ** 1.8; rr = w * (1 - f) ** .8 + .0006
            for j in range(6): a = j * np.pi / 3; P.append(c + (side * math.cos(a) * .72 + lean * math.sin(a) * 1.25) * rr)
        F = [[i * 6 + j, i * 6 + (j + 1) % 6, (i + 1) * 6 + (j + 1) % 6, (i + 1) * 6 + j] for i in range(rings - 1) for j in range(6)]
        for i in range(rings - 1): K.add("scale", P[i * 6:i * 6 + 12], [[j, (j + 1) % 6, 6 + (j + 1) % 6, 6 + j] for j in range(6)], [np.array([[j * .05, 0], [j * .05 + .05, 0], [j * .05 + .05, .1], [j * .05, .1]]) for j in range(6)], np.array(tint) * (.6 + 1.9 * i / rings)); S.append(("scale", np.full(12, s), part))
    x = .10
    while x < LEN - 1.6:
        r = float(radius(x)); L = r * (.86 if x < 2.0 else .66) * rng.uniform(.75, 1.2) * np.interp(x, [0, .5, 8, 9], [.62, 1, .8, .3]); p, n, T = pose.at(np.array([x]), np.array([rng.uniform(-.07, .07)]), -.01); thorn(p[0], n[0], T[0], L, r * .19, x)
        if x < 2.5:
            for t in (-.62, .62, -1.15, 1.15): p, n, T = pose.at(np.array([x + .06]), np.array([t + rng.uniform(-.1, .1)]), -.01); thorn(p[0], n[0] * .55 + T[0] * .45, T[0], L * (.85 if abs(t) < 1 else .62) * rng.uniform(.8, 1.15), r * .19, x)
        x += np.interp(x, [0, 2.2, 2.6], [.125, .16, .36])
    # ---- head
    o, T, U, R = [a[0] for a in pose.frame(np.array([0.]))]; fwd = -T; 
    if not pose.rest: fwd = unit(fwd + np.array([-.55, 0, .10])); U = unit(U - fwd * (U @ fwd)); R = np.cross(-fwd, U)
    def loft(prof, mat, tint, part, turn=0, inner=False, seg=30, rows=34):
        """prof: columns along the head: position, half width, top, bottom, corner roundness."""
        prof = np.array(prof, float); f = np.linspace(prof[0, 0], prof[-1, 0], rows); c = [CubicSpline(prof[:, 0], prof[:, i])(f) for i in range(1, 5)]; ca, sa = math.cos(turn), math.sin(turn); P = []
        for i in range(rows):
            for j in range(seg):
                a = 2 * np.pi * j / seg; e = c[3][i]; y = c[0][i] * np.sign(math.cos(a)) * abs(math.cos(a)) ** e; z0 = math.sin(a); z = (c[1][i] if z0 > 0 else -c[2][i]) * abs(z0) ** e; X_, z = f[i] * ca + z * sa, -f[i] * sa + z * ca; P.append(o + (fwd * (X_ * .78 + .015) + U * (z * 1.28 + .02) + R * y * 1.12) * HEAD)
        F = [[i * seg + j, (i + 1) * seg + j, (i + 1) * seg + (j + 1) % seg, i * seg + (j + 1) % seg] for i in range(rows - 1) for j in range(seg)]; F += [list(range(seg))[::-1], [(rows - 1) * seg + j for j in range(seg)]]; F = [q[::-1] for q in F]
        P = np.array(P); 
        for (sel, tt) in tint: q = [g for g in F if sel(np.mean([(i % seg) for i in g if True]) / seg)]; K.add(mat, P, q, [np.array([[(i // seg) * .035, (i % seg) * .045] for i in g]) for g in q], tt); S.append((mat, np.full(len(P), -1. if part else 0.), part))
        return f, c, (ca, sa)
    top = [(-.12, .150, .135, .10, .95), (.05, .205, .165, .045, .9), (.20, .235, .172, .02, .82), (.36, .190, .145, .012, .8), (.52, .152, .112, .014, .78), (.64, .128, .094, .020, .78), (.715, .084, .058, .014, .85)]
    low = [(-.10, .140, .02, .125, .95), (.05, .195, .012, .095, .9), (.20, .215, .010, .080, .82), (.36, .165, .008, .066, .8), (.52, .118, .008, .052, .8), (.64, .078, .008, .036, .85), (.69, .040, .006, .018, .9)]
    drop = math.radians(jaw); back = lambda a: a < .5; belly = lambda a: a >= .5
    loft(top, "skin", [(back, (.34, .235, .15)), (belly, (.62, .16, .14))], 0); loft(low, "skin", [(back, (.62, .16, .14)), (belly, (.72, .50, .28))], 1, drop)
    H = lambda x, y, z: o + (fwd * (x * .78 + .015) + U * (z * 1.28 + .02) + R * y * 1.12) * HEAD; ca, sa = math.cos(drop), math.sin(drop); Jw = lambda x, y, z: H(x * ca + z * sa, y, -x * sa + z * ca)
    TT = np.array(top); tw, tz = CubicSpline(TT[:, 0], TT[:, 1]), CubicSpline(TT[:, 0], TT[:, 2]); LL = np.array(low); lw = CubicSpline(LL[:, 0], LL[:, 1])
    # plates over the skull, larger toward the back
    for i in range(11):
        fx = .62 - i * .066; n = 5 + i // 2
        for j in range(n):
            a = (j + .5 + (.5 if i % 2 else 0) - n / 2) / n * 2.5
            if abs(a) > 1.28: continue
            sz = .042 + .0042 * i; c = np.array([.17, .115, .08]) * rng.uniform(.7, 1.4); P = []
            for q in shape: aa = a + q[0] * 2.2 / n; xx = fx - q[1] * sz * 1.7; P.append(H(xx, tw(xx) * math.sin(aa) ** 1 * 1.02, max(.0, math.cos(aa)) ** .82 * tz(xx) + (.004 + q[2] * sz * .36)))
            K.add("scale", P, tri, [shape[f][:, :2] * .16 + i for f in tri], c); S.append(("scale", np.zeros(8), 0))
    for s in (-1, 1):
        for i in range(5): fx = .36 - i * .09; thorn(H(fx, s * tw(fx) * (.60 + .03 * i), tz(fx) * .80), U * .55 + R * s * .5, -fwd, .06 + .035 * i, .017 + .004 * i, 0.)            # brow to crown
        for i in range(4): fx = .16 - i * .08; thorn(H(fx, s * tw(max(-.12, fx)) * .95, .05 - .012 * i), R * s * .75 + U * .1, -fwd, .10 + .03 * i, .024, 0.)                    # cheek
        for i in range(3): thorn(H(.70 - i * .05, s * .022, .045 + i * .012), U, -fwd, .035, .010, 0.)
        # eye under a heavy brow
        e = H(.365, s * .160, .090); n = unit(R * s * .86 + fwd * .22 + U * .28)
        for rad, mat, push in ((.046, "eye", 0), (.0, "", 0)):
            if mat:
                k1, k2 = 10, 16; P = []; t1 = unit(np.cross(n, U)); t2 = np.cross(t1, n)
                for a in range(k1 + 1): 
                    al = a / k1 * 1.5
                    for b in range(k2): be = b * 2 * np.pi / k2; P.append(e + (n * math.cos(al) + (t1 * math.cos(be) + t2 * math.sin(be)) * math.sin(al)) * rad)
                F = [[a * k2 + b, (a + 1) * k2 + b, (a + 1) * k2 + (b + 1) % k2, a * k2 + (b + 1) % k2] for a in range(k1) for b in range(k2)]
                if s < 0: pass
                K.add("eye", P, F, [np.zeros((4, 2))] * len(F)); S.append(("eye", np.zeros(len(P)), 0)); K.beam("pupil", e + n * .0452 - t2 * .028, e + n * .0452 + t2 * .028, .011, .004, n, bevel=0, jitter=0); S.append(("pupil", np.zeros(24), 0))
        for (a0, z0), (a1, z1), w in (((.44, .098), (.355, .130), .030), ((.355, .130), (.27, .118), .034), ((.43, .050), (.31, .045), .020)): K.beam("skin", H(a0, s * .150, z0), H(a1, s * .176, z1), w, .040, U, bevel=.011, tint=(.19, .13, .09)); S.append(("skin", np.zeros(24), 0))
        # teeth
        for i, fx in enumerate((.655, .60, .53, .47, .41, .35, .29, .23)): L = (.150, .06, .115, .045, .040, .036, .034, .03)[i]; thorn(H(fx, s * tw(fx) * .84, -.006), -U, -fwd, L, .0125 + .035 * L, 0., 0, (1.5, 1.32, 1.0))
        for i, fx in enumerate((.63, .58, .52, .46, .40, .34, .28, .22)): L = (.085, .045, .062, .038, .036, .034, .03, .03)[i]; b = Jw(fx, s * lw(fx) * .84, .008); thorn(b, U * ca + fwd * sa, -fwd, L, .010 + .035 * L, -1., 1, (1.5, 1.32, 1.0))
    # tongue
    q = CubicSpline([0, .3, .6, 1], [Jw(.10, 0, .03), Jw(.42, 0, .05), Jw(.66, .01, .035), Jw(.80, .035, -.17)])(np.linspace(0, 1, 26)); P = []
    for i, c in enumerate(q):
        w = .042 * (1 - (i / 25) ** 2.2) + .003; d = unit(q[min(i + 1, 25)] - q[max(i - 1, 0)]); u = unit(np.cross(d, R))
        for j in range(8): a = j * np.pi / 4; P.append(c + R * math.cos(a) * w + u * math.sin(a) * w * .42)
    F = [[i * 8 + j, i * 8 + (j + 1) % 8, (i + 1) * 8 + (j + 1) % 8, (i + 1) * 8 + j] for i in range(25) for j in range(8)]; K.add("tongue", P, F, [np.zeros((4, 2))] * len(F)); S.append(("tongue", np.full(len(P), -1.), 1))
    return K, S

reset(); T_ = lambda n, **k: textured("lb_" + n, f"{TEX}/lb_{n}", **k)
M = dict(scale=T_("scale", colour=(1.0, 1.0, 1.0)), skin=T_("skin"), eye=plain("lb_serpent_eye", (.95, .22, .01), .12, glow=.5), pupil=plain("lb_pupil", (.004, .002, .001), .2), tongue=plain("lb_tongue", (.36, .045, .06), .28))
SM = ("scale", "skin", "eye", "tongue")

# game version: straight, head toward -X, bones every 0.4 m plus a jaw
rest = Pose([(x, 0, .30) for x in np.linspace(0, LEN, 12)], [(0, 0, 1)] * 3); rest.rest = True; K, S = serpent(rest, jaw=0); obs = K.finish("rootcoil", M, SM)
arm = bpy.data.objects.new("Rootcoil", bpy.data.armatures.new("Rootcoil")); bpy.context.collection.objects.link(arm); bpy.context.view_layer.objects.active = arm; bpy.ops.object.mode_set(mode="EDIT"); B = arm.data.edit_bones; NB = 26; step = LEN / NB
root = B.new("root"); root.head, root.tail = (LEN * .45, 0, 0), (LEN * .45, 0, .2); mid = 11; made = {}
for i in range(NB): b = B.new(f"spine_{i:02d}"); a, c = (i * step, 0, .30), ((i + 1) * step, 0, .30); b.head, b.tail = (c, a) if i < mid else (a, c); made[i] = b
for i in range(NB): made[i].parent = root if i in (mid, mid - 1) else made[i + 1] if i < mid else made[i - 1]
h = B.new("head"); h.head, h.tail = (0, 0, .30), (-.65, 0, .32); h.parent = made[0]; j = B.new("jaw"); j.head, j.tail = (.0, 0, .30), (-.6, 0, .28); j.parent = h; bpy.ops.object.mode_set(mode="OBJECT")
bym = {}
for mat, s, part in S: bym.setdefault(mat, []).append((s, np.full(len(s), part)))
for ob in obs:
    mat = ob.name.split("_")[-1]; s = np.concatenate([a for a, _ in bym[mat]]); part = np.concatenate([b for _, b in bym[mat]]); n = len(ob.data.vertices); assert len(s) == n, (mat, len(s), n)
    co = np.empty(n * 3); ob.data.vertices.foreach_get("co", co); xs = co.reshape(-1, 3)[:, 0]; g = {b.name: ob.vertex_groups.new(name=b.name) for b in arm.data.bones}
    hd = (s <= 0) & (xs < .14) if mat != "scale" else (s <= 0); f = np.clip(s / step - .5, 0, NB - 1.001); lo = f.astype(int); w = np.round((f - lo) * 10) / 10
    for part_, name in ((0, "head"), (1, "jaw")): idx = np.nonzero(hd & (part == part_))[0].tolist(); g[name].add(idx, 1, "REPLACE") if idx else None
    for b in range(NB):
        for q in np.unique(w):
            idx = np.nonzero(~hd & (lo == b) & (w == q))[0].tolist()
            if idx: g[f"spine_{b:02d}"].add(idx, 1 - q, "ADD"); g[f"spine_{min(b + 1, NB - 1):02d}"].add(idx, q, "ADD") if q else None
    ob.parent = arm; ob.modifiers.new("Armature", "ARMATURE").object = arm
print("triangles", sum(sum(len(p.vertices) - 2 for p in o.data.polygons) for o in obs)); export(f"{OUT}/rootcoil_serpent.glb", [arm] + obs)
for o in obs + [arm]: bpy.data.objects.remove(o)

pts = [(-.62, 0, 2.02), (-.22, 0, 2.22), (.18, .02, 2.05), (.33, .02, 1.62), (.12, 0, 1.18), (-.16, -.08, .80), (-.22, -.30, .46), (.05, -.62, .29), (.75, -.86, .285), (1.55, -.55, .285), (1.85, .12, .285), (1.45, .78, .285), (.55, 1.0, .285), (-.35, .85, .27), (-.95, .72, .20), (-1.45, .85, .28), (-1.72, .92, .62), (-2.02, .95, .86)]
pose = Pose(pts, ([0, .05, .09, .13, .18, .23, .28, .34, .40, 1], [(0, .1, 1), (.25, .2, 1), (.9, .4, .5), (1, .62, 0), (1, .75, .3), (.9, .85, .5), (.5, .8, .8), (.1, .35, 1), (0, 0, 1), (0, 0, 1)])); pose.rest = False
K, S = serpent(pose); K.finish("posed", M, SM)
E_ = Kit(3); E_.quad("ground", [(-9, -7, 0), (9, -7, 0), (9, 12, 0), (-9, 12, 0)], 3, (.55, .50, .36)); M["ground"] = T_("stone", colour=(.42, .44, .26)); M["wall"] = plain("bg", (.035, .06, .035), 1); E_.quad("wall", [(-14, 11, -1), (14, 11, -1), (14, 11, 12), (-14, 11, 12)]); E_.finish("set", M)
shoot(f"{OUT}/rootcoil_serpent.png", (-.75, -6.3, 1.75), (-.05, 0, 1.12), lens=52, size=(1000, 745) if QUICK else (1400, 1044), samples=28 if QUICK else 64, sun=(52, 0, -38), sun_power=5.2, sun_colour=(1, .88, .68), sky=(.55, .68, .70), sky_power=.75, exposure=.35)
