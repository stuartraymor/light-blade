"""Sunfield Meadow patch: road, grass, wheat, fences, dry stone walls, tall firs. Usage: build_meadow.py <tex> <out> [quick]"""
import sys, os, math
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lbkit import *
from scipy.ndimage import gaussian_filter
TEX, OUT = sys.argv[1:3]; QUICK = len(sys.argv) > 3; os.makedirs(OUT, exist_ok=True); reset(); rng = np.random.default_rng(11)
_n = {}
def noise(x, y, s, seed=0):
    if seed not in _n: r = np.random.default_rng(seed); _n[seed] = r.random((256, 256))
    g = _n[seed]; x, y = np.asarray(x) / s, np.asarray(y) / s; i, j = np.floor(x).astype(int), np.floor(y).astype(int); u, v = x - i, y - j; u, v = u * u * (3 - 2 * u), v * v * (3 - 2 * v); G = lambda a, b: g[a % 256, b % 256]
    return (G(i, j) * (1 - u) + G(i + 1, j) * u) * (1 - v) + (G(i, j + 1) * (1 - u) + G(i + 1, j + 1) * u) * v
fbm = lambda x, y, s, sd=0, o=4: sum(noise(x, y, s / 2 ** k, sd + k) * .5 ** k for k in range(o)) / sum(.5 ** k for k in range(o))
road = lambda y: 1.2 + 2.6 * np.sin(np.asarray(y) * .055 - .3) + .0011 * np.maximum(y, 0) ** 2 * np.cos(np.asarray(y) * .03); half = lambda y: 2.3 - .010 * np.clip(y, 0, 80)
def height(x, y):
    x, y = np.asarray(x, float), np.asarray(y, float); d = np.abs(x - road(y)); h = 1.9 * (fbm(x, y, 26, 3) - .5) + .020 * np.maximum(y, 0) + .00065 * np.maximum(y - 10, 0) ** 2; r = np.clip(1.6 - d / half(y), 0, 1); rut = -.075 * np.exp(-((d - .85) / .26) ** 2); return h - .16 * r + rut * (d < 2) + .05 * (fbm(x, y, 1.6, 9) - .5)
def wild(x, y): return np.clip((np.abs(x - road(y)) - half(y) * (.72 + .55 * fbm(x, y, 2.2, 21))) / .7, 0, 1)
# ground: fine near the viewer, coarse far away
def tinted(name, rough=.95, spec=.2, trans=0.):
    m = bpy.data.materials.new(name); m.use_nodes = True; N, L = m.node_tree.nodes, m.node_tree.links; B = N["Principled BSDF"]; v = N.new("ShaderNodeVertexColor"); v.layer_name = "Col"; B.inputs["Roughness"].default_value = rough; B.inputs["Specular IOR Level"].default_value = spec; L.new(v.outputs[0], B.inputs["Base Color"])
    if trans: t = N.new("ShaderNodeBsdfTranslucent"); L.new(v.outputs[0], t.inputs[0]); mx = N.new("ShaderNodeMixShader"); mx.inputs[0].default_value = trans; L.new(B.outputs[0], mx.inputs[1]); L.new(t.outputs[0], mx.inputs[2]); L.new(mx.outputs[0], N["Material Output"].inputs[0])
    return m
def mesh(name, v, f, c, mat, link=True, smooth=False):
    me = bpy.data.meshes.new(name); me.from_pydata(np.asarray(v).tolist(), [], f if isinstance(f, list) else f.tolist()); me.color_attributes.new("Col", "FLOAT_COLOR", "POINT").data.foreach_set("color", np.c_[c, np.ones(len(c))].astype("f4").ravel()); me.materials.append(mat)
    if smooth: me.shade_smooth()
    ob = bpy.data.objects.new(name, me)
    if link: bpy.context.collection.objects.link(ob)
    return ob
gm = tinted("lb_ground"); N, L = gm.node_tree.nodes, gm.node_tree.links; tc = N.new("ShaderNodeTexCoord"); b0 = None
for sc, st in ((3.5, .55), (22, .5)): t = N.new("ShaderNodeTexNoise"); t.inputs["Scale"].default_value = sc; t.inputs["Detail"].default_value = 6; L.new(tc.outputs["Object"], t.inputs[0]); b = N.new("ShaderNodeBump"); b.inputs["Strength"].default_value = st; b.inputs["Distance"].default_value = .05; L.new(t.outputs[0], b.inputs["Height"]); (L.new(b0.outputs[0], b.inputs["Normal"]) if b0 else None); b0 = b
L.new(b0.outputs[0], N["Principled BSDF"].inputs["Normal"])
ys = np.concatenate([np.arange(-6, 16, .07), np.arange(16, 45, .2), np.arange(45, 170, 1.)]); xs = np.concatenate([np.arange(-110, -14, 1.2), np.arange(-14, 14, .09), np.arange(14, 111, 1.2)]); X, Y = np.meshgrid(xs, ys); Z = height(X, Y); w = wild(X, Y)[..., None]; k = fbm(X, Y, .5, 5)[..., None]; k2 = fbm(X, Y, 5, 6)[..., None]
dirt = np.array([.098, .064, .040]) * (.55 + .9 * k) * (.8 + .4 * k2); soil = np.array([.050, .062, .020]) * (.5 + k); C = dirt * (1 - w) + soil * w; r, c = X.shape; I = np.arange(r * c).reshape(r, c); F = np.stack([I[:-1, :-1], I[:-1, 1:], I[1:, 1:], I[1:, :-1]], -1).reshape(-1, 4); mesh("ground", np.stack([X, Y, Z], -1).reshape(-1, 3), F, C.reshape(-1, 3), gm, smooth=True)
# plant kits
leaf = tinted("lb_leaf", .55, .3, .38); straw = tinted("lb_straw", .7, .3, .35)
def clump(name, n, hgt, spread, wid, base, tip, seg=4, lean=.45, ears=False, mat=None):
    V, F, C = [], [], []
    for _ in range(n):
        a, r0 = rng.uniform(0, 6.283), spread * math.sqrt(rng.random()); p = np.array([math.cos(a) * r0, math.sin(a) * r0, 0]); h = hgt * rng.uniform(.55, 1.1); d = rng.uniform(0, 6.283); ln = rng.uniform(.15, 1) * lean; dv = np.array([math.cos(d), math.sin(d), 0]); s = np.array([-dv[1], dv[0], 0]) * wid * rng.uniform(.7, 1.2); o = len(V); tint = rng.uniform(.75, 1.25); mixc = np.array([rng.uniform(.9, 1.25), 1, rng.uniform(.8, 1.1)])
        for i in range(seg + 1):
            t = i / seg; q = p + dv * ln * h * t ** 2 + np.array([0, 0, h * t * (1 - .25 * ln * t)]); ww = (1 - t ** 1.7) if not ears else .35; col = (np.array(base) * (1 - t) + np.array(tip) * t) * tint * mixc; V += [q - s * ww, q + s * ww]; C += [col, col]
        F += [[o + 2 * i, o + 2 * i + 1, o + 2 * i + 3, o + 2 * i + 2] for i in range(seg)]
        if ears:
            for b in range(3):
                e = np.array([math.cos(d + b * 1.05), math.sin(d + b * 1.05), 0]) * .009; o = len(V); up = np.array([dv[0] * .35, dv[1] * .35, .9]); tipq = q + up * .11; V += [q, q + up * .04 + e, tipq, q + up * .04 - e, tipq + up * .07 + e * .4]; C += [np.array(tip) * 1.05 * tint] * 4 + [np.array(tip) * 1.35]; F += [[o, o + 1, o + 2, o + 3], [o + 1, o + 4, o + 2]]
    return mesh(name, V, F, np.array(C), mat, link=False)
grass = [clump(f"grass{i}", 34, h, .13, .0048, (.020, .040, .008), (.170, .215, .045), mat=leaf, lean=l) for i, (h, l) in enumerate(((.26, .6), (.40, .55), (.18, .8), (.52, .5)))]; dry = [clump(f"grass_dry{i}", 26, .5, .12, .0036, (.06, .065, .02), (.33, .27, .11), mat=straw) for i in range(2)]; wheat = [clump(f"wheat{i}", 24, .92, .17, .0036, (.16, .125, .04), (.56, .41, .18), 3, .22, True, straw) for i in range(3)]
def broad(name, n, size, col):
    V, F, C = [], [], []
    for _ in range(n):
        a = rng.uniform(0, 6.283); el = rng.uniform(.25, 1.1); d = np.array([math.cos(a) * math.cos(el), math.sin(a) * math.cos(el), math.sin(el)]); s = np.array([-math.sin(a), math.cos(a), 0]); L_ = size * rng.uniform(.6, 1.1); o = len(V); t = rng.uniform(.7, 1.3)
        for f, wd, dz in ((.0, .02, 0), (.35, .17, .02), (.7, .16, 0), (1, .01, -.12)): q = d * L_ * f + [0, 0, dz * L_]; V += [q - s * wd * L_, q + s * wd * L_]; C += [np.array(col) * t * (.6 + .6 * f)] * 2
        F += [[o + 2 * i, o + 2 * i + 1, o + 2 * i + 3, o + 2 * i + 2] for i in range(3)]
    return mesh(name, V, F, np.array(C), leaf, link=False)
weeds = [broad("weed0", 16, .24, (.045, .105, .022)), broad("weed1", 22, .16, (.065, .13, .028))]
def flower(name, col):
    V, F, C = [], [], []
    for _ in range(7):
        p = rng.normal(0, .09, 2); h = rng.uniform(.22, .42); o = len(V); V += [[p[0] - .002, p[1], 0], [p[0] + .002, p[1], 0], [p[0] + .002, p[1], h], [p[0] - .002, p[1], h]]; C += [(.05, .1, .02)] * 4; F.append([o, o + 1, o + 2, o + 3]); o = len(V); V.append([*p, h + .004]); C.append((.6, .42, .05))
        for i in range(12): a = i * math.pi / 6; rr = .021 if i % 2 else .011; V.append([p[0] + math.cos(a) * rr, p[1] + math.sin(a) * rr, h + .006 * (i % 2)]); C.append(col)
        F += [[o, o + 1 + i, o + 1 + (i + 1) % 12] for i in range(12)]
    return mesh(name, V, F, np.array(C), leaf, link=False)
flowers = [flower("daisy", (.8, .8, .76)), flower("buttercup", (.75, .52, .03)), flower("bellflower", (.22, .16, .6))]
def stone(name, sq=.6, det=3, lum=1., moss=.0):
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=det); o = bpy.context.object; v = np.array([x.co for x in o.data.vertices]); f = [list(p.vertices) for p in o.data.polygons]; bpy.data.objects.remove(o); v0 = v.copy(); v = np.sign(v) * np.abs(v) ** .62
    for _ in range(9): n = unit(rng.normal(size=3)); d = rng.uniform(.62, .95); ex = np.maximum(v @ n - d, 0); v -= ex[:, None] * n
    s = rng.uniform(0, 99); v *= 1 + .10 * (fbm(v0[:, 0] * 3 + s, v0[:, 1] * 3 + v0[:, 2] * 2 + s, 1.2, 33)[:, None] - .5); g = fbm(v[:, 0] * 4 + s, v[:, 1] * 4 + v[:, 2] * 3 + s, 1, 40)[:, None]; col = np.array([.235, .215, .185]) * (.45 + 1.0 * g) * lum; m = np.clip(moss * (v0[:, 2:] * .8 + g * 1.2 - .5) * 2, 0, .85); col = col * (1 - m) + np.array([.065, .085, .020]) * m; return mesh(name, v * [1, .8, sq], f, col, rock, link=False)
rock = tinted("lb_rock", .9, .3); N, L = rock.node_tree.nodes, rock.node_tree.links; t = N.new("ShaderNodeTexNoise"); t.inputs["Scale"].default_value = 5; t.inputs["Detail"].default_value = 9; tc = N.new("ShaderNodeTexCoord"); L.new(tc.outputs["Object"], t.inputs[0]); b = N.new("ShaderNodeBump"); b.inputs["Strength"].default_value = .7; b.inputs["Distance"].default_value = .12; L.new(t.outputs[0], b.inputs["Height"]); L.new(b.outputs[0], N["Principled BSDF"].inputs["Normal"])
stones = [stone(f"stone{i}", .62, 3, 1, .35) for i in range(6)]; slabs = [stone(f"slab{i}", .28, 3, 1.05) for i in range(4)]
def fir(name, h, seed, whorls):
    r = np.random.default_rng(seed); V, F, C = [], [], []; k = 9; tr = h * .021
    for i in range(12):
        t = i / 11
        for j in range(k): a = j * 6.283 / k; rr = tr * (1 - t) ** .8 * (1 + .9 * math.exp(-t * 16)) * (1 + .12 * math.sin(j * 2.3 + i)); V.append([math.cos(a) * rr, math.sin(a) * rr, h * t]); C.append(np.array([.085, .052, .034]) * r.uniform(.6, 1.3))
    F += [[i * k + j, i * k + (j + 1) % k, (i + 1) * k + (j + 1) % k, (i + 1) * k + j] for i in range(11) for j in range(k)]
    for q in range(whorls):
        t = (.25 if h > 14 else .08) + (.985 - (.25 if h > 14 else .08)) * (q / whorls) ** .9; L_ = h * .175 * (1 - t) ** .78 * r.uniform(.75, 1.15) + .15
        for b in range(6):
            a = b * 1.047 + q * .83 + r.uniform(-.25, .25); d = np.array([math.cos(a), math.sin(a), 0]); s = np.array([-d[1], d[0], 0]); L2 = L_ * r.uniform(.7, 1.15); z = h * t + r.uniform(-.2, .2); n = max(8, int(L2 * 8))
            for i in range(n):
                f = (i + .7) / n; c0 = d * L2 * f + s * L2 * .05 * math.sin(f * 7 + b) + [0, 0, z - L2 * .34 * f ** 1.5 + .05 * L2 * f]; wd = L2 * .30 * (1 - f * .72) * r.uniform(.45, 1.25)
                for sd in (-1, 1):
                    o = len(V); e = c0 + s * sd * wd + d * wd * .6 - [0, 0, wd * r.uniform(.15, .85)]; m = (c0 + e) / 2; hw = (.040 * L2 ** .5 + .035) * r.uniform(.7, 1.5); col = np.array([.034, .070, .024]) * r.uniform(.55, 1.35) * (.6 + .75 * f); V += [c0 - d * hw * .3, m - d * hw + [0, 0, -.05], e, m + d * hw + [0, 0, .02]]; C += [col * .7, col, col * 1.5, col]; F.append([o, o + 1, o + 2, o + 3])
    return mesh(name, V, F, np.array(C), leaf, link=False)
firs = [fir(f"fir{i}", h, 60 + i, w) for i, (h, w) in enumerate(((30, 44), (26, 40), (34, 48), (9, 24)))]
kit = [*grass, *dry, *wheat, *weeds, *flowers, *stones, *slabs, *firs]; cnt = 0
def place(src, x, y, s=1., yaw=None, dz=0., tilt=0., sz=None):
    global cnt; o = bpy.data.objects.new("i", src.data); o.location = (x, y, float(height(x, y)) + dz); o.rotation_euler = (rng.normal(0, tilt) if tilt else 0, rng.normal(0, tilt) if tilt else 0, rng.uniform(0, 6.283) if yaw is None else yaw); o.scale = (s, s, s) if sz is None else sz; bpy.context.collection.objects.link(o); cnt += 1
fl = lambda y: road(y) - 5.6 - .05 * y; fr = lambda y: road(y) + 6.0 + .045 * y       # field edges
def scatter(n, x0, x1, y0, y1): return rng.uniform(x0, x1, n), y0 + (y1 - y0) * rng.random(n) ** 1.6
for x, y in zip(*scatter(34000 if not QUICK else 24000, -13, 15, -5, 42)):
    wv = wild(x, y); inside = x < fl(y) - .3 or x > fr(y) + .3
    if inside or rng.random() > wv * (.62 + .9 * fbm(x, y, 3, 15)): continue
    if rng.random() < .13: place(dry[rng.integers(2)], x, y, rng.uniform(.7, 1.2))
    else: place(grass[rng.choice(4, p=[.4, .25, .25, .1])], x, y, rng.uniform(.75, 1.4) * (.55 + .5 * wv))
    if rng.random() < .045: place(weeds[rng.integers(2)], x, y, rng.uniform(.7, 1.3))
    if rng.random() < .09 * (fbm(x, y, 4, 18) > .50): place(flowers[rng.integers(3)], x, y, rng.uniform(.9, 1.3))
for x, y in zip(*scatter(800, -70, 70, 42, 110)): place(grass[1], x, y, rng.uniform(3, 5), sz=(6, 6, 1.6))
for x, y in zip(*scatter(13000 if not QUICK else 9000, -34, 38, 1, 62)):
    if (x < fl(y) - .7 and x > fl(y) - 26) or (x > fr(y) + .9 and x < fr(y) + 26 and y > 2): s = rng.uniform(.85, 1.15) * (1 + max(0, y - 18) * .02); place(wheat[rng.integers(3)], x, y, sz=(s * 1.25, s * 1.25, rng.uniform(.88, 1.1)))
for x, y in zip(*scatter(1500, -5, 7, -4, 34)):
    if wild(x, y) < .8: s = rng.lognormal(-3.35, .55); place(stones[rng.integers(6)], x, y, s, dz=s * .1, tilt=.3)
for i in range(130): y = rng.uniform(-2, 16); x = road(y) + rng.normal(.4, .9); s = rng.uniform(.07, .21); place(slabs[rng.integers(4)], x, y, s, dz=-s * .10, tilt=.06)
# split rail fences: left whole, right further along
WD = Kit(5); oak = textured("lb_oak", f"{TEX}/lb_oak", (.62, .56, .50), 1.2)
def fence(edge, y0, y1):
    y = y0; P = []
    while y < y1: P.append(np.array([edge(y), y, float(height(edge(y), y))])); y += 2.7
    for i, p in enumerate(P):
        lean = rng.normal(0, .03, 2); WD.beam("oak", p - [0, 0, .3], p + [lean[0], lean[1], 1.32 + rng.uniform(-.05, .07)], .17, .15, [1, 0, 0], jitter=.02, tint=rng.uniform(.6, 1))
        if i + 1 < len(P):
            for z in (.38, .74, 1.10): a, b = p + [rng.normal(0, .02), -.15, z + rng.normal(0, .035)], P[i + 1] + [rng.normal(0, .02), .15, z + rng.normal(0, .035)]; m = (a + b) / 2 + [rng.normal(0, .02), 0, -.03]; t_ = rng.uniform(.6, 1.1); WD.beam("oak", a, m, .055, .115, [1, 0, 0], jitter=.012, tint=t_); WD.beam("oak", m - (m - a) * .02, b, .055, .11, [1, 0, 0], jitter=.012, tint=t_)
fence(fl, 1.2, 14); fence(fl, 21, 60); fence(fr, 17, 60); WD.finish("fence", {"oak": oak})
def wall(edge, y0, y1):
    for lay in range(5):
        y = y0 + rng.uniform(0, .2)
        while y < y1:
            L_ = rng.uniform(.17, .34) * (1 - lay * .06)
            for sd in (-1, 1): place(stones[rng.integers(6)], edge(y) + sd * (.17 - lay * .022) + rng.normal(0, .02), y + L_, yaw=math.pi / 2 + rng.normal(0, .15), dz=.10 + lay * .185 + rng.normal(0, .015), sz=(L_ * 1.12, .24, .175))
            y += L_ * 1.75
wall(fl, 14.3, 20.6); wall(fr, 3.0, 16.6)
for i in range(520):
    y = 74 + 75 * rng.random() ** 1.3; x = rng.uniform(-75, 105)
    if abs(x - road(74)) < 5.5 - (y - 74) * .05 or (x < -8 and y < 118 - (x + 75) * .3 and rng.random() < .85): continue
    place(firs[rng.integers(3)], x, y, rng.uniform(.7, 1.15), dz=-.2)
for i in range(70): y = rng.uniform(58, 84); x = rng.uniform(-70, 80); (abs(x - road(y)) > 9) and place(firs[3], x, y, rng.uniform(.4, 1.1), dz=-.1)
for x, y, s in ((-22, 34, 1.0), (-25, 38, 1.2), (30, 36, 1.1)): place(firs[3], x, y, s)
print("pieces placed", cnt)
def haze(m, dist=620., col=(.42, .55, .72)):     # distance haze, so far trees go blue
    N, L = m.node_tree.nodes, m.node_tree.links; o = N["Material Output"]; s = o.inputs[0].links[0].from_socket; c = N.new("ShaderNodeCameraData"); d = N.new("ShaderNodeMath"); d.operation = "MULTIPLY_ADD"; d.inputs[1].default_value = -1 / dist; d.inputs[2].default_value = 20 / dist; ex = N.new("ShaderNodeMath"); ex.operation = "EXPONENT"; mn = N.new("ShaderNodeMath"); mn.operation = "SUBTRACT"; mn.inputs[0].default_value = 1; mn.use_clamp = True; L.new(c.outputs["View Distance"], d.inputs[0]); L.new(d.outputs[0], ex.inputs[0]); L.new(ex.outputs[0], mn.inputs[1]); e = N.new("ShaderNodeEmission"); e.inputs[0].default_value = (*col, 1); mx = N.new("ShaderNodeMixShader"); L.new(mn.outputs[0], mx.inputs[0]); L.new(s, mx.inputs[1]); L.new(e.outputs[0], mx.inputs[2]); L.new(mx.outputs[0], o.inputs[0])
if QUICK or True:
    W = bpy.data.worlds.new("w"); bpy.context.scene.world = W; W.use_nodes = True; N, L = W.node_tree.nodes, W.node_tree.links; tc = N.new("ShaderNodeTexCoord"); sp = N.new("ShaderNodeSeparateXYZ"); L.new(tc.outputs["Generated"], sp.inputs[0]); r = N.new("ShaderNodeValToRGB"); L.new(sp.outputs[2], r.inputs[0]); r.color_ramp.elements[0].color = (.66, .74, .82, 1); r.color_ramp.elements[1].position = .55; r.color_ramp.elements[1].color = (.10, .22, .48, 1)
    mp = N.new("ShaderNodeMapping"); mp.inputs["Scale"].default_value = (1, 1, 3.4); L.new(tc.outputs["Generated"], mp.inputs[0]); cl = N.new("ShaderNodeTexNoise"); cl.inputs["Scale"].default_value = 2.6; cl.inputs["Detail"].default_value = 9; cl.inputs["Roughness"].default_value = .56; L.new(mp.outputs[0], cl.inputs[0]); cr = N.new("ShaderNodeValToRGB"); cr.color_ramp.elements[0].position = .47; cr.color_ramp.elements[1].position = .66; L.new(cl.outputs[0], cr.inputs[0]); mx = N.new("ShaderNodeMix"); mx.data_type = "RGBA"; L.new(cr.outputs[0], mx.inputs[0]); L.new(r.outputs[0], mx.inputs[6]); mx.inputs[7].default_value = (1.0, .97, .93, 1); L.new(mx.outputs[2], N["Background"].inputs[0])
for m in bpy.data.materials: m.node_tree and "Material Output" in m.node_tree.nodes and haze(m)
eye = np.array([1.2, -5.2, float(height(1.2, -5.2)) + 2.0]); shoot(f"{OUT}/meadow.png", eye, (road(30) + .2, 30, float(height(road(30), 30)) + .9), 27, (1280, 720) if QUICK else (1600, 900), 20 if QUICK else 40, sun=(50, 0, 118), sun_power=7.5, sun_colour=(1, .86, .66), sky=(1, 1, 1), sky_power=1.05, exposure=.45)
if not QUICK:
    for m in bpy.data.materials:                 # leave the haze out of the game files
        o = m.node_tree.nodes.get("Material Output"); o and m.node_tree.links.new(m.node_tree.nodes["Principled BSDF"].outputs[0], o.inputs[0])
    os.makedirs(f"{OUT}/pieces", exist_ok=True)
    for o in kit: bpy.context.collection.objects.link(o); export(f"{OUT}/pieces/{o.name}.glb", [o]); bpy.context.collection.objects.unlink(o)
