"""Picture of the world from above, or from a point. Usage: preview_world.py <world dir> <png> [x y height look_x look_y]"""
import sys, os, json
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lbkit import *
D = np.load(sys.argv[1] + "/preview.npz"); info = json.load(open(sys.argv[1] + "/world.json")); reset(); h = D["h"]; n = len(h); g = np.linspace(-4032, 4032, n); X, Y = np.meshgrid(g, -g)
C = dict(Road=(.34, .25, .16), Sand=(.62, .52, .36), RiverBed=(.22, .20, .15), Rock=(.27, .26, .25), Snow=(.86, .89, .94), Farmland=(.55, .42, .15), ForestFloor=(.075, .115, .045), DryGrass=(.32, .30, .11), Grass=(.16, .26, .07))
col = sum(D[k][..., None] * np.array(c) for k, c in C.items()); me = bpy.data.meshes.new("land"); i = np.arange(n * n).reshape(n, n); f = np.stack([i[:-1, :-1], i[1:, :-1], i[1:, 1:], i[:-1, 1:]], -1).reshape(-1, 4)
trees = D["forest"] * (D["Road"] < .2) * (D["RiverBed"] < .2) * (h > 6); rng = np.random.default_rng(2); z = h + (trees > .4) * rng.uniform(8, 24, h.shape); col = np.where((trees > .4)[..., None], np.array([.035, .075, .025]) * rng.uniform(.6, 1.5, h.shape)[..., None], col)
me.vertices.add(n * n); me.vertices.foreach_set("co", np.stack([X, Y, z], -1).ravel()); me.loops.add(f.size); me.loops.foreach_set("vertex_index", f.ravel()); me.polygons.add(len(f)); me.polygons.foreach_set("loop_start", np.arange(0, f.size, 4)); me.update()
me.color_attributes.new("Col", "FLOAT_COLOR", "POINT").data.foreach_set("color", np.dstack([col, np.ones((n, n))]).ravel()); m = bpy.data.materials.new("land"); m.use_nodes = True; v = m.node_tree.nodes.new("ShaderNodeVertexColor"); v.layer_name = "Col"; b = m.node_tree.nodes["Principled BSDF"]; m.node_tree.links.new(v.outputs[0], b.inputs[0]); b.inputs["Roughness"].default_value = .95; me.materials.append(m)
bpy.context.collection.objects.link(bpy.data.objects.new("land", me)); K = Kit(); q = 40000; K.quad("water", [(-q, -q, .3), (q, -q, .3), (q, q, .3), (-q, q, .3)])
B = np.load(sys.argv[1] + "/backdrop.npz"); mb = bpy.data.meshes.new("far"); mb.from_pydata(B["V"].tolist(), [], B["F"].tolist()); mb.color_attributes.new("Col", "FLOAT_COLOR", "POINT").data.foreach_set("color", np.c_[B["C"], np.ones(len(B["C"]))].astype("f4").ravel()); mb.materials.append(m); mb.shade_smooth(); bpy.context.collection.objects.link(bpy.data.objects.new("far", mb))
for r in info["rivers"].values():
    p = np.array(r["points"]) / 100; p[:, 1] *= -1; w = np.array(r["half_width"]) / 100; t = np.gradient(p[:, :2], axis=0); t /= np.linalg.norm(t, axis=1, keepdims=True); s = np.c_[-t[:, 1], t[:, 0], np.zeros(len(t))] * (w[:, None] + 4); a, b2 = p + s, p - s
    for k in range(len(p) - 1): K.quad("water", [b2[k], b2[k + 1], a[k + 1], a[k]])
K.finish("water", dict(water=plain("water", (.03, .13, .17), .12)))
S = info["sites"]
for name, s in S.items():
    c = np.array(s["centre"]) / 100; c[1] *= -1; r = s["radius"] / 100; q = Kit(int(r)); 
    if r > 100:
        for _ in range(int(r * 1.1)):
            a, d = q.rng.uniform(0, 6.28), r * .85 * q.rng.random() ** .5; q.box("roof", c + [d * np.cos(a), d * np.sin(a), 6], (q.rng.uniform(9, 20), q.rng.uniform(8, 13), q.rng.uniform(10, 22)))
        for k in range(40): a = k * np.pi / 20; q.box("wall", c + [r * .95 * np.cos(a), r * .95 * np.sin(a), 6], (5, r * .15, 16), (np.array([np.cos(a), np.sin(a), 0]), np.array([-np.sin(a), np.cos(a), 0]), np.array([0, 0, 1.])))
        q.finish(name, dict(roof=bpy.data.materials.get("roof") or plain("roof", (.30, .13, .08)), wall=bpy.data.materials.get("wall") or plain("wall", (.42, .39, .34))))
for mt in list(bpy.data.materials):          # air between the viewer and far land
    N, L = mt.node_tree.nodes, mt.node_tree.links; o = N["Material Output"]; sk = o.inputs[0].links[0].from_socket; c = N.new("ShaderNodeCameraData"); d = N.new("ShaderNodeMath"); d.operation = "MULTIPLY"; d.inputs[1].default_value = -1 / 26000; e = N.new("ShaderNodeMath"); e.operation = "EXPONENT"; u = N.new("ShaderNodeMath"); u.operation = "SUBTRACT"; u.inputs[0].default_value = 1; em = N.new("ShaderNodeEmission"); em.inputs[0].default_value = (.46, .60, .80, 1); mx = N.new("ShaderNodeMixShader"); L.new(c.outputs["View Distance"], d.inputs[0]); L.new(d.outputs[0], e.inputs[0]); L.new(e.outputs[0], u.inputs[1]); L.new(u.outputs[0], mx.inputs[0]); L.new(sk, mx.inputs[1]); L.new(em.outputs[0], mx.inputs[2]); L.new(mx.outputs[0], o.inputs[0])
kw = dict(size=(1600, 1000), samples=24, sun=(52, 0, -48), sun_power=5, sky=(.5, .64, .84), sky_power=.7, exposure=.3)
if len(sys.argv) < 4: shoot(sys.argv[2], (600, -9800, 6100), (-60, 200, 0), lens=30, **kw)
else: x, y, up, tx, ty = map(float, sys.argv[3:8]); gz = float(h[int((4032 - y) / 8), int((x + 4032) / 8)]); shoot(sys.argv[2], (x, y, gz + up), (tx, ty, gz + up * .4), lens=28, **kw)
