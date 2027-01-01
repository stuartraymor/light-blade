"""Tools for building Light Blade's monsters: painted, rigged bodies made of shaped tubes, shells and spikes, and a misty forest to show them in."""
import math, os, sys
import numpy as np
import bpy
from lbkit import *
from dresskit import n3
from mathutils import Matrix, Vector
A = np.array
def ease(x, a, b): t = np.clip((np.asarray(x, float) - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def curve(pts, n):
    from scipy.interpolate import CubicSpline
    p = A(pts, float); p = p[np.r_[True, np.linalg.norm(np.diff(p, axis=0), axis=1) > 1e-6]]; p = p if len(p) > 1 else np.stack([p[0], p[0] + [0, 0, .01]]); d = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]; return CubicSpline(d / d[-1], p)(np.linspace(0, 1, n)) if len(p) > 2 else p[0] + (p[1] - p[0]) * np.linspace(0, 1, n)[:, None]
def frames(P, up=(0, 0, 1)):
    T = np.gradient(P, axis=0); T /= np.linalg.norm(T, axis=1, keepdims=True) + 1e-9; U = np.empty_like(P); u = A(up, float)
    if abs(T[0] @ u) > .95: u = A([0, 1., .1])
    for i, t in enumerate(T): u = u - t * (u @ t); u /= np.linalg.norm(u) + 1e-9; U[i] = u
    return T, U, np.cross(T, U)
class Beast:
    def __init__(s, name, seed=1): s.name = name; s.rng = np.random.default_rng(seed); s.g = {}; s.bones = {}; s.off = seed * 7.3
    def bone(s, name, head, tail, parent=None): s.bones[name] = (A(head, float), A(tail, float), parent); return name
    def add(s, mat, bone, v, f, col, grain=.35, freq=9.):
        """bone: a name, or a dict of name -> weight array. col: one colour or one for each point."""
        v = np.asarray(v, float); c = np.broadcast_to(np.asarray(col, float), (len(v), 3)).copy()
        if grain: c *= np.clip(1 + grain * .55 * n3(v + s.off, freq) + grain * .40 * n3(v + s.off, freq * 3.1, 5), .25, 2)[:, None]
        q = s.g.setdefault(mat, dict(v=[], f=[], c=[], w={}, n=0)); o = q["n"]
        for b, w in ({bone: np.ones(len(v))} if isinstance(bone, str) else bone).items(): q["w"].setdefault(b, []).append((o, np.broadcast_to(w, len(v))))
        q["v"].append(v); q["c"].append(c); q["f"] += [[o + int(i) for i in x] for x in f]; q["n"] += len(v)
    def tube(s, mat, bone, pts, rad, col, k=12, n=None, up=(0, 0, 1), rough=0., freq=9., shape=None, tipcol=None, smoothpath=True, grain=.35):
        """A swept body. rad: radii along it, or pairs (side, up). shape(angle, t) scales the section. Returns points, side and up directions."""
        n = n or max(len(rad), 10); P = curve(pts, n); r = A(rad, float); r = r[:, None].repeat(2, 1) if r.ndim == 1 else r; t = np.linspace(0, 1, n); tr = np.linspace(0, 1, len(r)); from scipy.interpolate import PchipInterpolator as PI; R = np.stack([PI(tr, r[:, i])(t) for i in (0, 1)], 1); T, U, S = frames(P, up); a = np.arange(k) * 2 * np.pi / k; m = np.ones((n, k)) if shape is None else shape(a[None], t[:, None]) * np.ones((n, k)); D = S[:, None] * (np.cos(a)[None] * R[:, :1])[..., None] + U[:, None] * (np.sin(a)[None] * R[:, 1:])[..., None]; v = P[:, None] + D * m[..., None]; q = v.reshape(-1, 3); nz = 0
        if rough: nz = n3(q + s.off, freq); q = q + (D / (np.linalg.norm(D, axis=2, keepdims=True) + 1e-9)).reshape(-1, 3) * (nz * rough)[:, None]
        c = np.asarray(col, float); tt = np.repeat(t, k)[:, None]; cc = (c * (1 - tt) + np.asarray(tipcol, float) * tt if tipcol is not None else c * np.ones((len(q), 1))) * np.clip(1 + .35 * nz, .4, 1.6)[:, None] if rough else (c * (1 - tt) + np.asarray(tipcol, float) * tt if tipcol is not None else np.broadcast_to(c, (len(q), 3)))
        cc = cc * (1 + .22 * np.clip(np.sin(np.tile(a, n)), -1, 1))[:, None]          # a little darker below
        f = [[i * k + j, (i + 1) * k + j, (i + 1) * k + (j + 1) % k, i * k + (j + 1) % k] for i in range(n - 1) for j in range(k)] + [list(range(k)), [(n - 1) * k + j for j in range(k)][::-1]]
        if isinstance(bone, (list, tuple)): pos = np.repeat(t, k) * (len(bone) - 1); bone = {b: np.clip(1 - np.abs(pos - i), 0, 1) for i, b in enumerate(bone)}
        s.add(mat, bone, q, f, cc, grain, freq); return P, S, U, R
    def ball(s, mat, bone, c, r, col, k=24, n=14, rough=0., freq=9., M=None, power=1., paint=None, grain=.35, top=None):
        th, ph = np.linspace(0, np.pi, n), np.arange(k) * 2 * np.pi / k; d = np.stack([np.outer(np.sin(th), np.cos(ph)), np.outer(np.sin(th), np.sin(ph)), np.outer(np.cos(th), np.ones(k))], -1).reshape(-1, 3); q = np.sign(d) * np.abs(d) ** power * np.broadcast_to(r, 3); q = q if M is None else q @ np.asarray(M).T; v = q + A(c, float); nz = n3(v + s.off, freq) if rough else 0 * v[:, 0]; v = v + d * (nz * rough)[:, None]; cc = np.asarray(col, float) * np.clip(1 + .35 * nz, .4, 1.6)[:, None] * (1 + .25 * d[:, 2:])
        if paint is not None: cc = paint(d, cc)
        f = [[i * k + j, (i + 1) * k + j, (i + 1) * k + (j + 1) % k, i * k + (j + 1) % k] for i in range(n - 1) for j in range(k)]; s.add(mat, bone, v, f, cc, grain, freq); return v
    def spike(s, mat, bone, base, d, length, rad, col, tip=None, bend=(0, 0, 0), k=7, n=6, flat=1., up=(0, 0, 1)):
        base, d = A(base, float), unit(d); t = np.linspace(0, 1, n)[:, None]; P = base - d * rad * .5 + d * length * t + A(bend, float) * length * t ** 2; r = rad * (1 - t[:, 0]) ** .85 + rad * .015; s.tube(mat, bone, P, np.stack([r, r * flat], 1), col, k, n, up, tipcol=tip if tip is not None else np.asarray(col) * 1.7, grain=.25, freq=14)
    def finish(s, mats, smooth=True):
        arm = None
        if s.bones:
            ad = bpy.data.armatures.new(s.name + "_rig"); arm = bpy.data.objects.new(s.name + "_rig", ad); bpy.context.collection.objects.link(arm); bpy.context.view_layer.objects.active = arm; bpy.ops.object.mode_set(mode="EDIT")
            for b, (h, t, p) in s.bones.items(): e = ad.edit_bones.new(b); e.head, e.tail = h, t if np.linalg.norm(t - h) > 1e-4 else t + [0, 0, .05]; e.parent = ad.edit_bones[p] if p else None
            bpy.ops.object.mode_set(mode="OBJECT")
        out = []
        for m, q in s.g.items():
            v = np.concatenate(q["v"]); me = bpy.data.meshes.new(f"{s.name}_{m}"); me.from_pydata(v.tolist(), [], q["f"]); me.color_attributes.new("Col", "FLOAT_COLOR", "POINT").data.foreach_set("color", np.c_[np.clip(np.concatenate(q["c"]), 0, 1), np.ones(len(v))].astype("f4").ravel()); me.materials.append(mats[m]); me.shade_smooth(); ob = bpy.data.objects.new(f"{s.name}_{m}", me); bpy.context.collection.objects.link(ob); out.append(ob)
            if arm:
                for b, parts in q["w"].items():
                    vg = ob.vertex_groups.new(name=b)
                    for o, w in parts:
                        w = np.round(w, 2)
                        for x in np.unique(w[w > 0]): vg.add((np.nonzero(w == x)[0] + o).tolist(), float(x), "REPLACE")
                ob.parent = arm; ob.modifiers.new("Armature", "ARMATURE").object = arm
        s.arm, s.obs = arm, out; s.tris = sum(sum(len(p.vertices) - 2 for p in o.data.polygons) for o in out); return s
    def save(s, path):
        """Export with the painted colour wired straight in; otherwise glTF writes a white colour first and engines show white."""
        keep = []
        for o in s.obs:
            m = o.data.materials[0]; keep.append((o, m)); B = m.node_tree.nodes["Principled BSDF"]; g = lambda k: B.inputs[k].default_value; q = painted("tmp", g("Roughness"), g("Specular IOR Level"), 0, metal=g("Metallic"), glow=g("Emission Strength") if B.inputs["Emission Color"].links else 0); nm = m.name; m.name = nm + "_preview"; q.name = nm; o.data.materials[0] = q
        export(path, s.obs + ([s.arm] if s.arm else []))
        for o, m in keep: q = o.data.materials[0]; nm = q.name; o.data.materials[0] = m; bpy.data.materials.remove(q); m.name = nm
    def place(s, loc, yaw=0, scale=1., tilt=(0, 0)):
        M = Matrix.Translation(loc) @ Matrix.Rotation(math.radians(yaw), 4, "Z") @ Matrix.Rotation(math.radians(tilt[0]), 4, "X") @ Matrix.Rotation(math.radians(tilt[1]), 4, "Y") @ Matrix.Scale(scale, 4)
        for o in ([s.arm] if s.arm else s.obs): o.matrix_world = M
        return s
def painted(name, rough=.5, spec=.4, bump=.5, scale=26, glow=0., sss=0., metal=0., alpha=1., ridge=0, along=2):
    m = bpy.data.materials.new("lbm_" + name); m.use_nodes = True; N, L = m.node_tree.nodes, m.node_tree.links; B = N["Principled BSDF"]; v = N.new("ShaderNodeVertexColor"); v.layer_name = "Col"; L.new(v.outputs[0], B.inputs["Base Color"]); B.inputs["Roughness"].default_value = rough; B.inputs["Specular IOR Level"].default_value = spec; B.inputs["Metallic"].default_value = metal; B.inputs["Alpha"].default_value = alpha
    if sss: B.inputs["Subsurface Weight"].default_value = sss; B.inputs["Subsurface Radius"].default_value = (.05, .02, .01)
    if glow: L.new(v.outputs[0], B.inputs["Emission Color"]); B.inputs["Emission Strength"].default_value = glow
    if bump:
        tc = N.new("ShaderNodeTexCoord"); b0 = None
        for sc, st in ((scale, bump), (scale * 4.7, bump * .55)): t = N.new("ShaderNodeTexNoise"); t.inputs["Scale"].default_value = sc; t.inputs["Detail"].default_value = 6; L.new(tc.outputs["Object"], t.inputs[0]); b = N.new("ShaderNodeBump"); b.inputs["Strength"].default_value = st; b.inputs["Distance"].default_value = .5 / sc; L.new(t.outputs[0], b.inputs["Height"]); (L.new(b0.outputs[0], b.inputs["Normal"]) if b0 else None); b0 = b
        L.new(b0.outputs[0], B.inputs["Normal"])
        last = v.outputs[0]                          # worn, blotchy colour at three sizes, darkest in the pits
        for sc, lo, hi, a_, b_ in ((scale * .22, .30, .70, .45, 1.45), (scale * 1.1, .32, .62, .38, 1.30), (scale * 5, .30, .66, .55, 1.25)):
            t = N.new("ShaderNodeTexNoise"); t.inputs["Scale"].default_value = sc; t.inputs["Detail"].default_value = 8; t.inputs["Roughness"].default_value = .62; L.new(tc.outputs["Object"], t.inputs[0]); mr = N.new("ShaderNodeMapRange"); mr.inputs[1].default_value, mr.inputs[2].default_value, mr.inputs[3].default_value, mr.inputs[4].default_value = lo, hi, a_, b_; L.new(t.outputs[0], mr.inputs[0]); mu = N.new("ShaderNodeVectorMath"); mu.operation = "SCALE"; L.new(last, mu.inputs[0]); L.new(mr.outputs[0], mu.inputs["Scale"]); last = mu.outputs[0]
        if ridge:                                    # long cracks running up the trunk
            mp = N.new("ShaderNodeMapping"); mp.inputs["Scale"].default_value = tuple(.13 if i == along else 1 for i in range(3)); L.new(tc.outputs["Object"], mp.inputs[0]); t = N.new("ShaderNodeTexVoronoi"); t.feature = "DISTANCE_TO_EDGE"; t.inputs["Scale"].default_value = ridge; wn = N.new("ShaderNodeTexNoise"); wn.inputs["Scale"].default_value = 3; L.new(mp.outputs[0], wn.inputs[0]); ad = N.new("ShaderNodeMixRGB"); ad.inputs[0].default_value = .12; L.new(mp.outputs[0], ad.inputs[1]); L.new(wn.outputs[1], ad.inputs[2]); L.new(ad.outputs[0], t.inputs[0]); mr = N.new("ShaderNodeMapRange"); mr.inputs[2].default_value = .16; mr.inputs[3].default_value = .30; mr.inputs[4].default_value = 1.15; L.new(t.outputs[0], mr.inputs[0]); mu = N.new("ShaderNodeVectorMath"); mu.operation = "SCALE"; L.new(last, mu.inputs[0]); L.new(mr.outputs[0], mu.inputs["Scale"]); last = mu.outputs[0]; b = N.new("ShaderNodeBump"); b.inputs["Strength"].default_value = .9; b.inputs["Distance"].default_value = .09; L.new(mr.outputs[0], b.inputs["Height"]); L.new(b0.outputs[0], b.inputs["Normal"]); L.new(b.outputs[0], B.inputs["Normal"])
        L.new(last, B.inputs["Base Color"])
    return m
def monster_materials(): return dict(chitin=painted("chitin", .36, .5, .55, 18), hide=painted("hide", .62, .35, .8, 24), bone=painted("bone", .55, .4, .5, 20), bark=painted("bark", .85, .25, 1., 12), wet=painted("wet", .16, .6, .3, 16, sss=.1), hair=painted("hair", .55, .35, 0), eye=painted("eye", .08, .8, 0, glow=.9), glow=painted("glow", .4, .3, 0, glow=4.), egg=painted("egg", .12, .7, 0, glow=.22), web=painted("web", .5, .4, 0, glow=.05), wing=painted("wing", .6, .3, .6, 14, sss=.25), scale=painted("scale", .42, .45, .5, 30))
# ---------------- the forest around them
def forest(seed=1, fog=(.10, .19, .19), dist=17., logs=(), span=(-9, 9), sunside=1, pool=None, mush=26, trees=60, near=()):
    r = np.random.default_rng(seed); F = Beast("forest", seed); W = {}
    gx, gy = np.linspace(-26, 26, 210), np.linspace(-9, 45, 220); X, Y = np.meshgrid(gx, gy); gz = lambda x, y: .16 * n3(np.stack([x, y, 0 * x], -1).reshape(-1, 3), .42).reshape(np.shape(x)) + .05 * n3(np.stack([x, y, 0 * x], -1).reshape(-1, 3), 1.9, 3).reshape(np.shape(x)) + .022 * np.maximum(np.abs(x) - 5, 0) ** 1.6
    Zg = gz(X, Y); 
    if pool: Zg = Zg - .34 * np.exp(-(((X - pool[0] - 1.3 * np.sin(Y * .55)) / pool[2]) ** 2) - np.maximum(0, (pool[1] - Y)) * 0)
    v = np.stack([X, Y, Zg], -1).reshape(-1, 3); a = n3(v, .8, 9); b = n3(v, 3.5, 2); c = A([.050, .036, .022]) * (1 + .5 * b)[:, None]; w = np.clip(a * .8 + .25 + .3 * b, 0, 1)[:, None] * (.35 if pool else .75); c = c * (1 - w) + A([.045, .068, .016]) * w; f = [[i * 210 + j, i * 210 + j + 1, (i + 1) * 210 + j + 1, (i + 1) * 210 + j] for i in range(219) for j in range(209)]; F.add("soil", "x", v, f, c, .5, 5.)
    if pool: F.add("water", "x", [(-26, -9, -.17), (26, -9, -.17), (26, 45, -.17), (-26, 45, -.17)], [[0, 1, 2, 3]], (.018, .035, .034), 0)
    bk = A([.070, .050, .034]); ms = A([.050, .080, .016])
    def mossy(P, rad, n, k=16, rough=.06, up=(0, 0, 1), shape=None):
        dv = np.abs(A(P[-1], float) - A(P[0], float)); mt = "bark" if dv[2] >= max(dv[0], dv[1]) else "log"; F.tube(mt, "x", P, rad, bk, k, n, up, rough, 3.2, shape); q = F.g[mt]; v, c = q["v"][-1], q["c"][-1]; cen = np.repeat(v.reshape(-1, k, 3).mean(1), k, 0); d = v - cen; d /= np.linalg.norm(d, axis=1, keepdims=True) + 1e-9; w = np.clip(d[:, 2] * 1.1 + .55 * n3(v, 1.7, 4) - .15, 0, 1)[:, None]; q["c"][-1] = c * (1 - w) + ms * (1 + .5 * n3(v, 12)[:, None]) * w
    def tree(x, y, rad, h=13., lean=0., arms=3, roots=6):
        z = float(gz(A([x]), A([y]))[0]); ph = r.uniform(0, 6.28); P = [(x, y, z - .3), (x + lean * .3 + r.normal(0, .1), y, z + h * .3), (x + lean + r.normal(0, .2), y + r.normal(0, .3), z + h * .7), (x + lean * 1.6, y, z + h)]; mossy(P, [rad * 1.9, rad * 1.15, rad, rad * .92, rad * .8, rad * .6], 34, 22, rad * .16, shape=lambda a, t: 1 + (.10 + .22 * np.exp(-t * 9)) * np.cos(a * 5 + ph) + .05 * np.sin(a * 9 + t * 11))
        for i in range(roots): a = ph + i * 6.28 / roots + r.normal(0, .25); L = rad * r.uniform(2.2, 5); d = A([math.cos(a), math.sin(a), 0]); s_ = A([-d[1], d[0], 0]) * r.normal(0, .5); mossy([A([x, y, z + rad * 1.5]) + d * rad * .7, A([x, y, z + rad * .5]) + d * (rad + L * .3), A([x, y, z + .10]) + d * (rad + L * .7) + s_ * .5, A([x, y, z - .12]) + d * (rad + L) + s_], [rad * .42, rad * .34, rad * .2, rad * .06], 12, 9, rad * .05)
        for i in range(arms):
            a = r.uniform(-.7, .7) + (0 if r.random() < .5 else math.pi); z0 = z + h * r.uniform(.30, .62); L = r.uniform(2.2, 5) * min(1.4, rad * 2.4); d = A([math.cos(a), math.sin(a) * .5, r.uniform(.15, .6)]); q = [A([x + lean * .5, y, z0]), A([x + lean * .5, y, z0]) + d * L * .35 + r.normal(0, .1, 3), A([x + lean * .5, y, z0]) + d * L * .7 + r.normal(0, .25, 3) - [0, 0, .1], A([x + lean * .5, y, z0]) + d * L + r.normal(0, .3, 3)]; mossy(q, [rad * .42, rad * .30, rad * .18, rad * .04], 16, 9, rad * .05)
            for j in range(5): t = r.uniform(.3, .95); p = A(q[1]) * (1 - t) + A(q[3]) * t; l = r.uniform(.3, 1.1); F.add("leaf", "x", [p + [-.03, 0, 0], p + [.03, 0, 0], p + [.02, 0, -l * .7], p + [0, 0, -l], p + [-.02, 0, -l * .7]], [[0, 1, 2, 3, 4]], ms * .9)
            for j in range(70 if y < 14 else 24): p = A(q[2]) * r.random() + A(q[3]) * 1. - A(q[2]) * r.random() * .15 if False else A(q[2]) + (A(q[3]) - A(q[2])) * r.uniform(-.2, 1.3) + r.normal(0, .5, 3) * [1, .8, .55]; u = unit(r.normal(0, 1, 3) * [1, 1, .4]); v_ = unit(np.cross(u, r.normal(0, 1, 3))); l = r.uniform(.10, .24); F.add("leaf", "x", [p, p + u * l * .5 + v_ * l * .28, p + u * l, p + u * l * .5 - v_ * l * .28], [[0, 1, 2, 3]], A([.030, .055, .018]) * r.uniform(.6, 1.5), 0)
    for q in near: tree(*q)
    for i in range(trees): y = 5 + 32 * r.random() ** .8; x = r.uniform(-1, 1) * (6 + y * .55); (abs(x) > 2.2 or y > 13) and tree(x, y, r.uniform(.22, .62) * (1 if y > 10 else .9), 14, r.normal(0, .8), 2, 4)
    for P, rad in logs: mossy(P, rad, 30, 18, .07, shape=lambda a, t: 1 + .08 * np.cos(a * 6 + 1))
    for i in range(mush):
        x, y = r.uniform(*span), r.uniform(1.5, 9); z = float(gz(A([x]), A([y]))[0])
        for j in range(r.integers(1, 4)): p = A([x + r.normal(0, .16), y + r.normal(0, .12), z]); h = r.uniform(.10, .30); F.tube("leaf", "x", [p, p + [.02, 0, h]], [h * .09, h * .06], (.35, .55, .50), 7, 5, grain=0); F.ball("mush", "x", p + [.02, 0, h], (h * .42, h * .42, h * .30), (.10, .62, .50), 14, 7, grain=.1)
    V, Q, C = [], [], []
    for i in range(330):                      # ferns and grass
        x, y = r.uniform(span[0] * 1.6, span[1] * 1.6), r.uniform(-2.5, 11); 
        if abs(x) < 3.6 and y < 5 and r.random() < .75: continue
        z = float(gz(A([x]), A([y]))[0]); fern = r.random() < .42
        for j in range(9 if fern else 14):
            a = r.uniform(0, 6.28); d = A([math.cos(a), math.sin(a), 0]); s_ = A([-d[1], d[0], 0]); L = r.uniform(.35, .75) if fern else r.uniform(.1, .3); p = A([x, y, z]); col = A([.030, .062, .018]) * r.uniform(.6, 1.6)
            if not fern: o = len(V); V += [p - s_ * .008, p + s_ * .008, p + d * L * .5 + [0, 0, L]]; C += [col * .7, col * .7, col * 1.5]; Q.append([o, o + 1, o + 2]); continue
            for q in np.linspace(.15, .97, 11):
                c0 = p + d * L * q + [0, 0, L * (1.0 * q - .85 * q * q)]; wd = L * .26 * math.sin(math.pi * min(1, q * .8 + .22))
                for sd in (-1, 1): o = len(V); e = c0 + s_ * sd * wd + d * wd * .35 - [0, 0, wd * .25]; V += [c0 - d * .012, (c0 + e) / 2 - d * .016 * 1.4 + [0, 0, .01], e, (c0 + e) / 2 + d * .022]; C += [col, col * 1.2, col * 1.5, col * 1.2]; Q.append([o, o + 1, o + 2, o + 3])
    F.add("leaf", "x", V, Q, A(C), 0)
    M = dict(soil=painted("soil", .8, .3, 1., 7), log=painted("log", .82, .3, 1., 7, ridge=5.5, along=0), bark=painted("ground_bark", .82, .3, 1., 7, ridge=5.5), leaf=painted("leaf", .6, .3, 0), mush=painted("mushroom", .4, .3, 0, glow=1.6), water=plain("lbm_water", (.012, .022, .022), .06)); F.bones = {}; F.finish(M); F.gz = lambda x, y: float(gz(A([float(x)]), A([float(y)]))[0]); F.fog = (fog, dist); return F
def mist(fog, dist, start=4.):
    for m in bpy.data.materials:
        if not m.node_tree or "Material Output" not in m.node_tree.nodes: continue
        N, L = m.node_tree.nodes, m.node_tree.links; o = N["Material Output"]
        if not o.inputs[0].links: continue
        sk = o.inputs[0].links[0].from_socket; c = N.new("ShaderNodeCameraData"); d = N.new("ShaderNodeMath"); d.operation = "MULTIPLY_ADD"; d.inputs[1].default_value = -1 / dist; d.inputs[2].default_value = start / dist; e = N.new("ShaderNodeMath"); e.operation = "EXPONENT"; u = N.new("ShaderNodeMath"); u.operation = "SUBTRACT"; u.inputs[0].default_value = 1; u.use_clamp = True; em = N.new("ShaderNodeEmission"); em.inputs[0].default_value = (*fog, 1); mx = N.new("ShaderNodeMixShader"); L.new(c.outputs["View Distance"], d.inputs[0]); L.new(d.outputs[0], e.inputs[0]); L.new(e.outputs[0], u.inputs[1]); L.new(u.outputs[0], mx.inputs[0]); L.new(sk, mx.inputs[1]); L.new(em.outputs[0], mx.inputs[2]); L.new(mx.outputs[0], o.inputs[0])
def lamp(p, w, c=(.6, .85, .9), size=1.5, at=None):
    l = bpy.data.lights.new("l", "AREA" if at is not None else "POINT"); l.energy = w; l.color = c
    if at is not None: l.size = size
    else: l.shadow_soft_size = size * .3
    o = bpy.data.objects.new("l", l); o.location = p; o.visible_camera = False
    if at is not None: o.rotation_euler = (Vector(at) - Vector(p)).to_track_quat("-Z", "Y").to_euler()
    bpy.context.collection.objects.link(o)
def glowup(path, thr=.72, amount=.5):
    from PIL import Image; from scipy.ndimage import gaussian_filter
    im = np.asarray(Image.open(path).convert("RGB")).astype(float) / 255; hot = np.clip(im - thr, 0, 1); k = im.shape[1] / 1600; g = sum(gaussian_filter(hot, (s * k, s * k, 0)) * w for s, w in ((5, .5), (22, .5), (70, .6))) * amount; Image.fromarray((np.clip(1 - (1 - im) * (1 - np.clip(g, 0, 1)), 0, 1) * 255).astype("u1")).save(path)
