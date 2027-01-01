"""Hearthhaven blacksmith, realistic, after 'Hearthhaven Villagers'. Usage: build_blacksmith.py <folk_m.glb> <tex> <out> [quick]"""
import sys, os, math
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lbkit import *
from dresskit import *
from toonkit import cone, ball, blend, surface
from scipy.ndimage import gaussian_filter
from scipy.spatial import cKDTree
from PIL import Image
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree
BASE, TEX, OUT = sys.argv[1:4]; QUICK = len(sys.argv) > 4; os.makedirs(OUT, exist_ok=True); reset(); rng = np.random.default_rng(6); A = np.array
# ---------------- cloth textures that tile
cloth_textures(TEX); import bmesh
linen = textured("lb_linen", f"{TEX}/lb_linen", (.84, .82, .78), .8); leather = textured("lb_leather", f"{TEX}/lb_leather", (.46, .56, .62), .7); leather2 = textured("lb_leather_dark", f"{TEX}/lb_leather", (.27, .31, .34), .8); wool = textured("lb_wool", f"{TEX}/lb_linen", (.20, .165, .14), 1.4); steel = plain("lb_steel", (.32, .31, .30), .42, 1); wood = textured("lb_oak", f"{TEX}/lb_oak", (.9, .75, .58), 1); hairm = plain("lb_hair", (.050, .034, .024), .42)
bpy.ops.import_scene.gltf(filepath=BASE); ob = {o.name: o for o in bpy.data.objects}; arm = [o for o in ob.values() if o.type == "ARMATURE"][0]; J = {b.name: A(b.head_local) for b in arm.data.bones}; keep = {"skin", "shirt", "trousers", "boots", "eyes"}
for o in list(bpy.data.objects):
    if o.type == "MESH" and o.name not in keep: bpy.data.objects.remove(o)
# ---------------- shirt, sleeves pushed up; heavy trousers; boots
import bmesh
sh = ob["shirt"]; subdivide(sh, 2); v = get(sh); fl, hd = J["lowerarm_l"], J["hand_l"]; L = hd - fl; mir = np.abs(v[:, 0:1]); vv = np.c_[mir, v[:, 1:]]; t = (vv - fl) @ L / (L @ L); on = vv[:, 0] > .30; nr = normals(sh); b_ = np.clip(1 - ((v[:, 2] - 1.10) / .16) ** 2, 0, 1) * (v[:, 1] < 0) * (np.abs(v[:, 0]) < .2); armw = np.clip((vv[:, 0] - .17) / .08, 0, 1); put(sh, v + nr * (.010 + .010 * armw * np.clip(1 - np.clip(t, 0, 1) * 2, 0, 1) + .022 * b_ + .0052 * folds(v) * (1 - .55 * armw))[:, None])
full_shirt = [get(sh).tolist(), [list(p.vertices) for p in sh.data.polygons]]; bm = bmesh.new(); bm.from_mesh(sh.data); bm.verts.ensure_lookup_table(); [bmesh.ops.smooth_vert(bm, verts=[q for q in bm.verts if abs(q.co.x) > .15], factor=.5, use_axis_x=True, use_axis_y=True, use_axis_z=True) for _ in range(5)]; bmesh.ops.delete(bm, geom=[bm.verts[i] for i in np.nonzero((on & (t > .40)) | (v[:, 2] > 1.545) | ((v[:, 1] < -.02) & (np.abs(v[:, 0]) < np.clip((v[:, 2] - 1.452) * .80, 0, .075))))[0]], context="VERTS"); bm.to_mesh(sh.data); bm.free(); dress(sh, linen, tint=.60, var=.05)
tr = ob["trousers"]; subdivide(tr, 2); v = get(tr); put(tr, v + normals(tr) * (.014 + .0085 * folds(v + 3))[:, None]); dress(tr, wool, tint=.62, var=.05); bo = ob["boots"]; subdivide(bo, 1); v = get(bo); put(bo, v + normals(bo) * (.016 + .0050 * folds(v + 5) * np.clip((v[:, 2] - .06) * 8, 0, 1))[:, None]); dress(bo, leather2, tint=.75, var=.1, scale=3)
src = np.concatenate([get(o) for o in (sh, tr, bo, ob["skin"])]); W = {}
off = 0
for o in (sh, tr, bo, ob["skin"]):
    nm = {q.index: q.name for q in o.vertex_groups}
    for i, q in enumerate(o.data.vertices):
        for e in q.groups: W.setdefault(nm[e.group], {})[off + i] = e.weight
    off += len(o.data.vertices)
KD = cKDTree(src)
def bind(o, bone=None):
    v = get(o)
    if bone: vg = o.vertex_groups.new(name=bone); vg.add(list(range(len(v))), 1., "REPLACE")
    else:
        _, ix = KD.query(v)
        for b, d in W.items():
            hit = [(i, d[j]) for i, j in enumerate(ix) if j in d]
            if hit:
                vg = o.vertex_groups.new(name=b)
                for i, w in hit: vg.add([i], w, "REPLACE")
    o.parent = arm; o.modifiers.new("Armature", "ARMATURE").object = arm; return o
def mesh(name, v, f, mat, bone=None, col=None, **k):
    me = bpy.data.meshes.new(name); me.from_pydata(np.asarray(v).tolist(), [], [list(map(int, q)) for q in f]); o = bpy.data.objects.new(name, me); bpy.context.collection.objects.link(o)
    if col is None: dress(o, mat, **k)
    else: me.color_attributes.new("Col", "FLOAT_COLOR", "POINT").data.foreach_set("color", np.c_[col, np.ones(len(col))].astype("f4").ravel()); me.materials.append(mat); me.shade_smooth()
    return bind(o, bone)
def cloth(name, G, mat, th=.005, bone=None, **k):
    G = A(G, float); r, c = G.shape[:2]; N = np.cross(np.gradient(G, axis=1), np.gradient(G, axis=0)); N /= np.linalg.norm(N, axis=2, keepdims=True) + 1e-9; V = np.concatenate([(G + N * th / 2).reshape(-1, 3), (G - N * th / 2).reshape(-1, 3)]); i = lambda a, b: a * c + b; h = r * c; F = []
    for a in range(r - 1):
        for b in range(c - 1): q = [i(a, b), i(a, b + 1), i(a + 1, b + 1), i(a + 1, b)]; F += [q, [x + h for x in q[::-1]]]
    ring = [i(0, b) for b in range(c)] + [i(a, c - 1) for a in range(1, r)] + [i(r - 1, b) for b in range(c - 2, -1, -1)] + [i(a, 0) for a in range(r - 2, 0, -1)]; F += [[y, x, x + h, y + h] for x, y in zip(ring, ring[1:] + ring[:1])]; return mesh(name, V, F, mat, bone, **k)
# body surface seen from outside, for laying the apron and belts on
def tree(*os_): V, F = [], []; [(F.extend([[len(V) + i for i in p.vertices] for p in o.data.polygons]), V.extend(get(o).tolist())) for o in os_]; return BVHTree.FromPolygons(V, F)
body = BVHTree.FromPolygons(full_shirt[0] + get(tr).tolist(), [f_ for f_ in full_shirt[1] if max(abs(full_shirt[0][i][0]) for i in f_) < .225 or min(full_shirt[0][i][2] for i in f_) > 1.40] + [[len(full_shirt[0]) + i for i in p.vertices] for p in tr.data.polygons])
def hit(ang, z, off, r0=.6):
    d = Vector((math.sin(ang), -math.cos(ang), 0)); h = body.ray_cast(Vector((0, .0, z)) + d * r0, -d); p = A(h[0]) if h[0] is not None else A([0, 0, z]) + A(d) * .15; return p + A(d) * off
def smooth(G, k=1.2): G = A(G, float); return np.stack([gaussian_filter(G[..., i], k, mode="nearest") for i in range(3)], -1)
rows = []                                       # apron: bib, then a skirt to the shins that hangs clear of the legs
for z in np.linspace(1.445, 1.09, 20): w = np.interp(z, [1.09, 1.18, 1.33, 1.445], [1.35, 1.10, .74, .62]); rows.append([hit(a, z, .012) for a in np.linspace(-w, w, 34)])
waist = rows[-1]
ca = np.linspace(.62, 2 * np.pi - .62, 41); cloth('collar', smooth([[hit(a, z, o_, .3) for a in ca] for z, o_ in ((1.515, .008), (1.530, .010), (1.546, .007), (1.548, .001), (1.535, -.004))], (.3, 1.2)), linen, .004, 'spine_03', tint=.55)
for i, z in enumerate(np.linspace(1.07, .40, 30)): f = (i + 1) / 30; rows.append([A(p) * [1 + .22 * f, 1, 0] + [0, -.020 * f - .10 * f * (1 - (j / 33 * 2 - 1) ** 2) * .55 + .013 * f * math.sin(j * .95 + 2 * f), z + .012 * f * math.sin(j * .5)] for j, p in enumerate(waist)])
ap = smooth(rows, (1.0, .8)); ap += (n3(ap.reshape(-1, 3), 24)[:, None] * [0, -.0035, 0]).reshape(ap.shape); cloth("apron", ap, leather, .005, tint=.72, var=.05)
for s in (-1, 1): e = ap[:, 0 if s < 0 else -1]; m = ap[:, 1 if s < 0 else -2]; d = (m - e); d /= np.linalg.norm(d, axis=1, keepdims=True); cloth(f"hem{s}", np.stack([e - d * .003, e + d * .014], 1) + [0, -.0045, 0], leather2, .004, tint=.7)
cloth("hem_top", np.stack([ap[0] + [0, -.0045, .004], ap[1] * .4 + ap[0] * .6 + [0, -.0055, -.008]]), leather2, .004, tint=.7)
cloth('pocket', smooth(ap[7:15, 9:24], .5) + [0, -.007, 0], leather, .005, tint=.80); cloth('pocket_hem', np.stack([ap[7, 9:24], ap[8, 9:24] * .55 + ap[7, 9:24] * .45]) + [0, -.0115, 0], leather2, .004, tint=.8)
for s in (-1, 1):                              # neck straps
    p0 = ap[0, 2 if s < 0 else -3]; P = [p0 + [0, -.008, -.03], p0 + [0, .0, .02]] + [A(body.ray_cast(Vector((s * x, y, 2)), Vector((0, 0, -1)))[0]) + [0, 0, .013] for x, y in zip(np.interp(np.linspace(0, 1, 12), [0, .5, 1], [.108, .112, .085]), np.linspace(-.105, .085, 12))]; P = smooth(np.stack([P, A(P) + [s * .030, 0, 0]], 1), (.6, 0)); cloth(f"strap{s}", P, leather2, .006, tint=.75)
th = np.linspace(0, 2 * np.pi, 73); full = tree(sh, tr, bpy.data.objects["apron"]); body = full
def hoop(z, o_, tilt=0): return A([hit(a, z + tilt * math.sin(a), o_) for a in th])
for nm, z, h, o_, tl in (("belt", 1.075, .052, .007, .012),): B = smooth([hoop(z + h / 2, o_, tl), hoop(z, o_ + .002, tl), hoop(z - h / 2, o_, tl)], (0, 1.5)); cloth(nm, B, leather2, .008, tint=.95, var=.08)
K = Kit(4); c = hit(.12, 1.075, .020)
for a, b in (((-.034, .034), (.034, .034)), ((.034, .034), (.034, -.034)), ((.034, -.034), (-.034, -.034)), ((-.034, -.034), (-.034, .034)), ((0, .0), (.036, 0))): K.beam("s", c + [a[0], 0, a[1]], c + [b[0], 0, b[1]], .008, .008, [0, -1, 0], bevel=.002)
[bind(o, "spine_01") for o in K.finish("buckle", {"s": steel})]
K = Kit(5)                                      # pouch and tongs loop at the hip
p = hit(-.95, 1.0, .035); K.box("l", p, (.105, .055, .125), [[math.cos(-.95), math.sin(-.95), 0], [-math.sin(-.95), math.cos(-.95), 0], [0, 0, 1]], bevel=.018); K.box("d", p + [0, -.006, .038], (.112, .064, .055), [[math.cos(-.95), math.sin(-.95), 0], [-math.sin(-.95), math.cos(-.95), 0], [0, 0, 1]], bevel=.014); [bind(o, "pelvis") for o in K.finish("pouch", {"l": leather, "d": leather2}, smooth=("l", "d"))]
# ---------------- skin: painted by where it is
skinm = bpy.data.materials.new("lb_face"); skinm.use_nodes = True; N, L_ = skinm.node_tree.nodes, skinm.node_tree.links; B = N["Principled BSDF"]; vc = N.new("ShaderNodeVertexColor"); vc.layer_name = "Col"; L_.new(vc.outputs[0], B.inputs["Base Color"]); B.inputs["Roughness"].default_value = .47; B.inputs["Subsurface Weight"].default_value = .12; B.inputs["Subsurface Radius"].default_value = (.010, .004, .002); B.inputs["Specular IOR Level"].default_value = .38
tn = N.new("ShaderNodeTexNoise"); tn.inputs["Scale"].default_value = 420; tn.inputs["Detail"].default_value = 3; tc = N.new("ShaderNodeTexCoord"); L_.new(tc.outputs["Object"], tn.inputs[0]); bp = N.new("ShaderNodeBump"); bp.inputs["Strength"].default_value = .28; bp.inputs["Distance"].default_value = .0012; L_.new(tn.outputs[0], bp.inputs["Height"]); L_.new(bp.outputs[0], B.inputs["Normal"])
beardmask = lambda v: np.clip((1.606 - .30 * np.clip(-v[:, 1] - .125, 0, 1) * 0 + .55 * np.clip(np.abs(v[:, 0]) - .042, 0, .03) - v[:, 2]) / .007, 0, 1) * np.clip((v[:, 2] - 1.533 - .16 * np.clip(v[:, 1] + .10, 0, .1)) / .008, 0, 1) * (v[:, 1] < -.050) * (1 - np.exp(-((v[:, 2] - 1.5885) / .0068) ** 4 - (v[:, 0] / .026) ** 4) * (v[:, 1] < -.13))
def scalpmask(v): side = np.abs(v[:, 0]) > .055; line = np.where(v[:, 1] < -.10, 1.716, np.where(v[:, 1] < -.062, 1.70 - .9 * (v[:, 1] + .10), np.where(v[:, 1] < -.03, 1.655, 1.585))); return np.clip((v[:, 2] - line) / .006, 0, 1)
def paint(v):
    c = A([.44, .245, .165]) * (1 + .055 * n3(v, 60) + .05 * n3(v, 150, 4))[:, None]; G_ = lambda x, y, z, r: np.exp(-(((np.abs(v[:, 0]) - x) ** 2 + (v[:, 1] - y) ** 2 + (v[:, 2] - z) ** 2) / r ** 2))[:, None]; red = A([.50, .17, .125]); mix = lambda c, d, w: c * (1 - w) + d * w
    c = mix(c, red, .45 * G_(.0, -.172, 1.617, .016)); c = mix(c, red, .30 * G_(.042, -.135, 1.625, .020)); c = mix(c, red, .5 * G_(.075, -.05, 1.63, .03)); c = mix(c, c * [.62, .52, .52], .60 * G_(.030, -.142, 1.6460, .012)); c = mix(c, c * [.75, .68, .66], .6 * G_(.030, -.140, 1.669, .012)); lips = (np.exp(-((v[:, 2] - 1.5885) / .0062) ** 4 - (v[:, 0] / .0245) ** 4) * (v[:, 1] < -.13))[:, None]; c = mix(c, A([.33, .135, .110]), .7 * lips)
    c = mix(c, A([.13, .082, .060]), .72 * beardmask(v)[:, None]); c = mix(c, A([.06, .04, .03]), .85 * scalpmask(v)[:, None] * (v[:, 2] > 1.57)[:, None]); soot = np.clip(n3(v, 34, 17) - 1.0, 0, 1)[:, None]; hands = np.clip((np.abs(v[:, 0:1]) - .40) * 6, 0, 1); return mix(c, c * .42, np.clip(soot * (.45 + .5 * hands), 0, .75))
sk = ob["skin"]; subdivide(sk, 1); v = get(sk); wr = -.0011 * np.clip(np.sin(v[:, 2] * 560 + 2.2 * n3(v, 30)), 0, 1) * np.exp(-((v[:, 2] - 1.703) / .012) ** 2) * (np.abs(v[:, 0]) < .042) * (v[:, 1] < -.11); put(sk, v + normals(sk) * wr[:, None])
def recolour(o, c, mat):
    m = o.data; [m.color_attributes.remove(q) for q in list(m.color_attributes)]; m.color_attributes.new("Col", "FLOAT_COLOR", "POINT").data.foreach_set("color", np.c_[c, np.ones(len(c))].astype("f4").ravel()); m.materials.clear(); m.materials.append(mat); m.shade_smooth()
recolour(sk, paint(get(sk)), skinm)
ey = ob["eyes"]; subdivide(ey, 1); v = get(ey); ec = A([.0296, -.1303, 1.6571]); q = np.c_[np.abs(v[:, 0]), v[:, 1:]] - ec; r = np.hypot(q[:, 0] - .0004, q[:, 2] - .0002); front = q[:, 1] < 0; c = np.tile(A([.60, .54, .50]), (len(v), 1)); iris = (r < .0063) & front; c[iris] = A([.10, .055, .028]) * (1 + 1.6 * np.clip(r[iris] / .0063 - .3, 0, 1))[:, None]; c[(r > .0055) & iris] = (.03, .018, .012); c[(r < .0027) & front] = .002; eyem = bpy.data.materials.new("lb_eye"); eyem.use_nodes = True; NN = eyem.node_tree; x = NN.nodes.new("ShaderNodeVertexColor"); x.layer_name = "Col"; NN.links.new(x.outputs[0], NN.nodes["Principled BSDF"].inputs["Base Color"]); NN.nodes["Principled BSDF"].inputs["Roughness"].default_value = .06; recolour(ey, c, eyem)
# bare forearms and leather wrist wraps
for s, sd in ((1, "l"), (-1, "r")):
    m = A([s, 1, 1]); E, H = fl * m, hd * m; u = unit(H - E); fld = lambda P: blend([cone(P, E - u * .02, E + (H - E) * .45, .050, .047), cone(P, E + (H - E) * .4, H + u * .012, .047, .0295)], .03); lo, hi = np.minimum(E, H) - .07, np.maximum(E, H) + .07; v, f = surface(fld, lo, hi, .0065); v = v + 0; mesh(f"forearm{sd}", v, f, skinm, col=paint(v) * (1 - .22 * np.clip(n3(v, (120, 120, 40), 5), 0, 1))[:, None])
    x = unit(np.cross(u, [0, 0, 1])); y = np.cross(u, x); a = np.linspace(0, 2 * np.pi, 33); ring = lambda t_, r_: E + (H - E) * t_ + (np.cos(a)[:, None] * x + np.sin(a)[:, None] * y) * np.reshape(r_, (-1, 1))
    cloth(f"wrap{sd}", [ring(.70, .0415), ring(.74, .0440), ring(.86, .0400), ring(.99, .0370), ring(1.02, .0350)][::s], leather2, .005, tint=1, var=.1, scale=4)
    for t_ in (.78, .92): cloth(f"wrs{sd}{t_}", [ring(t_ - .018, .0455 - (t_ - .78) * .025), ring(t_ + .018, .0445 - (t_ - .78) * .025)][::s], leather, .004, tint=.7)
    G = [ring(.33 + .030 * math.sin(k), .057 + .010 * math.cos(k) + .0035 * np.sin(a * 5 + k)) for k in np.linspace(0, 2 * np.pi, 11)]; cloth(f"cuff{sd}", G[::s], linen, .003, tint=.6)
# ---------------- hair and beard as fine tapered strands
sv = get(sk); sn = normals(sk); tri = A([[p.vertices[0], p.vertices[i], p.vertices[i + 1]] for p in sk.data.polygons for i in range(1, len(p.vertices) - 1)]); ar = np.linalg.norm(np.cross(sv[tri[:, 1]] - sv[tri[:, 0]], sv[tri[:, 2]] - sv[tri[:, 0]]), axis=1)
def strands(name, mask, n, flow, length, wid, seg=5, grey=.12, lift=.35, hug=0):
    cn = sv[tri].mean(1); w = mask(cn) * ar * (sn[tri].mean(1)[:, 1] < 2); ix = rng.choice(len(tri), n, p=w / w.sum()); b = rng.dirichlet([1, 1, 1], n); P = (sv[tri[ix]] * b[..., None]).sum(1); Nn = (sn[tri[ix]] * b[..., None]).sum(1); Nn /= np.linalg.norm(Nn, axis=1, keepdims=True); D = flow(P, Nn); D -= Nn * (D * Nn).sum(1, keepdims=True); D /= np.linalg.norm(D, axis=1, keepdims=True) + 1e-9; cl = np.stack([n3(P, 95, k) for k in (0, 31, 57)], 1); D += cl * .20 + rng.normal(0, .09, (n, 3)); L = length(P) * rng.uniform(.65, 1.2, n); S = np.cross(D, Nn); S /= np.linalg.norm(S, axis=1, keepdims=True); V, C = [], []; tint = rng.uniform(.55, 1.5, n)[:, None] * np.where(rng.random(n) < grey, 4.2, 1)[:, None]
    for i in range(seg + 1): t = i / seg; q = P - Nn * .001 + (D * t + Nn * lift * (1 - (1 - t) ** 2) * .9 - Nn * .42 * lift * t ** 2.2 + A([0, 0, -.22]) * t ** 2) * L[:, None]; hw = S * (wid * (1 - t ** 2) + .00006); V += [q - hw, q + hw]; C += [A([.050, .032, .021]) * tint] * 2
    if hug:
        for i in range(1, seg + 1):
            mid_ = (V[2 * i] + V[2 * i + 1]) / 2; new = mid_.copy()
            for j, p in enumerate(mid_):
                h = skb.find_nearest(Vector(p)); d = (Vector(p) - h[0]).dot(h[1]); want = .0025 + hug * (i / seg) ** .7 * (.5 + .5 * abs(math.sin(j * 1.7)))
                if d < want or d > want * 2.2: new[j] = A(h[0] + h[1] * want)
            V[2 * i] += new - mid_; V[2 * i + 1] += new - mid_
    V = np.stack(V, 1).reshape(-1, 3); C = np.stack(C, 1).reshape(-1, 3); k = 2 * (seg + 1); F = [[o + 2 * i, o + 2 * i + 1, o + 2 * i + 3, o + 2 * i + 2] for o in range(0, n * k, k) for i in range(seg)]; return mesh(name, V, F, hm, "head", col=C)
skb = BVHTree.FromPolygons(sv.tolist(), tri.tolist()); hm = bpy.data.materials.new("lb_strand"); hm.use_nodes = True; x = hm.node_tree.nodes.new("ShaderNodeVertexColor"); x.layer_name = "Col"; hm.node_tree.links.new(x.outputs[0], hm.node_tree.nodes["Principled BSDF"].inputs["Base Color"]); hm.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = .38
q = .5; inner = lambda c: (sn[tri].mean(1) * (cn_ - A([0, -.05, 1.66]))).sum(1) > 0; cn_ = sv[tri].mean(1)
strands("hair", lambda c: scalpmask(c) * (c[:, 2] > 1.57) * inner(c) * ~((np.abs(c[:, 0]) > .066) & (c[:, 1] < -.0) & (c[:, 2] < 1.665)), int(30000 * q), lambda P, Nn: np.stack([P[:, 0] * 2.5 + .1, np.full(len(P), 1.0), np.where(P[:, 1] < -.09, .55, -.45)], 1), lambda P: np.interp(P[:, 2], [1.60, 1.68, 1.74], [.030, .055, .085]), .00042, 7, lift=.12, hug=.011)
strands("beard", lambda c: beardmask(c) * inner(c), int(20000 * q), lambda P, Nn: np.stack([P[:, 0] * 3, -.15 + 0 * P[:, 0], np.full(len(P), -1.)], 1), lambda P: np.where(P[:, 2] < 1.565, .030, .015), .00036, 4, grey=.2, lift=.30)
strands("brow", lambda c: np.exp(-((np.abs(c[:, 0]) - .034) / .017) ** 4 - ((c[:, 2] - 1.6795 + .10 * np.clip(np.abs(c[:, 0]) - .036, 0, 1)) / .0047) ** 4) * (c[:, 1] < -.12), int(2600), lambda P, Nn: np.stack([np.sign(P[:, 0]), 0 * P[:, 0], .25 + 0 * P[:, 0]], 1), lambda P: .011 + 0 * P[:, 0], .00022, 3, grey=.0, lift=.10)
# chest under the open neck, and a stitched edge around the opening
bt = BVHTree.FromPolygons(*full_shirt)
def on_shirt(x, z, o_): h = bt.ray_cast(Vector((x, -.6, z)), Vector((0, 1, 0))); return A(h[0]) + [0, -o_, 0]
G = A([[on_shirt(x, z, -.016) for x in np.linspace(-.10, .10, 17)] for z in np.linspace(1.345, 1.535, 15)]); G = smooth(G, 1.4); vv = G.reshape(-1, 3); fs = [[r * 17 + c, r * 17 + c + 1, r * 17 + c + 18, r * 17 + c + 17] for r in range(14) for c in range(16)]; mesh("chest", vv, fs, skinm, "spine_03", col=paint(vv) * (1 - .25 * np.exp(-(vv[:, :1] / .012) ** 2)))
for s in (-1, 1): P = A([on_shirt(s * np.clip((z - 1.452) * .80, .001, .075), z, .003) for z in np.linspace(1.440, 1.540, 16)]); cloth(f"neck_edge{s}", smooth(np.stack([P + [-s * .003, 0, 0], P + [s * .009, .001, 0]], 1), (1.2, 0)), linen, .005, "spine_03", tint=.5)
# ---------------- hammer in the right hand
for k in ("lowerarm_r", "hand_r"): pass
Hn = J["hand_r"]; grip = (J["index_01_r"] + J["pinky_01_r"]) / 2 * .5 + (J["index_02_r"] + J["pinky_02_r"]) / 2 * .5; ax = unit(J["index_01_r"] - J["pinky_01_r"]); pn = unit(np.cross(ax, J["middle_01_r"] - Hn)); pn = pn if pn @ (J["thumb_03_r"] - J["middle_01_r"]) > 0 else -pn; grip = grip + pn * .024; fw = unit(J["middle_01_r"] - Hn); K = Kit(7); K.beam("w", grip - ax * .12, grip + ax * .25, .028, .034, fw, bevel=.009); K.beam("s", grip + ax * .235 - fw * .075, grip + ax * .235 + fw * .065, .052, .052, ax, bevel=.008); K.beam("s", grip + ax * .235 + fw * .06, grip + ax * .235 + fw * .10, .036, .030, ax, bevel=.010); [bind(o, "hand_r") for o in K.finish("hammer", {"w": wood, "s": steel})]
mine = [o for o in bpy.data.objects if o.type == "MESH"]; print("triangles", sum(len(p.vertices) - 2 for o in mine for p in o.data.polygons))
if not QUICK: export(f"{OUT}/blacksmith.glb", mine + [arm])
_t = turn; turn = lambda *a: _t(arm, *a)
aim(arm, "upperarm_l", "lowerarm_l", (.42, -.02, -.92)); aim(arm, "lowerarm_l", "hand_l", (.22, -.30, -.92)); aim(arm, "upperarm_r", "lowerarm_r", (-.42, -.02, -.92)); aim(arm, "lowerarm_r", "hand_r", (-.20, -.85, -.38)); turn("head", (0, 0, 1), 6)
for f_ in ("index", "middle", "ring", "pinky"):
    for n_, dg in (("01", 52), ("02", 62), ("03", 40)): b = f"{f_}_{n_}_r"; a = arm.pose.bones[b]; M = a.matrix.copy(); hx = A((arm.pose.bones["index_01_r"].matrix.translation - arm.pose.bones["pinky_01_r"].matrix.translation).normalized()); turn(b, hx, dg)
gr = plain("lb_earth", (.13, .092, .062), .95); K = Kit(1); K.quad("e", [(-9, -7, 0), (9, -7, 0), (9, 12, 0), (-9, 12, 0)]); K.finish("earth", {"e": gr})
kw = dict(sun=(50, 0, 48), sun_power=4.4, sun_colour=(1, .88, .72), sky=(.52, .60, .66), sky_power=.62, exposure=.55)
which = os.environ.get("VIEW", "both")
if which != "face": shoot(f"{OUT}/blacksmith.png", (.75, -4.7, 1.35), (0, 0, .93), 66, (700, 1000) if QUICK else (1000, 1400), 20 if QUICK else 64, **kw)
if which != "body": shoot(f"{OUT}/blacksmith_face_view.png", (.30, -1.42, 1.66), (0, -.05, 1.60), 82, (800, 1000) if QUICK else (1100, 1100), 28 if QUICK else 90, **kw)
