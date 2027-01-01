"""Fire sword spell after 'Fire Sword Duel': flame strip textures, the ribbon they run along, and a night scene. Usage: build_fire_sword.py <hero.glb> <tex> <out> [quick]"""
import sys, os, math
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lbkit import *
from scipy.ndimage import gaussian_filter, map_coordinates
from scipy.interpolate import CubicSpline
from PIL import Image
from mathutils import Matrix, Vector
from dresskit import *
import dresskit
HERO, TEX, OUT = sys.argv[1:4]; QUICK = len(sys.argv) > 4; os.makedirs(OUT, exist_ok=True); reset(); rng = np.random.default_rng(4); cloth_textures(TEX); C_ = lambda n, t, c, b=1.: textured('duel_' + n, f'{TEX}/lb_{t}', c, b)
# ---------------- flame strips: tileable along the arc, thin tongues rising off a hot edge
W, H = 4096, 512
def noise(sx, sy, seed):
    r = np.random.default_rng(seed); g = gaussian_filter(r.standard_normal((H, W)), (sy, sx), mode="wrap"); return g / g.std()
def strip(seed, reach_):
    v, u = np.mgrid[0:H, 0:W].astype(float); y = 1 - v / H                          # y: 0 at the hot edge, 1 at the tips
    wx = noise(70, 40, seed) * 60 + noise(26, 18, seed + 1) * 22 + noise(9, 7, seed + 2) * 6; wy = noise(60, 45, seed + 3) * 26 + noise(20, 16, seed + 4) * 9
    base = noise(20, 60, seed + 5) + .55 * noise(9, 26, seed + 6) + .22 * noise(4, 9, seed + 7); lean = y * 230
    f = map_coordinates(base, [(v + wy) % H, (u - lean + wx * (.25 + y)) % W], order=1, mode="wrap"); tall = map_coordinates(noise(95, 400, seed + 8) + .5 * noise(34, 400, seed + 9), [v % H, (u - lean + wx * .6) % W], order=1, mode="wrap")
    d = 1.15 + .42 * f - y * 2.5 / (reach_ * np.clip(1 + .42 * tall, .35, 2)); d *= np.clip(v[::-1] / 26, 0, 1) ** .7; veins = np.clip(1 - np.abs(f) * 1.25, 0, 1) ** 2; heat = np.clip(d * (.55 + .55 * veins), 0, 1.5); heat = gaussian_filter(heat, .8, mode="wrap"); return heat
def colour(h):
    k = np.array([0, .10, .28, .48, .72, 1.0, 1.4]); R = np.interp(h, k, [0, .20, .85, 1, 1, 1, 1]); G = np.interp(h, k, [0, .012, .085, .24, .50, .80, .96]); B = np.interp(h, k, [0, .002, .006, .018, .07, .32, .80]); A = np.interp(h, [0.03, .30, .6], [0, .62, 1]); return np.stack([R, G, B, A], -1)
imgs = []
for i, rc in enumerate((.95, .75)): a = colour(strip(10 + 20 * i, rc)); a[..., :3] = np.clip(a[..., :3], 0, 1) ** (1 / 2.2); p = f"{OUT}/fire_strip_{i}.png"; Image.fromarray((a * 255).astype("u1"), "RGBA").save(p); imgs.append(bpy.data.images.load(p))
def fire(name, im, power, off=0., rep=1.):
    m = bpy.data.materials.new(name); m.use_nodes = True; N, L = m.node_tree.nodes, m.node_tree.links; N.clear(); o = N.new("ShaderNodeOutputMaterial"); uv = N.new("ShaderNodeUVMap"); mp = N.new("ShaderNodeMapping"); mp.inputs["Location"].default_value = (off, 0, 0); mp.inputs["Scale"].default_value = (rep, 1, 1); t = N.new("ShaderNodeTexImage"); t.image = im; e = N.new("ShaderNodeEmission"); tr = N.new("ShaderNodeBsdfTransparent"); mx = N.new("ShaderNodeMixShader"); v = N.new("ShaderNodeVertexColor"); v.layer_name = "Col"; mu = N.new("ShaderNodeMath"); mu.operation = "MULTIPLY"
    L.new(uv.outputs[0], mp.inputs[0]); L.new(mp.outputs[0], t.inputs[0]); L.new(t.outputs[0], e.inputs[0]); e.inputs[1].default_value = power * .15; L.new(t.outputs[1], mu.inputs[0]); L.new(v.outputs[0], mu.inputs[1]); L.new(mu.outputs[0], mx.inputs[0]); L.new(tr.outputs[0], mx.inputs[1]); L.new(e.outputs[0], mx.inputs[2]); L.new(mx.outputs[0], o.inputs[0]); return m
def ribbon(name, path, out, wid, fade, mat, n=260, wob=.05, seed=0, link=True):
    """path: control points of the hot edge; out: which way the flames rise; wid: height of the flames along it."""
    t = np.linspace(0, 1, n); k = np.linspace(0, 1, len(path)); P = CubicSpline(k, path)(t); O = CubicSpline(k, out)(t); O /= np.linalg.norm(O, axis=1, keepdims=True); w = CubicSpline(k, wid)(t); a = np.interp(t, np.linspace(0, 1, len(fade)), fade); T_ = np.gradient(P, axis=0); T_ /= np.linalg.norm(T_, axis=1, keepdims=True); S = np.cross(T_, O); r = np.random.default_rng(seed); ph = r.uniform(0, 6.283, 4); rows = 9; V, U, C = [], [], []; ln = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))] / 5.2
    for j in range(rows):
        f = j / (rows - 1); swirl = f ** 1.4 * wob * 4 * (np.sin(t * 31 + ph[0]) + .6 * np.sin(t * 57 + ph[1])); V.append(P + O * (w * (f - .06) * (1 + .22 * np.sin(t * 23 + ph[2])))[:, None] + S * swirl[:, None]); U.append(np.stack([ln, np.full(n, f)], 1)); C.append(a)
    V, U, C = np.concatenate(V), np.concatenate(U), np.concatenate(C); F = [[j * n + i, j * n + i + 1, (j + 1) * n + i + 1, (j + 1) * n + i] for j in range(rows - 1) for i in range(n - 1)]; me = bpy.data.meshes.new(name); me.from_pydata(V.tolist(), [], F); me.uv_layers.new(name="UVMap").data.foreach_set("uv", U[np.array(F).ravel()].ravel()); me.color_attributes.new("Col", "FLOAT_COLOR", "POINT").data.foreach_set("color", np.stack([C, C, C, np.ones(len(C))], 1).astype("f4").ravel()); me.materials.append(mat); me.shade_smooth(); ob = bpy.data.objects.new(name, me); link and bpy.context.collection.objects.link(ob); return ob
# ---------------- the two fighters
def tint_all(objs, cols):
    for o in objs:
        key = next((k for k in cols if o.name.startswith(k)), "x"); spec = cols[key]
        if isinstance(spec, tuple): c, r, mt = spec; o.data.materials.clear(); o.data.materials.append(cloth(f"{key}_{c[0]}", c, r, mt)); o.data.shade_smooth()
        else:
            subdivide(o, 2); v = get(o); fo = dict(skirt=.004, shirt=.0065, trousers=.0095, boots=.006, jerkin=.0035).get(key, 0); put(o, v + normals(o) * (.004 + fo * folds(v + 2))[:, None]); dress(o, spec, tint=.7, var=.06, scale=3.4)
def cloth(name, c, r, mt):
    m = plain(name, c, r, mt); N, L = m.node_tree.nodes, m.node_tree.links; t = N.new("ShaderNodeTexNoise"); t.inputs["Scale"].default_value = 60; t.inputs["Detail"].default_value = 5; b = N.new("ShaderNodeBump"); b.inputs["Strength"].default_value = .35; b.inputs["Distance"].default_value = .006; tc = N.new("ShaderNodeTexCoord"); L.new(tc.outputs["Object"], t.inputs[0]); L.new(t.outputs[0], b.inputs["Height"]); L.new(b.outputs[0], N["Principled BSDF"].inputs["Normal"]); return m
def fighter(path, keep, cols, action, frame, loc, yaw):
    before = set(bpy.data.objects); bpy.ops.import_scene.gltf(filepath=path); new = [o for o in bpy.data.objects if o not in before]; arm = [o for o in new if o.type == "ARMATURE"][0]; ms = []
    for o in new:
        if o.type == "MESH":
            if o.name.split(".")[0] in keep: ms.append(o)
            else: bpy.data.objects.remove(o)
    tint_all(ms, cols); arm.animation_data_create(); act = [a for a in bpy.data.actions if a.name.split(".")[0] == action][-1]; arm.animation_data.action = act
    if getattr(act, "slots", None): arm.animation_data.action_slot = act.slots[0]
    bpy.context.scene.frame_set(int(frame)); bpy.context.view_layer.update(); keep_ = {b.name: b.matrix_basis.copy() for b in arm.pose.bones}; arm.animation_data_clear(); [setattr(b, 'matrix_basis', keep_[b.name]) for b in arm.pose.bones]; arm.rotation_mode = "XYZ"; root = arm; root.location = loc; root.rotation_euler = (0, 0, yaw); bpy.context.view_layer.update(); return arm, ms
cols = dict(hair=((.012, .010, .010), .45, 0), skin=((.52, .33, .24), .5, 0), shirt=((.055, .058, .072), .85, 0), jerkin=((.060, .040, .030), .6, 0), trousers=((.035, .032, .034), .85, 0), boots=((.075, .042, .026), .55, 0), belt=((.13, .07, .04), .5, 0), bracers=((.085, .048, .030), .5, 0), brows=((.012, .01, .01), .6, 0), eyes=((.7, .7, .7), .2, 0), x=((.1, .1, .1), .6, 0))
LE, DK, BL, WO = C_("leather", "leather", (.50, .48, .46), .8), C_("dark", "leather", (.26, .28, .30), .8), C_("blue", "linen", (.10, .13, .19), 1.2), C_("wool", "linen", (.13, .10, .085), 1.2); cols.update(shirt=BL, jerkin=C_("vest", "linen", (.085, .10, .14), 1.), skirt=C_("tunic", "linen", (.085, .10, .14), 1.), trousers=WO, boots=DK, belt=LE, bracers=DK)
FR = float(os.environ.get("FRAME", 18)); ACT = os.environ.get("ACT", "ual_slash"); YAW = float(os.environ.get("YAW", 100))
arm, ms = fighter(HERO, {"belt", "boots", "bracers", "brows", "eyes", "hair_short", "jerkin", "shirt", "skin", "skirt", "trousers"}, cols, ACT, FR, (-.75, 0, 0), math.radians(YAW))
foe_c = dict(cols, trousers=WO, shirt=WO, belt=LE, boots=DK, plate=((.20, .18, .17), .38, .9), pauldrons=((.22, .19, .17), .36, .9), greaves=((.18, .16, .15), .4, .9), bracers=((.18, .16, .15), .4, .9), jerkin=LE); foe, fs = fighter(HERO.replace("hero.glb", "folk_m.glb"), {"belt", "boots", "bracers", "brows", "eyes", "greaves", "jerkin", "pauldrons", "plate", "shirt", "skin", "trousers"}, foe_c, "ready" if any(a.name.startswith("ready.") for a in bpy.data.actions) else "guard", 7, (.62, 2.0, 0), math.radians(-14))
# a long low lunge, sword arm thrown back
for b_, c_, d_ in (("thigh_l", "calf_l", (.80, -.12, -.58)), ("calf_l", "foot_l", (-.12, 0, -1)), ("thigh_r", "calf_r", (-.62, -.05, -.78)), ("calf_r", "foot_r", (-.86, 0, -.50))): aim(arm, b_, c_, d_)
turn(arm, "spine_01", (arm.matrix_world.to_3x3().inverted() @ Vector((0, 1, 0))), 8)
for b_, c_, d_ in (("clavicle_r", "upperarm_r", (-.75, -.5, .3)), ("upperarm_r", "lowerarm_r", (-.93, -.22, .20)), ("lowerarm_r", "hand_r", (-.95, -.10, .22)), ("upperarm_l", "lowerarm_l", (.62, -.55, -.55)), ("lowerarm_l", "hand_l", (-.62, -.60, .38))): aim(arm, b_, c_, d_)
aim(arm, "head", "head", (0, 0, 1)) if False else None
for sd_, d_ in (("l", (.86, 0, -.50)), ("r", (.55, 0, -.83))): aim(arm, f"foot_{sd_}", f"ball_{sd_}", d_)
arm.location.z -= min(where(arm, "ball_l")[2], where(arm, "ball_r")[2]) - .035; bpy.context.view_layer.update()
for n_, dg in (("01", 55), ("02", 65), ("03", 40)):
    for f_ in ("index", "middle", "ring", "pinky"): turn(arm, f"{f_}_{n_}_r", tuple((arm.pose.bones["index_01_r"].matrix.translation - arm.pose.bones["pinky_01_r"].matrix.translation).normalized()), dg)
# helmet for the armoured man, made in his rest pose and carried by the head bone
hz = foe.data.bones["head"].head_local; q_ = np.linspace(0, 2 * np.pi, 41); prof = [(-.045, .112), (.0, .118), (.045, .120), (.09, .117), (.125, .104), (.155, .078), (.175, .042), (.186, .004)]; HV = []
for z_, r_ in prof: HV.append(np.stack([np.sin(q_) * r_ * .88, .025 - np.cos(q_) * r_ * (1.02 + .06 * (np.cos(q_) > .5) * (z_ < .09)), 0 * q_ + z_], 1) + A(hz) * [1, 1, 1] + [0, -.010, .02])
HV = np.concatenate(HV); HF = [[a * 41 + b, a * 41 + b + 1, (a + 1) * 41 + b + 1, (a + 1) * 41 + b] for a in range(7) for b in range(40) if not (a in (0, 1) and (b < 5 or b > 34) and not (b < 1 or b > 38))]
me = bpy.data.meshes.new("helm"); me.from_pydata(HV.tolist(), [], HF); hm_ = bpy.data.objects.new("helm", me); bpy.context.collection.objects.link(hm_); me.materials.append(cloth("helm", (.22, .19, .17), .34, .95)); me.shade_smooth(); hm_.modifiers.new("t", "SOLIDIFY").thickness = .006; hm_.vertex_groups.new(name="head").add(list(range(len(HV))), 1, "REPLACE"); hm_.parent = foe; hm_.modifiers.new("Armature", "ARMATURE").object = foe
K = Kit(2); K.beam("m", A(hz) + [0, -.115, .135], A(hz) + [0, .15, .17], .012, .035, [0, 0, 1], bevel=.004)
for o_ in K.finish("crest", {"m": me.materials[0]}): o_.vertex_groups.new(name="head").add(list(range(len(o_.data.vertices))), 1, "REPLACE"); o_.parent = foe; o_.modifiers.new("Armature", "ARMATURE").object = foe
if os.environ.get("POSE"): shoot(f"{OUT}/pose.png", (-.2, -6.2, 1.5), (0, .6, .95), 42, (900, 560), 12, sun_power=4, sky_power=1.2); print("hand", (arm.matrix_world @ arm.pose.bones["hand_r"].matrix).translation, "bones ok"); sys.exit()
hm = arm.matrix_world @ arm.pose.bones["hand_r"].matrix; hand = np.array(hm.translation); el = np.array((arm.matrix_world @ arm.pose.bones["lowerarm_r"].matrix).translation); tip = np.array([-2.72, .10, 2.02]); bd = unit(tip - hand); grip = hand + unit(hand - el) * .075; bl = 1.42; nrm = unit(np.cross(bd, [0, 1, .1])); flat = np.cross(bd, nrm)
def blade(o2):   # long sword along bd
    B = np.stack([nrm, flat, bd], 1); V = []; F = []
    for z, w, t in ((.10, .030, .006), (.5, .026, .005), (bl - .22, .021, .004), (bl, .0008, .0005)): V += [grip + B @ np.array(q) for q in ((w, 0, z), (0, t, z), (-w, 0, z), (0, -t, z))]
    F = [[4 * i + j, 4 * i + (j + 1) % 4, 4 * i + 4 + (j + 1) % 4, 4 * i + 4 + j] for i in range(3) for j in range(4)]; me = bpy.data.meshes.new("blade"); me.from_pydata(V, [], F); me.materials.append(plain("steel", (.62, .63, .66), .16, 1)); bpy.context.collection.objects.link(bpy.data.objects.new("blade", me)); K = Kit(3); K.beam("g", grip - bd * .16, grip + bd * .07, .030, .030, nrm, bevel=.006); K.beam("m", grip - nrm * .13 + bd * .085, grip + nrm * .13 + bd * .085, .028, .024, bd, bevel=.007); K.box("m", grip - bd * .185, (.045, .045, .045), bevel=.012); K.finish("hilt", {"g": plain("grip", (.05, .03, .02), .6), "m": plain("brass", (.30, .22, .13), .3, 1)})
blade(0)
# ---------------- the sweep of fire: from the sword tip, low in front, up the right and round behind to the clash
A = np.array; tipw = grip + bd * bl
sweep = [tipw - bd * .06, A([-2.55, -.55, 1.28]), A([-1.75, -1.35, .66]), A([-.45, -1.70, .36]), A([.95, -1.25, .34]), A([1.95, -.25, .66]), A([2.10, .75, 1.25]), A([1.45, 1.20, 1.80])]; so = [A([.35, 0, .4]), A([.7, .1, .7]), A([.45, .1, .9]), A([.1, .1, 1]), A([.1, 0, 1]), A([.35, 0, .9]), A([.55, 0, .8]), A([.3, .1, .9])]; sw = [.20, .50, .46, .40, .52, .74, .78, .45]
back = [A([1.35, 1.25, 1.78]), A([.75, 1.6, 2.02]), A([.0, 1.9, 2.20]), A([-.8, 1.9, 2.36]), A([-1.7, 1.6, 2.22]), A([-2.3, 1.2, 2.0])]; bo = [A([.2, 0, 1]), A([-.1, 0, 1]), A([.1, 0, 1]), A([-.1, 0, 1]), A([.1, 0, 1]), A([-.2, 0, .9])]; bw = [.62, .60, .62, .50, .36, .12]
R = [ribbon("fire_sweep", sweep, so, sw, [.8, 1, 1, 1, 1, 1, 1, .9], fire("fire_a", imgs[0], 8)), ribbon("fire_sweep_core", sweep, so, [x * .55 for x in sw], [1, 1, 1, 1, 1, 1, 1, .9], fire("fire_b", imgs[1], 13, .37), wob=.03, seed=2), ribbon("fire_sweep_under", sweep, [-o * [1, 1, .6] + [.25, 0, 0] for o in so], [x * .42 for x in sw], [.2, .8, .9, .8, .8, .9, 1, .6], fire("fire_c", imgs[1], 6, .71), seed=3), ribbon("fire_back", back, bo, bw, [1, 1, 1, .9, .7, 0], fire("fire_d", imgs[0], 8, .55), wob=.07, seed=4), ribbon("fire_back_core", back, bo, [x * .5 for x in bw], [1, 1, 1, .8, .4, 0], fire("fire_e", imgs[1], 12, .12), seed=5), ribbon("fire_blade", [grip + bd * .30, grip + bd * .7, grip + bd * 1.1, tipw], [A([.12, 0, -.9])] * 4, [.10, .26, .42, .50], [0, .7, 1, 1], fire("fire_f", imgs[0], 7, .23), n=80, wob=.02, seed=6)]
burst = A([.70, 1.45, 1.80])
for i in range(15): a = i * 6.283 / 15 + rng.normal(0, .12); d = A([math.cos(a), -.35 * rng.random(), math.sin(a)]); L_ = rng.uniform(.38, .95); sd = np.cross(d, [0, 1, 0]); R.append(ribbon(f"burst{i}", [burst + d * .02, burst + d * L_ * .5 + sd * .06, burst + d * L_ + sd * rng.normal(0, .15)], [sd] * 3, [.20, .22, .05], [1, .9, 0], fire(f"fire_g{i}", imgs[i % 2], 9, rng.random()), n=50, wob=.03, seed=i))
# sparks: short bright streaks thrown off the arc
sp = plain("spark", (1, .24, .03), 1, 0, 2.6); K = Kit(8); allp = np.concatenate([CubicSpline(np.linspace(0, 1, len(q)), q)(np.linspace(0, 1, 300)) for q in (sweep, back)] + [np.repeat(burst[None], 260, 0)])
for i in range(620): p = allp[rng.integers(len(allp))] + rng.normal(0, .30, 3) * rng.uniform(.3, 1.7) + [0, 0, .15]; v = unit(p - [0, .2, 1.1] + rng.normal(0, .5, 3)); l = rng.lognormal(-3.3, .7); p[2] > .03 and K.beam("s", p, p + v * l, .0030 * rng.uniform(.5, 1.5), .0030, [0, 1, .1], bevel=0)
K.finish("sparks", {"s": sp})
if not QUICK: export(f"{OUT}/fire_sword_ribbons.glb", R[:6])
# ---------------- night forest
soil = plain("soil", (.040, .026, .017), .62); N, L = soil.node_tree.nodes, soil.node_tree.links; t = N.new("ShaderNodeTexNoise"); t.inputs["Scale"].default_value = 3.2; t.inputs["Detail"].default_value = 11; tc = N.new("ShaderNodeTexCoord"); L.new(tc.outputs["Object"], t.inputs[0]); b = N.new("ShaderNodeBump"); b.inputs["Strength"].default_value = .9; b.inputs["Distance"].default_value = .10; L.new(t.outputs[0], b.inputs["Height"]); L.new(b.outputs[0], N["Principled BSDF"].inputs["Normal"]); rr = N.new("ShaderNodeMapRange"); rr.inputs[1].default_value = .35; rr.inputs[2].default_value = .6; rr.inputs[3].default_value = .25; rr.inputs[4].default_value = .85; L.new(t.outputs[0], rr.inputs[0]); L.new(rr.outputs[0], N["Principled BSDF"].inputs["Roughness"])
xs = np.linspace(-22, 22, 200); X, Y = np.meshgrid(xs, xs + 12); r2 = np.hypot(X, Y); Z = (np.sin(X * 1.3 + np.sin(Y * .9)) * np.cos(Y * 1.1)) * .05 * np.clip(r2 / 3 - .6, 0, 4) - .01; I = np.arange(40000).reshape(200, 200); me = bpy.data.meshes.new("soil"); me.from_pydata(np.stack([X, Y, Z], -1).reshape(-1, 3).tolist(), [], np.stack([I[:-1, :-1], I[:-1, 1:], I[1:, 1:], I[1:, :-1]], -1).reshape(-1, 4).tolist()); me.materials.append(soil); me.shade_smooth(); bpy.context.collection.objects.link(bpy.data.objects.new("soil", me))
bark = textured("lb_oak", f"{TEX}/lb_oak", (.34, .27, .23), 2.2); BK = Kit(9)
def trunk(x, y, r, h=11):
    k, rows = 20, 26; ph = rng.uniform(0, 6.283, 4); V = []
    for i in range(rows):
        z = h * (i / (rows - 1)) ** 1.6; a = np.arange(k + 1) * 6.283 / k; rad = r * (1 - .035 * z) * (1 + 1.0 * np.exp(-z * 2.0) * (.6 + .4 * np.cos(a * 5 + ph[0])) + .05 * np.sin(a * 9 + ph[1]) + .04 * np.sin(z * 2 + ph[2])); V.append(np.stack([x + np.cos(a) * rad, y + np.sin(a) * rad, np.full(k + 1, z - .1)], 1))
    V = np.concatenate(V); F = [[i * (k + 1) + j, i * (k + 1) + j + 1, (i + 1) * (k + 1) + j + 1, (i + 1) * (k + 1) + j] for i in range(rows - 1) for j in range(k)]; q = np.array(F); U = np.stack([np.tile(np.arange(k + 1) / k * 3, rows), V[:, 2] * .5], 1); me = bpy.data.meshes.new("trunk"); me.from_pydata(V.tolist(), [], F); me.uv_layers.new(name="UVMap").data.foreach_set("uv", U[q.ravel()].ravel()); me.color_attributes.new("Col", "BYTE_COLOR", "CORNER").data.foreach_set("color", np.full(q.size * 4, .55)); me.materials.append(bark); me.shade_smooth(); bpy.context.collection.objects.link(bpy.data.objects.new("trunk", me))
trunk(-3.9, 2.6, .46); trunk(2.6, 4.6, .42); trunk(4.9, 3.4, .40)
for i in range(95): y = rng.uniform(7, 30); trunk(rng.uniform(-1, 1) * (4 + y * .55), y, rng.uniform(.16, .42))
leafm = plain("fern", (.030, .055, .020), .6); V, F = [], []
for i in range(4200):
    x, y = rng.uniform(-7, 7), rng.uniform(-1.5, 9)
    if x * x / 9 + (y - .4) ** 2 / 5 < 1.0: continue
    for j in range(9): a = rng.uniform(0, 6.283); d = A([math.cos(a), math.sin(a), 0]); s = A([-d[1], d[0], 0]) * .007; h = rng.uniform(.12, .38); o = len(V); V += [A([x, y, 0]) - s, A([x, y, 0]) + s, A([x, y, h * .7]) + d * h * .22 + s * .8, A([x, y, h]) + d * h * .7]; F.append([o, o + 1, o + 2, o + 3])
me = bpy.data.meshes.new("fern"); me.from_pydata(np.array(V).tolist(), [], F); me.materials.append(leafm); bpy.context.collection.objects.link(bpy.data.objects.new("fern", me))
def lamp(p, w, c=(1, .42, .16), s=.25): l = bpy.data.lights.new("l", "POINT"); l.energy = w * .42; l.color = c; l.shadow_soft_size = s; o = bpy.data.objects.new("l", l); o.location = p; o.visible_camera = False; bpy.context.collection.objects.link(o)
for p, w in ((burst + [0, -.5, .1], 190), (A([-2.3, -.7, 1.1]), 55), (A([-.4, -1.9, .55]), 60), (A([1.8, -.5, .9]), 95), (A([-.8, 1.9, 2.5]), 60)): lamp(p, w)
V = bpy.data.worlds.new("w"); bpy.context.scene.world = V; S = bpy.context.scene; S.cycles.transparent_max_bounces = 32
shoot(f"{OUT}/raw.exr" if False else f"{OUT}/fire_sword.png", (-.10, -6.6, 1.55), (-.10, .4, 1.22), 40, (1120, 630) if QUICK else (1600, 900), 28 if QUICK else 72, sun=(40, 0, 150), sun_power=.22, sun_colour=(.45, .60, 1), sky=(.035, .055, .10), sky_power=.8, exposure=.35, look="None")
im = np.asarray(Image.open(f"{OUT}/fire_sword.png").convert("RGB")).astype(float) / 255; hot = np.clip(im - .70, 0, 1) * [1, .62, .34]; k = im.shape[1] / 1600; glow = sum(gaussian_filter(hot, (s * k, s * k, 0)) * w for s, w in ((5, .35), (22, .35), (80, .55))); im = 1 - (1 - im) * (1 - np.clip(glow, 0, 1)); Image.fromarray((np.clip(im, 0, 1) * 255).astype("u1")).save(f"{OUT}/fire_sword.png")
