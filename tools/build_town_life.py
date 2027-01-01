"""Things townspeople carry (skinned to a hand) and things that make a street look lived in.
Usage: build_town_life.py <folder with folk_m.glb> <out folder>.  Writes carry_*.glb (hero skeleton) and life_*.glb (plain)."""
import sys, os, math
import numpy as np, bpy
SRC, OUT = sys.argv[1:3]; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); os.makedirs(OUT, exist_ok=True)
import build_townsfolk as T
from build_townsfolk import A, unit, WOOD, LEATHER, STEEL, GOLD, STRAW, DARK
R = np.random.default_rng(4); WICKER = (.36, .20, .085)
def export(p, name, rig):
    obs = []
    for slot in ("kit", "cloth", "leather", "metal"):
        pp = [q for q in p.parts if q["slot"] == slot]
        if not pp: continue
        V = np.concatenate([q["v"] for q in pp]); C = np.concatenate([q["c"] for q in pp]); W = np.concatenate([q["w"] for q in pp]); F = []; off = 0
        for q in pp: F += [[i + off for i in f] for f in q["F"]]; off += len(q["v"])
        me = bpy.data.meshes.new(slot); me.from_pydata(V.tolist(), [], F); o = bpy.data.objects.new(slot, me); bpy.context.collection.objects.link(o); m = bpy.data.materials.get(slot) or bpy.data.materials.new(slot); me.materials.append(m); me.color_attributes.new("Col", "FLOAT_COLOR", "POINT").data.foreach_set("color", np.c_[C, np.ones(len(C))].astype("f4").ravel()); uv = []
        for q in me.polygons: w = V[list(q.vertices)]; nr = np.abs(A(q.normal)); a = 0 if nr[0] > nr[1] else 1; uv += [(k[1 - a] * 1.6, k[2] * 1.6) if nr[2] < .8 else (k[0] * 1.6, k[1] * 1.6) for k in w]
        me.uv_layers.new(name="UVMap").data.foreach_set("uv", A(uv).ravel()); me.shade_smooth() if name.startswith("life_hen") else me.shade_auto_smooth() if hasattr(me, "shade_auto_smooth") else None
        if rig: [o.vertex_groups.new(name=b).add(np.nonzero(W[:, j])[0].tolist(), 1., "REPLACE") for j, b in enumerate(p.names) if W[:, j].max() > 0]
        obs.append(o)
    bpy.ops.object.select_all(action="DESELECT"); [o.select_set(True) for o in obs]; bpy.context.view_layer.objects.active = obs[0]
    if len(obs) > 1: bpy.ops.object.join()
    o = bpy.context.object; o.name = o.data.name = name
    if rig: o.parent = p.arm; o.modifiers.new("Armature", "ARMATURE").object = p.arm; p.arm.select_set(True)
    for a in list(bpy.data.actions): bpy.data.actions.remove(a)
    bpy.ops.export_scene.gltf(filepath=f"{OUT}/{name}.glb", export_format="GLB", use_selection=True, export_animations=False, export_vertex_color="ACTIVE", export_all_vertex_colors=False); print("BUILT", name, sum(len(q.vertices) - 2 for q in o.data.polygons)); bpy.data.objects.remove(o); p.parts = []
p = T.Person("Grocer"); J = p.J
def palm(d):
    q = lambda b: J[f"{b}_{d}"]; c = (q("index_01") + q("pinky_01") + q("index_02") + q("pinky_02")) / 4; grip = unit(q("index_01") - q("pinky_01")); f = unit(q("middle_01") - q("hand")); n = np.cross(grip, f); n = unit(n if n @ (q("thumb_03") - q("middle_01")) > 0 else -n); return c + n * .024, grip, f, n
def orb(slot, c, r, col, w=None, k=8, sq=(1, 1, 1)):
    t = np.linspace(0, np.pi, k); a = np.linspace(0, 2 * np.pi, k + 3); G = [np.stack([np.sin(q) * np.cos(a) * r * sq[0], np.sin(q) * np.sin(a) * r * sq[1], np.full(len(a), np.cos(q) * r * sq[2])], 1) + c for q in t]; n = len(a); V = A(G).reshape(-1, 3); p.put(slot, V, [[i * n + j, (i + 1) * n + j, (i + 1) * n + j + 1, i * n + j + 1] for i in range(k - 1) for j in range(n - 1)], col, w)
def woven(c, U, X, Y, prof, col, w, seg=30):                                     # basket wall in any frame
    a = np.linspace(0, 2 * np.pi, seg + 1); rows = []
    for i, (r, z) in enumerate(prof): q = r * (1 + .025 * np.sin(a * 12 + math.pi * (i % 2))); rows.append(c + U * z + (np.cos(a) * q)[:, None] * X * 1.25 + (np.sin(a) * q)[:, None] * Y)
    p.grid("kit", rows, A(col) * (1 + .12 * R.standard_normal((len(prof) * (seg + 1), 1))), .008, w)
def carried():
    for name, goods in (("carry_basket", "bread"), ("carry_greens", "greens")):
        c, g, f, n = palm("l"); w = "hand_l"; X, Y = g, n; h = .30; b = c + f * h; prof = list(zip(np.interp(np.linspace(0, 1, 12), [0, .5, 1], [.095, .128, .138]), np.linspace(.10, -.06, 12))); woven(b, f, X, Y, prof, WICKER, w); p.grid("kit", [[b + f * .095 + (math.cos(a) * X * 1.25 + math.sin(a) * Y) * r for a in np.linspace(0, 2 * np.pi, 21)] for r in (.002, .10)], A(WICKER) * .7, .006, w); p.tube("kit", [b - f * .055 + (X * 1.25 * math.cos(q)) * .138 - f * math.sin(q) * .245 for q in np.linspace(0, np.pi, 14)], .009, A(WICKER) * .85, w)
        for i in range(11 if goods == "bread" else 20): q, r = R.uniform(0, 6.28), .085 * math.sqrt(R.random()); at = b - f * (.02 + R.uniform(0, .05)) + X * r * 1.2 * math.cos(q) + Y * r * math.sin(q); orb("kit", at, .042 if goods == "bread" else .032, ((.50, .26, .09), (.58, .34, .13))[i % 2] if goods == "bread" else ((.10, .22, .05), (.45, .07, .03), (.55, .28, .04), (.16, .30, .08))[i % 4], w, 7, (1.35, .8, .8) if goods == "bread" else (1, 1, .9))
        if goods == "bread": p.grid("cloth", [[b - f * (.05 - .06 * abs(t)) + X * t * .17 + Y * s * .12 for t in np.linspace(-1, 1, 7)] for s in (-1.05, -.6, -.35)], (.62, .56, .46), .004, w)
        export(p, name, True)
    c, g, f, n = palm("r"); w = "hand_r"; b = c + f * .40; a = np.linspace(0, 2 * np.pi, 19)
    p.grid("kit", [b + f * z + (np.cos(a)[:, None] * g + np.sin(a)[:, None] * n) * r for r, z in ((.125, -.13), (.118, -.02), (.105, .13))], WOOD, .012, w); p.grid("kit", [b + f * .12 + (np.cos(a)[:, None] * g + np.sin(a)[:, None] * n) * r for r in (.002, .10)], WOOD, .01, w); p.grid("kit", [b - f * .085 + (np.cos(a)[:, None] * g + np.sin(a)[:, None] * n) * r for r in (.002, .116)], (.10, .16, .19), .004, w)
    for z in (-.09, .07): p.grid("metal", [b + f * (z + q) + (np.cos(a)[:, None] * g + np.sin(a)[:, None] * n) * (.130 - .05 * (z + .13)) for q in (-.013, .013)], STEEL, .004, w)
    p.tube("metal", [b - f * .12 + g * .128 * math.cos(q) - f * .275 * math.sin(q) for q in np.linspace(0, np.pi, 13)], .005, STEEL, w); export(p, "carry_bucket", True)
    p.tube("kit", [c - g * .13, c - g * .02, c + g * .06], [.016, .015, .015], LEATHER, w); orb("kit", c - g * .145, .024, WOOD, w); p.tube("kit", [c + g * .065 - f * .10, c + g * .065, c + g * .065 + f * .10], .014, WOOD, w)
    p.grid("kit", [[c + g * z + f * s * h_ for s in (-1, 1)] for z, h_ in ((.07, .026), (.4, .024), (.72, .021), (.82, .010), (.84, .001))], A(WOOD) * 1.7, .016, w); export(p, "carry_practice_sword", True)
    c, g, f, n = palm("l"); g = unit(A([-.717, -.697, -.018])); f = unit(f - g * (f @ g)); w = "hand_l"; p.tube("kit", [c - g * 1.27, c, c + g * 1.05]  # upright in the torch pose
        , .015, WOOD, w, 9); t = c + g * 1.0
    p.tube("metal", [t - g * .05, t + g * .10], .021, STEEL, w); p.grid("metal", [[t + g * z + f * s * h_ for s in (-1, 0, 1)] for z, h_ in ((.08, .014), (.16, .030), (.40, .001))], STEEL, .010, w)
    p.grid("metal", [[t + g * (y * .5) + f * x for y in np.linspace(-1, 1, 9) * k] for x, k in ((.015, .07), (.06, .08), (.12, .15), (.165, .22), (.185, .24))], STEEL, .006, w); p.grid("metal", [[t + g * y - f * x for y in (-k, k)] for x, k in ((.015, .035), (.08, .022), (.15, .002))], STEEL, .008, w); export(p, "carry_halberd", True)
Z = A([0, 0, 1.]); I3 = np.eye(3); B = lambda c, s, col=WOOD, slot="kit", a=0.: p.box(slot, A(c, float), s, [[math.cos(a), math.sin(a), 0], [-math.sin(a), math.cos(a), 0], [0, 0, 1]], A(col) * R.uniform(.82, 1.15), "pelvis")
def lath(slot, c, prof, col, seg=20): p.lathe(slot, A(c, float), prof, col, "pelvis", seg)
FLOWERS = ((.62, .06, .08), (.75, .42, .06), (.48, .16, .45), (.72, .66, .58), (.16, .22, .52), (.70, .22, .28))
def plant(c, rx, ry, h, n, hues):
    for i in range(n):
        q, r = R.uniform(0, 6.28), math.sqrt(R.random()); b = A(c) + [math.cos(q) * r * rx, math.sin(q) * r * ry, 0]; t = b + [math.cos(q) * r * rx * .5, math.sin(q) * r * ry * .5, h * R.uniform(.6, 1.1)]; m = (b + t) / 2 + R.normal(0, .015, 3); g = A((.075, .17, .04)) * R.uniform(.7, 1.4); p.tube("kit", [b, m, t], .004, g, "pelvis", 4)
        for k in range(5): d = unit(R.normal(size=3) * [1, 1, .5]); s = b + (t - b) * R.uniform(.25, .85); x = unit(np.cross(d, Z + .01)); p.put("kit", [s, s + d * .045 + x * .022, s + d * .095, s + d * .045 - x * .022], [[0, 1, 2, 3], [3, 2, 1, 0]], g * 1.2, "pelvis")
        if i % 5: 
            col = A(hues[i % len(hues)]) * R.uniform(.8, 1.15); V = [t + [0, 0, .008]]; F = []
            for k in range(6): a = k * 1.047 + q; V += [t + [math.cos(a - .45) * .034, math.sin(a - .45) * .034, .010], t + [math.cos(a) * .062, math.sin(a) * .062, .004], t + [math.cos(a + .45) * .034, math.sin(a + .45) * .034, .010]]; j = 1 + 3 * k; F += [[0, j, j + 1, j + 2], [j + 2, j + 1, j, 0]]
            p.put("kit", V, F, col, "pelvis", wear=.02); orb("kit", t + [0, 0, .011], .009, (.60, .38, .05), "pelvis", 5)
def heap(c, rx, ry, n, r, cols, sq=(1, 1, 1), lift=.10):
    for i in range(n): q, u = R.uniform(0, 6.28), math.sqrt(R.random()); orb("kit", A(c) + [math.cos(q) * u * rx, math.sin(q) * u * ry, lift * (1 - u * u) + R.uniform(0, .015)], r * R.uniform(.85, 1.12), A(cols[i % len(cols)]) * R.uniform(.85, 1.15), "pelvis", 7, sq)
def street():
    for y in (-.11, .11): B((0, y, .45), (1.7, .19, .05))
    for x in (-.66, .66): B((x, 0, .21), (.07, .34, .42)); B((x, 0, .10), (.05, .40, .05))
    B((0, 0, .27), (1.3, .05, .07)); export(p, "life_bench", False)
    lath("kit", (0, 0, 0), [(.26, 0), (.31, .10), (.33, .22), (.32, .38), (.295, .38), (.29, .33), (.001, .32)], WOOD); [lath("metal", (0, 0, 0), [(r, z), (r, z + .04)], A(STEEL) * .5) for r, z in ((.312, .05), (.335, .28))]; plant((0, 0, .32), .24, .24, .27, 80, FLOWERS); export(p, "life_flower_tub", False)
    [B(c, s) for c, s in (((0, -.13, .13), (1.25, .03, .22)), ((0, .13, .13), (1.25, .03, .22)), ((-.62, 0, .13), (.03, .28, .22)), ((.62, 0, .13), (.03, .28, .22)))]; B((0, 0, .19), (1.2, .24, .04), DARK); plant((0, 0, .20), .56, .11, .20, 90, FLOWERS[:4]); export(p, "life_flower_box", False)
    for name, n, r, cols, sq in (("life_apples", 60, .043, ((.48, .05, .03), (.50, .12, .04), (.42, .36, .06)), (1, 1, .92)), ("life_cabbages", 15, .105, ((.13, .27, .06), (.22, .36, .11)), (1, 1, .85)), ("life_roots", 46, .040, ((.60, .23, .03), (.55, .50, .38), (.36, .06, .14)), (1, 2.1, 1)), ("life_loaves", 20, .085, ((.50, .27, .10), (.42, .20, .07), (.60, .37, .16)), (1.5, .8, .7))):
        for y in (-.26, .26): [B((0, y, z), (.86, .025, .09)) for z in (.06, .17)]
        for x in (-.42, .42): [B((x, 0, z), (.025, .54, .09)) for z in (.06, .17)]; [B((x * .98, y, .12), (.05, .05, .25)) for y in (-.235, .235)]
        B((0, 0, .02), (.84, .52, .02)); heap((0, 0, .15), .34, .19, n, r, cols, sq); export(p, name, False)
    for i in range(9): x, y = (i % 5 - 2) * .27 + R.normal(0, .02), (i // 5) * .28; k = R.uniform(.8, 1.25); col = ((.40, .16, .07), (.48, .28, .13), (.10, .22, .24), (.30, .10, .05))[i % 4]; lath("kit", (x, y, 0), [(.06 * k, 0), (.105 * k, .09 * k), (.11 * k, .15 * k), (.07 * k, .23 * k), (.05 * k, .26 * k), (.07 * k, .30 * k), (.055 * k, .30 * k), (.035 * k, .24 * k)], col, 18); lath("kit", (x, y, 0), [(.113 * k, .13 * k), (.113 * k, .155 * k)], (.62, .52, .36), 18)
    export(p, "life_pottery", False)
    # washing between two poles, 6 m
    for x in (-3, 3): p.tube("kit", [[x, 0, -.3], [x, 0, 2.35]], [.045, .035], WOOD, "pelvis", 8)
    line = lambda x: 2.28 - .18 * (1 - (x / 3) ** 2); p.tube("kit", [[x, 0, line(x)] for x in np.linspace(-3, 3, 15)], .006, STRAW, "pelvis", 5); x = -2.6
    for wd, h, col in ((.9, 1.15, (.70, .66, .58)), (.55, .7, (.24, .30, .42)), (.75, .95, (.40, .07, .06)), (1.1, 1.3, (.72, .68, .58)), (.6, .75, (.45, .28, .06)), (.8, .6, (.09, .22, .21))):
        G = [[[x + wd * u, .035 * math.sin(u * 14 + x) * v + .05 * math.sin(v * 3), line(x + wd * u) - h * v - .012 * math.sin(u * 9) * v] for u in np.linspace(0, 1, 15)] for v in np.linspace(0, 1, 9)]; p.grid("cloth", G, col, .005, "pelvis"); x += wd + .08
    export(p, "life_washing", False)
    # pennants across a street: ends at the origin and 12 m along X, sagging
    sag = lambda x: -.75 * (1 - ((x - 6) / 6) ** 2); p.tube("kit", [[x, 0, sag(x)] for x in np.linspace(0, 12, 25)], .009, STRAW, "pelvis", 5)
    for i, x in enumerate(np.arange(.45, 11.6, .46)): col = ((.42, .05, .05), (.62, .38, .07), (.05, .20, .22), (.66, .60, .48), (.07, .14, .32), (.13, .24, .07))[i % 6]; G = [[[x + (u - .5) * .33 * (1 - v * .97), .03 * math.sin(i * 2.1 + v * 3) * v * 2, sag(x) - .42 * v] for u in np.linspace(0, 1, 4)] for v in np.linspace(0, 1, 5)]; p.grid("cloth", G, col, .003, "pelvis")
    export(p, "life_pennants", False)
    # hen
    def hen(name, col):
        orb("kit", A([0, 0, .19]), .10, col, "pelvis", 12, (.85, 1.35, 1.)); p.tube("kit", [[0, -.09, .22], [0, -.135, .30], [0, -.155, .345]], [.060, .036, .028], col, "pelvis", 9); orb("kit", A([0, -.160, .355]), .031, col, "pelvis", 8); p.tube("kit", [[0, -.185, .355], [0, -.215, .347]], [.010, .002], (.60, .34, .05), "pelvis", 5)
        for i in range(4): orb("kit", A([0, -.178 + i * .013, .388 + .006 * math.sin(i * 1.5)]), .011, (.55, .03, .03), "pelvis", 5, (.5, 1, 1.3))
        orb("kit", A([0, -.187, .328]), .010, (.55, .03, .03), "pelvis", 5, (.6, .8, 1.5))
        for s in (-1, 1): orb("kit", A([s * .074, .02, .20]), .072, A(col) * .72, "pelvis", 9, (.35, 1.25, .75)); p.tube("kit", [[s * .035, .01, .11], [s * .038, .012, .01]], .006, (.55, .33, .06), "pelvis", 5); [p.tube("kit", [[s * .038, .012, .008], [s * .038 + math.sin(a) * .035, .012 - math.cos(a) * .04, .004]], .004, (.55, .33, .06), "pelvis", 4) for a in (-.5, 0, .5)]; orb("kit", A([s * .024, -.172, .362]), .005, (.01, .01, .01), "pelvis", 5)
        for i in range(7): a = (i - 3) * .16; p.grid("kit", [[[math.sin(a) * r * .7 + q * .012, .10 + r * .55, .22 + r * (.9 - abs(a) * .4)] for q in (-1, 1)] for r in np.linspace(0, .17, 4)], A(col) * R.uniform(.45, .8), .003, "pelvis")
        export(p, name, False)
    hen("life_hen_red", (.30, .11, .035)); hen("life_hen_white", (.62, .58, .50))
carried(); street()
