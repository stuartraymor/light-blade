"""Light townspeople for busy streets, dressed after 'Riverside Townspeople',
'Hearthhaven Villagers' and 'Mountain Village People'.
Usage: build_townsfolk.py <folder with folk_m/folk_f and *MasterClose glbs> <out folder> [who ...]
Every person is one mesh on the hero skeleton with these slots:
  skin (painted face), eyes, wool (first dye), linen (second dye), kit (own colours)."""
import sys, os, math
import numpy as np, bpy, bmesh
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from scipy.ndimage import gaussian_filter, map_coordinates
from scipy.spatial import cKDTree
from skimage.measure import marching_cubes
SLOTS = ("wool", "linen", "kit", "leather", "hair", "metal", "flesh"); SRC, OUT = sys.argv[1:3]; ONLY = sys.argv[3:]
A = np.array; os.makedirs(OUT, exist_ok=True)
TEAL, WINE, OLIVE, MUSTARD, RUST, CREAM, PLUM, NAVY, SKY, BROWN, WHITE, MOSS = (.030, .125, .135), (.160, .020, .030), (.115, .125, .042), (.36, .195, .045), (.25, .078, .028), (.56, .46, .32), (.115, .042, .100), (.020, .036, .100), (.085, .165, .245), (.125, .070, .038), (.70, .65, .56), (.055, .095, .042)
LEATHER, DARK, STEEL, GOLD, STRAW, FUR, WOOD = (.155, .070, .030), (.050, .028, .018), (.42, .44, .47), (.62, .38, .10), (.62, .44, .17), (.17, .105, .060), (.24, .13, .06)
PEOPLE = {
 # Riverside market women
 "Weaver":   dict(sex="f", face="Merchant", hair=(.10, .045, .020), dress=1, apron="long", head="coif", wool=TEAL, linen=CREAM, laced=1, sleeves="wool"),
 "Baker":    dict(sex="f", face="Innkeeper", hair=(.16, .075, .030), dress=1, apron="bib", head="kerchief", wool=WINE, linen=WHITE, laced=1),
 "Dyer":     dict(sex="f", face="Healer", hair=(.075, .032, .016), dress=1, head="bun", over=.52, wool=MUSTARD, linen=RUST, laced=1, pouch=1, sleeves="kit"),
 "Goodwife": dict(sex="f", face="Merchant", hair=(.055, .030, .020), dress=1, head="scarf", shawl=1, wool=PLUM, linen=MUSTARD, apron="long", sleeves="wool"),
 "Granny":   dict(sex="f", face="Elder", hair=(.50, .48, .45), dress=1, head="kerchief", shawl=1, wool=BROWN, linen=TEAL, apron="long", sleeves="kit"),
 "Forager":  dict(sex="f", face="Healer", hair=(.24, .11, .035), dress=1, head="bun", hood=1, wool=MOSS, linen=RUST, pouch=1, sleeves="kit"),
 # Riverside market men
 "Grocer":   dict(sex="m", face="Wayfarer", hair=(.07, .04, .025), tunic=.60, head="cap", wool=OLIVE, linen=CREAM, beard=0, pouch=1),
 "Carter":   dict(sex="m", face="Farmer", hair=(.12, .06, .03), tunic=.66, head="short", wool=RUST, linen=BROWN, beard=1, pouch=1),
 "Docker":   dict(sex="m", face="Guard", hair=(.04, .025, .018), tunic=.78, head="bandana", wool=BROWN, linen=CREAM, beard=.5, rolled=1),
 "Potter":   dict(sex="m", face="Wayfarer", hair=(.18, .10, .05), tunic=.74, head="cap", wool=MUSTARD, linen=CREAM, beard=0, solid=1, apron="leather", rolled=1),
 "Factor":   dict(sex="m", face="Guard", hair=(.06, .045, .035), tunic=.62, head="short", robe=1, fur=1, wool=NAVY, linen=WINE, beard=.6, pouch=1),
 "Grandad":  dict(sex="m", face="Farmer", hair=(.52, .50, .46), tunic=.52, head="short", hood=1, wool=OLIVE, linen=CREAM, beard=1.3),
 "Reaper":   dict(sex="m", face="Farmer", hair=(.22, .12, .05), tunic=.72, head="straw", wool=SKY, linen=CREAM, beard=.6, rolled=1),
 # Mountain Village People
 "Shepherd": dict(sex="m", face="Wayfarer", hair=(.08, .045, .025), tunic=.58, head="furhat", cloak=1, fur=1, wool=RUST, linen=BROWN, beard=1.2),
 "Spinner":  dict(sex="f", face="Innkeeper", hair=(.20, .09, .035), dress=1, head="bun", cloak=1, fur=1, wool=NAVY, linen=WINE, apron="long", sleeves="kit"),
 # Town watch
 "Watchman": dict(sex="m", face="Guard", hair=(.05, .03, .02), tunic=.70, head="helm", watch=1, wool=NAVY, linen=NAVY, beard=.5),
 # Young ones; the game scales them down
 "Lad":      dict(sex="m", face="Wayfarer", hair=(.12, .055, .025), tunic=.70, head="short", wool=TEAL, linen=CREAM, beard=0, child=1, pouch=1),
 "Lass":     dict(sex="f", face="Merchant", hair=(.27, .12, .04), dress=1, head="braids", wool=RUST, linen=WHITE, apron="bib", child=1),
}
# A second household for every trade, so few people in a street share a face or an outfit.
KIN = {
 "Seamstress": ("Weaver", dict(face="Innkeeper", hair=(.30, .13, .04), wool=PLUM, linen=WHITE, head="bun", apron="bib", tone=(.97, .93, .92), age=.1)),
 "Fishwife": ("Baker", dict(face="Elder", hair=(.20, .17, .14), wool=TEAL, linen=MUSTARD, head="scarf", build=.10, sleeves="linen", age=.6)),
 "Scholar": ("Dyer", dict(face="Merchant", hair=(.018, .013, .010), wool=TEAL, linen=NAVY, head="braids", tone=(.42, .33, .28), over=.40, sleeves="wool", trim=1)),
 "Milkmaid": ("Goodwife", dict(face="Healer", hair=(.42, .25, .09), wool=SKY, linen=WHITE, head="braids", shawl=0, laced=1, sleeves="kit", apron="bib")),
 "Midwife": ("Granny", dict(face="Innkeeper", hair=(.33, .30, .27), wool=WINE, linen=OLIVE, head="coif", build=.12, age=.7)),
 "Herbwife": ("Forager", dict(face="Elder", hair=(.12, .055, .025), wool=RUST, linen=MOSS, head="kerchief", apron="long", tone=(.72, .62, .55), age=.4)),
 "Cooper": ("Grocer", dict(face="Farmer", hair=(.24, .10, .035), wool=TEAL, linen=CREAM, head="short", beard=.9, build=.10, rolled=1)),
 "Drover": ("Carter", dict(face="Wayfarer", hair=(.035, .024, .018), wool=OLIVE, linen=CREAM, head="straw", beard=0, tone=(.62, .52, .45), build=-.05)),
 "Mason": ("Docker", dict(face="Farmer", hair=(.09, .05, .03), wool=OLIVE, linen=CREAM, head="short", beard=.7, build=.08, apron="leather", solid=1)),
 "Tinker": ("Potter", dict(face="Guard", hair=(.30, .27, .24), wool=PLUM, linen=CREAM, head="cap", beard=1.1, apron=None, solid=0, pouch=1, rolled=0, age=.6)),
 "Alderman": ("Factor", dict(face="Farmer", hair=(.36, .34, .31), wool=WINE, linen=NAVY, head="cap", beard=.9, build=.12, age=.7)),
 "Pilgrim": ("Grandad", dict(face="Guard", hair=(.24, .21, .18), wool=BROWN, linen=MOSS, head="short", beard=.8, build=-.05, age=.6)),
 "Ploughboy": ("Reaper", dict(face="Wayfarer", hair=(.34, .19, .07), wool=RUST, linen=WHITE, head="short", beard=0, build=-.07)),
 "Trapper": ("Shepherd", dict(face="Farmer", hair=(.16, .07, .03), wool=MOSS, linen=CREAM, beard=.9, build=.06)),
 "Goatherd": ("Spinner", dict(face="Healer", hair=(.05, .03, .02), wool=RUST, linen=CREAM, head="scarf", tone=(.80, .70, .62))),
 "Sergeant": ("Watchman", dict(face="Farmer", hair=(.28, .25, .22), beard=.9, head="short", age=.5)),
 "Urchin": ("Lad", dict(face="Guard", hair=(.03, .02, .015), wool=RUST, linen=BROWN, head="cap", pouch=0, tone=(.66, .55, .48))),
 "Minnow": ("Lass", dict(face="Healer", hair=(.09, .04, .02), wool=TEAL, linen=CREAM, apron="long", head="kerchief", laced=1)),
}
for _k, (_b, _d) in KIN.items(): PEOPLE[_k] = {**PEOPLE[_b], **_d}
_G = gaussian_filter(np.random.default_rng(2).standard_normal((96, 96, 96)), 1.6, mode="wrap"); _G /= _G.std()
def n3(p, f, off=0): return map_coordinates(_G, (np.asarray(p) * np.asarray(f) + off).T % 96, order=1, mode="grid-wrap")
def unit(v): return v / (np.linalg.norm(v, axis=-1, keepdims=True) + 1e-9)
def sm(x, a, b): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def co(o): v = np.empty(len(o.data.vertices) * 3); o.data.vertices.foreach_get("co", v); return v.reshape(-1, 3)
def nrm(v, F):
    n = np.zeros_like(v)
    for k in (3, 4):
        q = A([f for f in F if len(f) == k], int)
        if len(q): c = np.cross(v[q[:, 1]] - v[q[:, 0]], v[q[:, 2]] - v[q[:, 0]]) + np.cross(v[q[:, 2]] - v[q[:, 0]], v[q[:, -1]] - v[q[:, 0]]); [np.add.at(n, q[:, i], c) for i in range(k)]
    return unit(n)

class Person:
    def __init__(s, who):
        s.who, s.P = who, PEOPLE[who]; P = s.P; s.male = P["sex"] == "m"; s.rng = np.random.default_rng(sum(map(ord, who))); s.S = 1. if s.male else .904; s.FO = A([0, 0, 0.]) if s.male else A([0, -.018, .1415]); s.parts = []
        bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.gltf(filepath=f"{SRC}/folk_{P['sex']}.glb"); s.arm = [o for o in bpy.data.objects if o.type == "ARMATURE"][0]; s.J = {b.name: A(b.head_local) for b in s.arm.data.bones}; s.raw = {}; s.w = {}
        for o in list(bpy.data.objects):
            if o.type != "MESH": continue
            if not o.name.startswith(("Ico", "hair")): b = bmesh.new(); b.from_mesh(o.data); s.grab(o)
            bpy.data.objects.remove(o)
        r = s.rng; s.mug = r.normal(0, 1, 12).clip(-1.6, 1.6) * (.6 if P.get("child") else 1); fat = P.get("build", 0.) * .7 - (.07 if s.male else .02)
        s.raw["skin"] = (s.warp(s.raw["skin"][0]), s.raw["skin"][1]); s.raw["brows"] = (s.warp(s.raw["brows"][0]), s.raw["brows"][1])
        for n, (v, F) in s.raw.items():                                       # heavier or leaner through the trunk
            if n in ("shirt", "jerkin", "trousers", "skirt", "belt", "plate"): k = 1 + fat * sm(v[:, 2], .60 * s.S, 1.0 * s.S) * (1 - sm(v[:, 2], 1.20 * s.S, 1.42 * s.S)) * (1 - sm(np.abs(v[:, 0]), .20, .26)); v[:, 0] *= k; v[:, 1] = v[:, 1] * k - np.maximum(fat, 0) * .30 * np.exp(-((v[:, 2] - 1.12 * s.S) / .13) ** 2) * (v[:, 1] < 0) * (np.abs(v[:, 0]) < .2)
        src, W, off = [], [], 0; s.names = [b.name for b in s.arm.data.bones]
        for n in ("shirt", "skin", "boots") + (("trousers",) if s.male else ()): src.append(s.raw[n][0]); W.append(s.w[n])
        s.KD = cKDTree(np.concatenate(src)); s.W = np.concatenate(W); s.torso()
    def warp(s, v0):
        """Give each person their own nose, jaw, cheeks and brow."""
        m = s.mug; y = v0 + s.FO; x = y[:, 0]; ax = np.abs(x); sg = np.sign(x); up = sm(y[:, 2], 1.50, 1.56); g = lambda px, py, pz, r: np.exp(-((ax - px) ** 2 + (y[:, 1] - py) ** 2 + (y[:, 2] - pz) ** 2) / r ** 2); d = np.zeros_like(y); nose = g(0, -.170, 1.622, .020); bridge = g(0, -.155, 1.655, .016); chin = g(0, -.140, 1.553, .028); cheek = g(.048, -.115, 1.612, .028); jaw = g(.060, -.065, 1.575, .036); brow = g(.028, -.140, 1.690, .022); lip = g(0, -.158, 1.589, .018)
        d[:, 0] += x * (.028 * m[0] * up + .28 * m[1] * nose + .10 * m[2] * lip) + sg * (.0055 * m[3] * cheek + .0065 * m[4] * jaw); d[:, 1] += -.0055 * m[5] * nose - .0040 * m[6] * bridge - .0060 * m[7] * chin - .0035 * m[8] * brow - .0022 * m[9] * lip - .003 * m[3] * cheek; d[:, 2] += .0045 * m[10] * nose + .0055 * m[11] * chin + .012 * m[0] * 0 + (y[:, 2] - 1.63) * .022 * m[2] * up; return v0 + d
    def grab(s, o):
        names = [b.name for b in s.arm.data.bones]; ix = {n: i for i, n in enumerate(names)}; gm = {g.index: ix.get(g.name, 0) for g in o.vertex_groups}; w = np.zeros((len(o.data.vertices), len(names)), "f4")
        for i, q in enumerate(o.data.vertices):
            for e in q.groups: w[i, gm[e.group]] += e.weight
        # weld the seams so that offsets don't tear the cloth
        v = co(o); key = {}; m = np.array([key.setdefault(tuple(k), len(key)) for k in np.round(v, 5)]); first = np.unique(m, return_index=True)[1]; F = []
        for p in o.data.polygons:
            f = [int(m[i]) for i in p.vertices]
            if len(set(f)) == len(f): F.append(f)
        s.raw[o.name] = (v[first], F); s.w[o.name] = w[first]
    # ---- mesh helpers
    def sub(s, v, F, k=1):
        for _ in range(k):
            e = {}; V = [v]; n = len(v); G = []
            def mid(a, b):
                q = (min(a, b), max(a, b))
                if q not in e: e[q] = n + len(e)
                return e[q]
            for f in F:
                t = [f] if len(f) == 3 else [[f[0], f[1], f[2]], [f[0], f[2], f[3]]]
                for a, b, c in t: x, y, z = mid(a, b), mid(b, c), mid(c, a); G += [[a, x, z], [x, b, y], [z, y, c], [x, y, z]]
            q = A(list(e)); V.append((v[q[:, 0]] + v[q[:, 1]]) / 2); v = np.concatenate(V); F = G; v = s.relax(v, F, 1, .35)
        return v, F
    def relax(s, v, F, n=1, k=.5, hold=None):
        E = np.unique(np.sort(A([[f[i], f[(i + 1) % len(f)]] for f in F for i in range(len(f))]), axis=1), axis=0)
        for _ in range(n):
            a = np.zeros_like(v); c = np.zeros(len(v)); np.add.at(a, E[:, 0], v[E[:, 1]]); np.add.at(a, E[:, 1], v[E[:, 0]]); np.add.at(c, E[:, 0], 1); np.add.at(c, E[:, 1], 1); t = a / np.maximum(c, 1)[:, None]; d = (t - v) * k
            if hold is not None: d[hold] = 0
            v = v + d
        return v
    def keep(s, v, F, m):
        G = [f for f in F if all(m[i] for i in f)]; u = np.unique([i for f in G for i in f]).astype(int); r = -np.ones(len(v), int); r[u] = np.arange(len(u)); return v[u], [[int(r[i]) for i in f] for f in G], u
    def tidy(s, v, F, n=8):
        """Ease ragged cut edges into clean hems."""
        E = np.sort(A([[f[i], f[(i + 1) % len(f)]] for f in F for i in range(len(f))]), axis=1); u, c = np.unique(E, axis=0, return_counts=True); B = u[c == 1]
        for _ in range(n):
            a = np.zeros_like(v); k = np.zeros(len(v)); np.add.at(a, B[:, 0], v[B[:, 1]]); np.add.at(a, B[:, 1], v[B[:, 0]]); np.add.at(k, B[:, 0], 1); np.add.at(k, B[:, 1], 1); m = k == 2; v[m] = v[m] * .5 + a[m] / 2 * .5
        return v
    def push(s, v, what, gap):
        """Lift cloth that sinks into whatever is worn beneath it."""
        for w in what:
            t = BVHTree.FromPolygons(w[0].tolist(), w[1])
            for i, p in enumerate(v):
                h = t.find_nearest(Vector(p), .09)
                if h[0] is None: continue
                d = (Vector(p) - h[0]).dot(h[1])
                if d < gap: v[i] = p + A(h[1]) * (gap - d)
        return v
    def put(s, slot, v, F, col=(1, 1, 1), w=None, ao=1., wear=.10):
        v = np.asarray(v, float); F = [list(map(int, f)) for f in F]; c = np.broadcast_to(A(col, float), (len(v), 3)).copy(); n = nrm(v, F); shade = 1 + wear * n3(v, 26, 5) + wear * .6 * n3(v, 80, 9); shade *= .86 + .14 * np.clip(n[:, 2] + .7, 0, 1); c *= (np.clip(shade, .45, 1.35) * ao)[:, None] if np.ndim(ao) else np.clip(shade, .45, 1.35)[:, None] * ao
        if w is None: d, i = s.KD.query(v, 4); k = 1 / (d + .004); w = (s.W[i] * (k / k.sum(1, keepdims=True))[..., None]).sum(1)
        elif callable(w): return s.put(slot, v, F, col, w(v), ao, wear)
        elif isinstance(w, str): b = w; w = np.zeros((len(v), len(s.names)), "f4"); w[:, s.names.index(b)] = 1
        elif isinstance(w, dict): q = w; w = np.zeros((len(v), len(s.names)), "f4"); [np.add(w[:, s.names.index(b)], x, out=w[:, s.names.index(b)]) for b, x in q.items()]
        c *= (1 - .42 * sm(.34 - v[:, 2], 0, .32) * (1 + .5 * n3(v, 20, 3)))[:, None]
        s.parts.append(dict(slot=slot, v=v, F=F, c=np.clip(c, 0, 1), w=w)); return s.parts[-1]
    def torso(s, *extra, clip=True):
        V, F = [], []
        for v, G in [s.raw["shirt"]] + ([s.raw["trousers"]] if s.male else []) + list(extra):
            k = len(V); lim = .235 * s.S
            for f in G:
                if max(abs(v[i][0]) for i in f) < lim or v[f[0]][2] < .80 * s.S or not clip: F.append([k + i for i in f])
            V.extend(v.tolist())
        s.body = BVHTree.FromPolygons(V, F)
    def hit(s, a, z, off, r0=.8):
        d = Vector((math.sin(a), -math.cos(a), 0)); h = s.body.ray_cast(Vector((0, 0, z)) + d * r0, -d, r0); p = A(h[0]) if h[0] is not None else A([0, 0, z]) + A(d) * .10 * s.S; return p + A(d) * off
    def grid(s, slot, G, col=(1, 1, 1), th=.005, w=None, closed=False, **k):
        G = A(G, float); r, c = G.shape[:2]; N = unit(np.cross(np.gradient(G, axis=1), np.gradient(G, axis=0))); cen = G.mean((0, 1)); flip = ((G - cen) * N * [1, 1, 0]).sum() < 0; N = -N if flip else N
        V = np.concatenate([(G + N * th / 2).reshape(-1, 3), (G - N * th / 2).reshape(-1, 3)]); h = r * c; i = lambda a, b: a * c + b; F = []
        for a in range(r - 1):
            for b in range(c - 1): q = [i(a, b), i(a, b + 1), i(a + 1, b + 1), i(a + 1, b)]; q = q[::-1] if flip else q; F += [q, [x + h for x in q[::-1]]]
        ring = [i(0, b) for b in range(c)] + [i(a, c - 1) for a in range(1, r)] + [i(r - 1, b) for b in range(c - 2, -1, -1)] + [i(a, 0) for a in range(r - 2, 0, -1)]; F += [[y, x, x + h, y + h][::-1 if flip else 1] for x, y in zip(ring, ring[1:] + ring[:1])]
        if isinstance(w, dict): w = {b: np.concatenate([x, x]) for b, x in w.items()}
        if np.ndim(col) > 1: col = np.concatenate([col, col])
        ao = k.pop("ao", 1.); ao = np.concatenate([ao, ao]) if np.ndim(ao) else ao; return s.put(slot, V, F, col, w, ao=ao, **k)
    def tube(s, slot, pts, r, col, w=None, k=7, **kw):
        p = A(pts, float); n = len(p); T = unit(np.gradient(p, axis=0)); X = unit(np.cross(T, [.13, .21, 1])); Y = np.cross(T, X); a = np.arange(k) * 2 * np.pi / k; R = np.interp(np.linspace(0, 1, n), np.linspace(0, 1, len(np.atleast_1d(r))), np.atleast_1d(r)); v = (p[:, None] + (np.cos(a)[None, :, None] * X[:, None] + np.sin(a)[None, :, None] * Y[:, None]) * R[:, None, None]).reshape(-1, 3)
        F = [[i * k + j, i * k + (j + 1) % k, (i + 1) * k + (j + 1) % k, (i + 1) * k + j] for i in range(n - 1) for j in range(k)] + [[0, j + 1, j] for j in range(1, k - 1)] + [[(n - 1) * k, (n - 1) * k + j, (n - 1) * k + j + 1] for j in range(1, k - 1)]; return s.put(slot, v, F, col, w, **kw)
    def lathe(s, slot, c, prof, col, w="head", seg=28, sx=1., sy=1., tilt=0., wob=0.):
        a = np.linspace(0, 2 * np.pi, seg + 1); G = []
        for r, z in prof: q = np.stack([np.cos(a) * r * sx, np.sin(a) * r * sy, np.full(seg + 1, z) + wob * r * np.sin(a * 2 + 1)], 1); y = q[:, 1] * math.cos(tilt) - q[:, 2] * math.sin(tilt); z_ = q[:, 1] * math.sin(tilt) + q[:, 2] * math.cos(tilt); G.append(np.stack([q[:, 0], y, z_], 1) + c)
        return s.grid(slot, G, col, .004, w)
    def box(s, slot, p, size, R, col, w=None):
        h = A(size) / 2; b = min(h) * .35; V = []; F = []
        for z, k in ((-1, .8), (-.6, 1), (.6, 1), (1, .8)):
            for x, y in ((-1, -.7), (-.7, -1), (.7, -1), (1, -.7), (1, .7), (.7, 1), (-.7, 1), (-1, .7)): V.append(A([x * h[0] * k, y * h[1] * k, z * h[2]]))
        for i in range(3):
            for j in range(8): F.append([i * 8 + j, i * 8 + (j + 1) % 8, i * 8 + 8 + (j + 1) % 8, i * 8 + 8 + j])
        for o, r in ((0, -1), (24, 1)): F += [[o, o + j + 1, o + j][::-1 if r > 0 else 1] for j in range(1, 7)]
        return s.put(slot, A(V) @ A(R) + p, F, col, w)
    def field(s, slot, f, lo, hi, step, col, w=None, thick=.009, cut=None, fold=.005, below=None, **k):
        ax = [np.arange(l, h + step, step) for l, h in zip(lo, hi)]; Q = np.stack(np.meshgrid(*ax, indexing="ij"), -1); q = Q.reshape(-1, 3); g = lambda q: np.maximum(np.abs(f(q)) - thick / 2, -cut(q)) if cut else np.abs(f(q)) - thick / 2
        v, F, *_ = marching_cubes(g(q).reshape(Q.shape[:3]), 0, spacing=(step,) * 3); v += lo; F = F[:, ::-1].tolist(); v = s.relax(v, F, 2, .5); v = v + nrm(v, F) * 0
        if below is not None: v, F, _ = s.keep(v, F, v[:, 2] > below(v))
        d = unit(v - A([0, 0, 1.4])); v = v + d * (fold * (1 - np.abs(n3(v + s.S, (30, 30, 46)))) - fold * .5)[:, None]; n = nrm(v, F); mid = v.mean(0)
        return s.put(slot, v, F, col, w, **k)
    # ---- body
    def skin(s):
        P = s.P; bpy.ops.object.select_all(action="DESELECT"); had = set(bpy.data.objects); bpy.ops.import_scene.gltf(filepath=f"{SRC}/{P['face']}MasterClose.glb"); new = [o for o in bpy.data.objects if o not in had]; o = [q for q in new if q.type == "MESH" and "Close" in q.name][0]; mats = {m.name.split(".")[0]: i for i, m in enumerate(o.data.materials)}
        for slot, ratio in (("skin", .52), ("eyes", .30)):
            q = o.copy(); q.data = o.data.copy(); q.shape_key_clear() if q.data.shape_keys else None; bpy.context.collection.objects.link(q); [q.modifiers.remove(m) for m in list(q.modifiers)]; q.parent = None
            b = bmesh.new(); b.from_mesh(q.data); mi = mats[slot]; bmesh.ops.delete(b, geom=[f for f in b.faces if f.material_index != mi], context="FACES"); neck = (1.44 if s.male else 1.30); arm = s.J["hand_l"][0] - (.13 if P.get("rolled") else .035)
            if slot == "skin": bmesh.ops.delete(b, geom=[e for e in b.verts if e.co.z < neck and abs(e.co.x) < arm], context="VERTS")
            b.to_mesh(q.data); b.free(); im = [n.image for n in q.data.materials[mi].node_tree.nodes if n.type == "TEX_IMAGE" and ("Complexion" in n.image.name or "Iris" in n.image.name)][0]; im.scale(1024, 1024) if slot == "skin" else im.scale(128, 128)
            if slot == "skin":
                px = np.empty(1024 * 1024 * 4, "f4"); im.pixels.foreach_get(px); px = px.reshape(1024, 1024, 4); px[..., :3] *= np.sqrt(A(P.get("tone", (1, 1, 1))) * (A([.90, .84, .80]) + s.rng.normal(0, .035, 3))); s.px = px; im = bpy.data.images.new(f"T_{s.who}_Face", 1024, 1024); im.pixels.foreach_set(px.ravel()); im.pack()
            m = bpy.data.materials.new(slot + "_"); m.use_nodes = True; t = m.node_tree.nodes.new("ShaderNodeTexImage"); t.image = im; B = m.node_tree.nodes["Principled BSDF"]; m.node_tree.links.new(t.outputs[0], B.inputs["Base Color"]); B.inputs["Roughness"].default_value = .5 if slot == "skin" else .1; q.data.materials.clear(); q.data.materials.append(m); q.data.polygons.foreach_set("material_index", [0] * len(q.data.polygons))
            md = q.modifiers.new("d", "DECIMATE"); md.ratio = ratio; bpy.context.view_layer.objects.active = q; q.select_set(True); bpy.ops.object.modifier_apply(modifier="d"); q.data.shade_smooth(); s.__dict__["o_" + slot] = q
            q.data.vertices.foreach_set("co", s.warp(co(q)).ravel())
            for c in list(q.data.color_attributes): q.data.color_attributes.remove(c)
            v = co(q); q.data.color_attributes.new("Col", "FLOAT_COLOR", "POINT").data.foreach_set("color", np.ones(len(v) * 4, "f4"))
            for m_ in list(q.data.uv_layers)[1:]: q.data.uv_layers.remove(m_)
            q.data.uv_layers[0].name = "UVMap"
            if slot == "skin":
                px = s.px; ul = q.data.uv_layers[0].data; L_ = [ul[l].uv for p in q.data.polygons for l in p.loop_indices if v[q.data.loops[l].vertex_index][2] < neck + .05 and abs(v[q.data.loops[l].vertex_index][0]) < .1]; c_ = np.median([px[int((u[1] % 1) * 1023), int((u[0] % 1) * 1023), :3] for u in L_], 0); lin = lambda c_: np.where(c_ > .04, ((c_ + .055) / 1.055) ** 2.4, c_ / 12.9); s.tone = lin(c_)
                L_ = [ul[l].uv for p in q.data.polygons for l in p.loop_indices if abs(v[q.data.loops[l].vertex_index][0]) > s.J["hand_l"][0] - .02]; s.hand = lin(np.median([px[int((u[1] % 1) * 1023), int((u[0] % 1) * 1023), :3] for u in L_], 0))
        keep = {s.o_skin, s.o_eyes}; [bpy.data.objects.remove(q) for q in new if q not in keep]
        v, F = s.raw["brows"]; s.put("kit", v, F, A(P["hair"]) * .7, "head")
    def scalp(s, v):
        v = v + s.FO; line = np.where(v[:, 1] < -.10, 1.716, np.where(v[:, 1] < -.062, 1.70 - .9 * (v[:, 1] + .10), np.where(v[:, 1] < -.03, 1.655, 1.585))); return v[:, 2] - line + .0045 * n3(v, 34, 2)
    def hair(s, thick=.016, low=0., cover=None, wild=1.):
        """Locks combed back from the brow: a ridged shell over the scalp with a shaggy hem."""
        v, F = s.raw["skin"]; m = (s.scalp(v) > -.012 - low) & (v[:, 2] + s.FO[2] > 1.56 - low) & (np.abs(v[:, 0]) < .12); q, G, _ = s.keep(v, F, m); q, G = s.sub(q, G, 1); q = s.relax(q, G, 2, .5); n = nrm(q, G); h = s.scalp(q); y = q + s.FO
        ang = np.arctan2(y[:, 0], y[:, 1] + .05); u = np.where(y[:, 2] > 1.72, y[:, 0] * 60, ang * 6); u = u if s.male else np.arctan2(y[:, 0], np.maximum(y[:, 2] - 1.60, .02)) * 11; lock = .55 * np.abs(np.sin(u * 3.1 + 1.6 * n3(q, 12))) ** .8 + .45 * np.abs(np.sin(u * 8.3 + 2.5 * n3(q, 18, 4))); fine = n3(np.stack([u * .18, y[:, 2] * .3 + y[:, 1] * .3, 0 * u], 1), (14, 9, 1)); rise = sm(h, -.015 - low, .03); t = thick * rise * (.62 + .38 * lock) * wild + .003 * fine * rise; t = t + .006 * sm(y[:, 2], 1.74, 1.80); g = q + n * (t + .0015)[:, None]
        c = A(s.P["hair"]) * (.20 + 1.0 * lock + .30 * fine)[:, None]; s.put("hair", g, G, c, "head", wear=.05); s.strands(q + n * t[:, None], G, 500 if thick < .008 else 900 if s.P["head"] in ("cap", "straw", "furhat") else 3000, wild, low)
    def strands(s, q, G, n, wild, low):
        P, r = s.P, s.rng; T = A(G)[:, :3]; e1, e2 = q[T[:, 1]] - q[T[:, 0]], q[T[:, 2]] - q[T[:, 0]]; nn = np.cross(e1, e2); ar = np.linalg.norm(nn, axis=1); cen = q[T].mean(1); ar = ar * (s.scalp(cen) > -.004 - low); ix = r.choice(len(T), n, p=ar / ar.sum()); b = r.dirichlet([1, 1, 1], n); p = (q[T[ix]] * b[..., None]).sum(1); bt = BVHTree.FromPolygons(q.tolist(), G); knot = A([0, .085, 1.665]) - s.FO; part = r.choice([-1, 1]) * .025; seg = 5; L = (.048 if P["head"] == "short" else .066 if P["head"] == "mop" else .075) * r.uniform(.6, 1.2, n); path = [p]; tied = not s.male; cl = r.normal(0, .09 if P["head"] != "mop" else .12, (n, 3))
        for i in range(seg):
            y = p + s.FO; f = i / seg
            if tied: d = unit(knot - p) + A([0, 0, .15])
            elif P["head"] == "mop": d = np.stack([(y[:, 0] - part) * 9, np.where(y[:, 1] < -.05, -.1, .5), np.where(y[:, 2] > 1.74, .1, -1.)], 1)
            else: d = np.stack([np.sign(y[:, 0] - part) * .55 + y[:, 0] * 3, np.full(n, .9), np.where(y[:, 2] > 1.73, .15, -.75)], 1)
            p = p + unit(d + cl) * (L / seg)[:, None]
            for j in range(n):
                h = bt.find_nearest(Vector(p[j]), .06)
                if h[0] is None: continue
                w = .0012 + (.0022 if tied else .0035 if P["head"] != "mop" else .0045) * f ** 1.6 * abs(math.sin(j * 1.7)); k = (Vector(p[j]) - h[0]).dot(h[1])
                if k < w or tied: p[j] = A(h[0]) + A(h[1]) * w
            path.append(p.copy())
        V, C, F = [], [], []; col = A(P["hair"]) * r.uniform(.25, 1.15, n)[:, None]; m = seg + 1
        for i, a in enumerate(path): o = unit(a - A([0, -.05, 1.655]) + s.FO); t = path[min(i + 1, seg)] - path[max(i - 1, 0)]; X = unit(np.cross(t, o)); w = .0013 * (1 - (i / seg) ** 3) + .0002; V += [a - X * w, a + X * w]; C += [col * (.75 + .10 * i)] * 2
        V = np.stack(V, 1).reshape(-1, 3); C = np.stack(C, 1).reshape(-1, 3); [F.extend([[o + 2 * i, o + 2 * i + 1, o + 2 * i + 3], [o + 2 * i, o + 2 * i + 3, o + 2 * i + 2]]) for o in range(0, n * 2 * m, 2 * m) for i in range(seg)]; s.put("hair", V, F, C, "head", wear=0)
    def beard(s, L):
        v, F = s.raw["skin"]; y = v + s.FO; m = (y[:, 2] < 1.612 + .5 * np.clip(np.abs(y[:, 0]) - .035, 0, .05)) & (y[:, 2] > 1.53) & (y[:, 1] < -.055) & ~((np.abs(y[:, 0]) < .024) & (np.abs(y[:, 2] - 1.589) < .0065)); q, G, _ = s.keep(v, F, m)
        if len(G) < 10: return
        q, G = s.sub(q, G, 1); n = nrm(q, G); y = q + s.FO; e = sm(1.612 + .5 * np.clip(np.abs(y[:, 0]) - .035, 0, .05) - y[:, 2], 0, .012) * sm(y[:, 1], -.050, -.07); chin = sm(1.585 - y[:, 2], 0, .035); st = np.abs(np.sin(y[:, 0] * 420 + 2 * n3(q, 30))); g = q + n * ((.0048 + .006 * L * e * (.5 + .5 * st)))[:, None] + A([0, -.012, -.050 * L])[None] * (chin * e * (.7 + .3 * st))[:, None] * (L > .9)
        s.put("hair", g, G, A(s.P["hair"]) * (.35 + .5 * st)[:, None], "head", wear=.05); i = s.rng.choice(len(g), 1500, p=e / e.sum()); d = unit(n[i] * .5 + A([0, -.25, -1.])); s.tufts(g[i] - n[i] * .001, d, .013 + .012 * (L > .85), A(s.P["hair"]) * .65, "head", slot="hair", flat=1)
    def wrap(s, slot, col=(1, 1, 1), thick=.012, low=.055, front=.020, knot=True, nape=1.50):
        """Cloth tied over the hair."""
        v, F = s.raw["skin"]; y = v + s.FO; edge = np.where(y[:, 1] < -.03, 1.708 - 1.25 * np.clip(y[:, 1] + .115, 0, 1) + front * (1 - sm(y[:, 1], -.10, -.05)), nape + .2 * np.clip(-y[:, 1], 0, .05) + (1.62 - nape) * sm(-y[:, 1], -.02, .035)); m = (y[:, 2] > edge - (.02)) & (np.abs(v[:, 0]) < .14) & (y[:, 2] > nape - .01); q, G, _ = s.keep(v, F, m); q = s.tidy(s.relax(q, G, 14, .5), G); q = s.push(q, [s.raw["skin"]], .002); q, G = s.sub(q, G, 1); n = nrm(q, G); y = q + s.FO
        f = 1 - np.abs(np.sin(np.arctan2(y[:, 0], y[:, 2] - 1.60) * 7 + 9 * y[:, 1] + n3(q, 10))); q = q + n * (thick + .016 * sm(y[:, 1], -.02, .06) + .009 * f * sm(y[:, 1], -.11, .0) + .007 * n3(q, (22, 22, 30)) + .010 * sm(y[:, 2], 1.70, 1.78))[:, None]; s.put(slot, q, G, col, "head", ao=.78 + .22 * f, wear=.06)
        if knot:
            k = A([0, .082, nape + .045]) - s.FO; s.tube(slot, [k + [-.02, 0, .012], k + [0, .016, 0], k + [.02, 0, .010]], [.010, .018, .010], col, "head")
            for d in (-1, 1): s.grid(slot, [[k + [d * (.010 + .030 * t) + x * (.5 + t) * .022, .014 + .03 * t, -.085 * t] for x in (-1, 0, 1)] for t in np.linspace(0, 1, 5)], col, .003, "head")
    def garment(s, name, slot, off, fold, sub=1, mask=None, col=(1, 1, 1), **k):
        v, F = s.raw[name]; v, F = s.sub(v, F, sub) if sub else (v, F); n = nrm(v, F); f = 1 - np.abs(n3(v + .02 * n3(v, 30)[:, None], (32, 32, 52))); lay = np.ones(len(v)) if name != "shirt" or slot == "flesh" else 1 - (1 - sm(np.abs(v[:, 0]), .125 * s.S, .17 * s.S)) * (1 - sm(v[:, 2], (1.38 if s.male else 1.20), (1.46 if s.male else 1.30))); v = v + n * ((off + fold * f) * lay)[:, None]
        if mask is not None: v, F, u = s.keep(v, F, mask(v)); f = f[u]; v = s.tidy(v, F)
        s.put(slot, v, F, col, ao=.72 + .28 * np.clip(f, 0, 1), **k); return v, F
    def legs(s, x): return x
    def fall(s, G, top, full=.50, wide=.50, knee=.0, ramp=(.88, .30)):
        """Skirts and tails follow the hips above and each leg below."""
        S = s.S; p = A(G).reshape(-1, 3); low = np.clip((ramp[0] * S - p[:, 2]) / (ramp[1] * S), 0, 1) * full; lf = np.clip(.5 + p[:, 0] / wide, 0, 1); kn = np.clip((.54 * S - p[:, 2]) / .22, 0, 1) * knee; return {"pelvis": 1 - low, "thigh_l": low * lf * (1 - kn), "thigh_r": low * (1 - lf) * (1 - kn), "calf_l": low * lf * kn, "calf_r": low * (1 - lf) * kn}
    def drape(s, slot, z0, z1, flare, off, n=16, seg=56, folds=11, amp=.022, gap=None, arc=None, hem=None, th=.005, col=(1, 1, 1)):
        S = s.S; z0, z1 = z0 * S, z1 * S; a = np.linspace(0, 2 * np.pi, seg + 1) if gap is None and arc is None else np.linspace(gap, 2 * np.pi - gap, seg + 1) if arc is None else np.linspace(*arc, seg // 2 + 1); ph = s.rng.uniform(0, 6); top = A([np.linalg.norm(s.hit(q, z0, off)[:2]) for q in a]); prev = top; G = []; ao = []; wrap = gap is None and arc is None
        for i, z in enumerate(np.linspace(z0, z1, n)):
            f = i / (n - 1); over = A([np.linalg.norm(s.hit(q, z, off)[:2]) for q in a]) if z > .72 * S or s.male else 0 * top; r = np.maximum(np.maximum(top * (1 + flare * f), over), prev * .998); prev = r; wv = np.sin(a * folds + ph + 1.5 * math.sin(f * 2)) + .45 * np.sin(a * (folds * 2 + 1) + 2 * ph + 2 * f); r = gaussian_filter(r, 1.4, mode="wrap" if wrap else "nearest") + amp * f ** .75 * wv; r = np.r_[r[:-1], r[0]] if wrap else r; G.append(np.stack([np.sin(a) * r, -np.cos(a) * r, z + .007 * f * np.sin(a * 5 + ph)], 1)); ao.append(np.clip(.80 + .16 * wv * min(1, f * 2 + .3), .5, 1.1))
        G = A(G); W = s.fall(G, z0) if z1 < .45 * S else s.fall(G, z0, .97, .10, 0, (1.0, .16)); W = {b: (np.clip(x * 1.0, 0, 1)) for b, x in W.items()}; s.grid(slot, G, col, th, W, ao=A(ao).ravel())
        if hem: H = G[-3:] + unit(G[-3:] * [1, 1, 0]) * .005; s.grid("kit", H, hem, .004, s.fall(H, z0))
        return G
    def hoop(s, slot, z, h, off, col, buckle=True, tilt=0.):
        a = np.linspace(0, 2 * np.pi, 41); f = lambda q, o: gaussian_filter(A([s.hit(b, z + q + tilt * math.sin(b), o) for b in a])[:-1], (1.2, 0), mode="wrap"); G = [np.r_[g, g[:1]] for g in (f(h / 2, off), f(0, off + .003), f(-h / 2, off))]; s.grid(slot, G, col, .006, wear=.12)
        if buckle: p = s.hit(0, z, off + .008); s.box("kit", p, (h * 1.1, .008, h * 1.1), np.eye(3), GOLD); s.box("kit", p + [0, -.003, 0], (h * .6, .008, h * .6), np.eye(3), col)
    def pouch(s, a, z, off=.03): p = s.hit(a, z, off); R = [[math.cos(a), math.sin(a), 0], [-math.sin(a), math.cos(a), 0], [0, 0, 1]]; s.box("leather", p, (.10, .055, .115), R, LEATHER, "pelvis"); s.box("leather", p + [0, 0, .035], (.106, .064, .055), R, A(LEATHER) * .7, "pelvis"); s.box("kit", p + A([math.sin(a), -math.cos(a), 0]) * .034 + [0, 0, .012], (.016, .008, .02), R, GOLD, "pelvis")
    def tufts(s, pts, nor, L, col, w=None, slot="kit", flat=0):
        n = len(pts); r = s.rng; V, F, C = [], [], []; t = unit(np.cross(nor, r.normal(size=(n, 3)))); b = np.cross(nor, t); d = unit(nor * .8 + r.normal(0, .28, (n, 3)) + [0, 0, -.8]) if not flat else unit(nor + r.normal(0, .18, (n, 3))); l = L * r.uniform(.6, 1.2, n)[:, None]; wd = L * .10; base = [pts + t * wd, pts - t * .5 * wd + b * .87 * wd, pts - t * .5 * wd - b * .87 * wd]; tip = pts + d * l; V = np.stack(base + [tip], 1).reshape(-1, 3); F = [[4 * i + a, 4 * i + c, 4 * i + 3] for i in range(n) for a, c in ((0, 1), (1, 2), (2, 0))]; c = A(col) * r.uniform(.65, 1.35, n)[:, None]; C = np.repeat(c, 4, 0); C[3::4] *= 1.6; s.put(slot, V, F, C, w, wear=.03)
    def fur(s, path, r, col, n=420, w=None): p = A(path, float); t = np.sort(s.rng.uniform(0, len(p) - 1, n)); i = np.minimum(t.astype(int), len(p) - 2); q = p[i] + (p[i + 1] - p[i]) * (t - i)[:, None]; T = unit(p[i + 1] - p[i]); d = s.rng.normal(size=(n, 3)); d = unit(d - T * (d * T).sum(1, keepdims=True)); s.tube("kit", p, r, A(col) * .8, w); s.tufts(q + d * r * .85, d, r * 1.15, col, w)

    def dress(s):
        P, S, J = s.P, s.S, s.J; wool = "wool"; linen = "linen"; hem = P.get("hem"); s.skin()
        shirt_mask = None
        if P.get("rolled"): e = J["lowerarm_l"][0] + .055; shirt_mask = lambda v: np.abs(v[:, 0]) < e
        nk = 1.545 * S if s.male else 1.392; vee = (lambda v: (v[:, 1] < -.01) & (np.abs(v[:, 0]) < np.clip((v[:, 2] - nk + (.085 if s.male else .070)) * (.55 if s.male else 1.5), 0, .05 if s.male else .095))) if not P.get("watch") else (lambda v: v[:, 0] > 9); under = lambda v: ~vee(v) & (v[:, 2] < nk + .012) & (True if shirt_mask is None else shirt_mask(v)); sleeve = P.get("sleeves", linen) if not P.get("watch") else "metal"; scol = A(STEEL) * .45 if P.get("watch") else CREAM if sleeve == "kit" else (1, 1, 1); s.garment("shirt", sleeve, .006, .012, 1, under, scol)
        tone = s.tone
        if not P.get("watch"): s.garment("shirt", "flesh", .001, 0, 1, lambda v: (v[:, 2] > nk - .16) & (np.abs(v[:, 0]) < .13) & (v[:, 1] < .0), tone, wear=.03)
        ring = [] if not P.get("watch") else [[r * math.sin(a) * 1.06, J["neck_01"][1] - .020 - r * math.cos(a), nk - .004 + .012 * math.cos(a) * -1] for r in (.066 * S,) for a in np.linspace(0, 2 * np.pi, 25)]
        if ring: s.tube("metal", ring, .009, A(STEEL) * .4)
        if s.male: s.garment("trousers", "kit", .010, .008, 0, lambda v: v[:, 2] > .46, P.get("hose", (.085, .062, .045)))
        s.garment("boots", "leather", .010, .004, 0, None, A(LEATHER) * .75)
        def cut(what, d, t):
            m = A([1 if d == "l" else -1, 1, 1]); a, b = J["lowerarm_l"] * m, J["hand_l"] * m; u = unit(b - a); v = s.raw[what][0]; q = v[(np.abs((v - a) @ u - t * np.linalg.norm(b - a)) < .016) & (v[:, 0] * m[0] > .2)]
            if len(q) < 4: return a + (b - a) * t, .04
            c = q.mean(0); c = c + u * (t * np.linalg.norm(b - a) - (c - a) @ u); e = q - c; return c, np.linalg.norm(e - np.outer(e @ u, u), axis=1).mean()
        if P.get("rolled"):
            for d in "lr":
                m = A([1 if d == "l" else -1, 1, 1]); a, b = J["lowerarm_l"] * m, J["hand_l"] * m; u = unit(b - a); X = unit(np.cross(u, [0, 0, 1])); Y = np.cross(u, X); q = np.linspace(0, 2 * np.pi, 19); c0, r0 = cut("shirt", d, .15); sv = s.raw["skin"][0]; al = (sv - a) @ u; sd = sv[:, 0] * m[0] > .2; lo = al[sd].min(); w_ = sv[sd & (al < lo + .012)]; c1 = w_.mean(0) + u * .012; r1 = np.linalg.norm(w_ - w_.mean(0), axis=1).mean() * 1.03; f = np.linspace(0, 1, 9)
                s.grid("flesh", [c0 + (c1 - c0) * g + (np.cos(q)[:, None] * X + np.sin(q)[:, None] * Y) * ((r0 * .90) * (1 - g) + r1 * (g - .04 * (g > .9)) + .004 * math.sin(3.1 * min(1, g * 1.6))) for g in f], s.hand, .003, wear=.03)
        for d in "lr":                                                       # sleeve hems or cuffs
            c, r_ = cut("shirt", d, .38 if P.get("rolled") else .90)
            m = A([1 if d == "l" else -1, 1, 1]); a, b = J["lowerarm_l"] * m, J["hand_l"] * m; u = unit(b - a); X = unit(np.cross(u, [0, 0, 1])); Y = np.cross(u, X); t = .38 if P.get("rolled") else .90; r = r_ + .005; a = c - (b - a) * t; b = b - (J["lowerarm_l"] * m - a); q = np.linspace(0, 2 * np.pi, 15); G = [a + (b - a) * (t + g) + (np.cos(q)[:, None] * X + np.sin(q)[:, None] * Y) * (r + e) for g, e in ((-.05, .001), (-.03, .007), (.03, .007), (.05, .001))]; s.grid(sleeve, G, scol, .005)
        if not s.male:
            bod = s.garment("jerkin", wool, .015, .006, 1, lambda v: v[:, 2] < 1.335); s.bod = bod; s.torso(bod); sk = s.drape(wool, 1.055, .075, .95, .010, 18, 64, 11, .026, hem=hem)
            if P.get("over"): s.drape(linen, 1.06, P["over"] / S, .66, .034, 12, 56, 9, .022, gap=.45)
            s.torso(bod, (sk.reshape(-1, 3), [[i * 65 + j, i * 65 + j + 1, i * 65 + j + 66, i * 65 + j + 65] for i in range(17) for j in range(64)]))
            if P.get("laced"):
                for i, z in enumerate(np.linspace(1.03, 1.24, 6)): [s.tube("kit", [s.hit(-.16 * d, z, .008), s.hit(0, z + .018, .011), s.hit(.16 * d, z + .036, .008)], .0032, DARK, k=4) for d in (1, -1)]
        else:
            jm = (lambda v: v[:, 2] < 1.50); bod = s.garment("jerkin", wool, .015, .007, 1, jm); s.bod = bod; s.torso(bod); L = P["tunic"]
            sk = s.drape(wool, 1.08, L, .34, .012, 11, 56, 9, .016, gap=None if L < .6 or P.get("solid") else .07, hem=hem); s.torso(bod, (sk.reshape(-1, 3), [[i * 57 + j, i * 57 + j + 1, i * 57 + j + 58, i * 57 + j + 57] for i in range(10) for j in range(56)]))
            if not P.get("watch") and not P.get("robe"):
                for z in np.linspace(1.14, 1.42, 7): p = s.hit(0, z, .010); s.box("kit", p, (.014, .010, .014), np.eye(3), GOLD if P.get("pouch") else DARK)
        ap = P.get("apron")
        if ap:
            slot, col = (linen, (1, 1, 1)) if ap != "leather" else ("leather", LEATHER); z0 = (.985 if not s.male else 1.07); wide = 1.05; zb = {"long": .30, "bib": .36, "leather": .50}[ap] * S; a = np.linspace(-wide, wide, 21); G = []; ao = []
            for z in np.linspace(z0, zb, 13): f = (z0 - z) / (z0 - zb); wv = np.sin(a * 7 + 1) * f; g = A([s.hit(q * (1 - .12 * f), z, .026 + .012 * f) for q in a]); g[:, 1] = np.minimum(g[:, 1], G[-1][:, 1] + .004) if G else g[:, 1]; G.append(g + np.stack([0 * a, -.006 * wv, 0 * a], 1)); ao.append(np.clip(.9 + .12 * wv, .6, 1.1))
            G = gaussian_filter(A(G), (.8, 1.2, 0)); s.grid(slot, G, col, .005, s.fall(G, z0) if not s.male else s.fall(G, z0, .95, .14, 0, (1.0, .16)), ao=A(ao).ravel())
            if ap != "long":
                zt = 1.24 if not s.male else 1.38; G = [[s.hit(q, z, .018) for q in np.linspace(-w_, w_, 11)] for z, w_ in zip(np.linspace(zt, z0, 8), np.linspace(.52, .95, 8))]; G = gaussian_filter(A(G), (.8, .8, 0)); s.grid(slot, G, col, .005)
                for d in (0, -1): p = G[0, d]; b = [p]; [b.append(s.hit(math.copysign(.55 + .0 * t, p[0]), zt + t * (nk - .035 - zt), .016)) for t in (.35, .7, 1.)]; b.append(A([math.copysign(.075 * S, p[0]), J["neck_01"][1] + .035, nk + .005])); s.tube(slot, b, .009, col, k=5)
        if ap or not s.male: s.hoop("leather" if ap == "leather" or P.get("pouch") else linen, .985 if not s.male else 1.07, .034, .020, LEATHER if ap == "leather" or P.get("pouch") else (1, 1, 1), bool(P.get("pouch")))
        elif not P.get("robe"): s.hoop("leather", 1.075, .046, .018, LEATHER)
        if P.get("pouch"): s.pouch(-1.0, .93 * S + (.05 if s.male else 0)); s.pouch(1.15, .93 * S + (.05 if s.male else 0))
        sh_ = 1.41 if s.male else 1.285                                       # height of the shoulder line
        ball = lambda Q, c, r: (np.linalg.norm((Q - A(c)) / A(r), axis=1) - 1) * np.min(r)
        def blend(a, b, k=.05): h = np.clip(.5 + .5 * (a - b) / k, 0, 1); return a * (1 - h) + b * h - k * h * (1 - h)
        if P.get("shawl"):
            s.mantle(linen, .024, .20, .10); p = s.hit(0, sh_ - .12, .05); s.tube(linen, [p + [-.03, .01, .02], p, p + [.03, .01, .02]], [.012, .022, .012], (.9, .9, .9), "spine_03")
            for d in (-1, 1): s.grid(linen, [[p + [d * (.012 + .03 * t) + x * .022, -.004 + .012 * t, -.13 * t] for x in (-1, 0, 1)] for t in np.linspace(0, 1, 6)], (.95, .95, .95), .004, "spine_03")
        if P.get("hood"):                                                     # hood lying down on the shoulders
            s.mantle(linen, .022, .19, .0); G = []
            for t in np.linspace(0, 1, 7): c = A([0, .045 + .055 * math.sin(t * 3), sh_ + .115 - .16 * t]); b = np.linspace(-1.9, 1.9, 17); r = .085 + .03 * math.sin(t * 3.0); G.append(np.stack([np.sin(b) * r * 1.15, c[1] - .06 + np.cos(b) * r, c[2] + .012 * np.sin(b * 5) - .02 * np.abs(b) / 1.9], 1))
            s.grid(linen, G, (.9, .9, .9), .008, "spine_03")
        if P.get("robe") or P.get("cloak"):
            zb = .20 if P.get("robe") else .34; gap = .55 if P.get("robe") else 1.25; a = np.linspace(gap, 2 * np.pi - gap, 45); ph = 1.; G = []; ao = []; zs = np.r_[sh_ + .045, sh_ + .015, sh_ - .03, np.linspace(sh_ - .10, zb * S, 15)]
            for i, z in enumerate(zs):
                f = np.clip((sh_ - z) / (sh_ - zb), 0, 1); R0 = np.interp(z, [sh_ - .08, sh_ + .02, sh_ + .05], [.235, .165, .10]) * (S if not s.male else 1.04); el = np.interp(z, [sh_ - .3, sh_], [.80, .72]); wv = np.sin(a * 10 + ph) + .4 * np.sin(a * 21 + 2); r = np.maximum(R0 * (1 + .34 * f), A([np.linalg.norm(s.hit(q, z, .035)[:2] * [1, 1 / el]) for q in a]) if z < sh_ - .06 else 0) + .016 * f ** .7 * wv; G.append(np.stack([np.sin(a) * r, -np.cos(a) * r * el - .010 + .03 * f, z + 0 * a], 1)); ao.append(np.clip(.82 + .16 * wv * min(1, 3 * f), .5, 1.1))
            G = A(G); p = G.reshape(-1, 3); fw = lambda g: (lambda q, W, up: {**{k: x * (1 - up) for k, x in W.items()}, "spine_03": up})(A(g).reshape(-1, 3), s.fall(g, 0, .5 if P.get("robe") else .15), sm(A(g).reshape(-1, 3)[:, 2], .98 * S, 1.22 * S)); W = fw(G); s.grid(wool, G, (1, 1, 1) if not P.get("cloak") else (.55, .5, .5), .007, W, ao=A(ao).ravel()); s.mantle(wool, .034, .17, -.0, (1, 1, 1) if not P.get("cloak") else (.55, .5, .5))
            if P.get("fur"):
                for e in (0, -1): s.fur(G[4:, e], .018, FUR, 1500, fw)
                s.fur(G[-1], .018, FUR, 1500, fw)
        if P.get("fur"):
            t = BVHTree.FromPolygons(s.raw["shirt"][0].tolist(), s.raw["shirt"][1]); b = np.linspace(-2.85, 2.85, 23); pt = []
            for q in b: x, y = math.sin(q) * .118 * S, -.005 + math.cos(q) * .118 * S; h = t.ray_cast(Vector((x, y, 2)), Vector((0, 0, -1))); z = h[0].z if h[0] is not None else sh_; pt.append([x, y - .012 * (math.cos(q) < 0), max(z, sh_ - .07) + .046])
            pt = gaussian_filter(A(pt), (1.2, 0), mode="nearest"); s.fur(pt, .040, FUR, 2600)
        if P.get("watch"):
            pl = s.garment("plate", "metal", .016, 0, 1, None, STEEL, wear=.05); s.garment("pauldrons", "metal", .018, 0, 1, None, STEEL, wear=.05); s.garment("greaves", "metal", .014, 0, 0, None, STEEL, wear=.05); s.torso(pl)
            for d in (-1, 1): G = [[s.hit(q, z, .008) for q in np.linspace(d * .10 - .06, d * .10 + .06, 4)] for z in np.linspace(1.40, 1.10, 6)]
            s.hoop("leather", 1.075, .05, .010, LEATHER)
            s.tube("wool", [[math.sin(q) * .105, -.022 - math.cos(q) * .10, 1.522 + .008 * math.sin(3 * q)] for q in np.linspace(0, 2 * np.pi, 25)], .030, (1, 1, 1), "neck_01", 9)
            for d in "lr": m = A([1 if d == "l" else -1, 1, 1]); a, b = J["lowerarm_l"] * m, J["hand_l"] * m; q = np.linspace(0, 2 * np.pi, 15); u = unit(b - a); X = unit(np.cross(u, [0, 0, 1])); Y = np.cross(u, X); s.grid("metal", [a + (b - a) * t + (np.cos(q)[:, None] * X + np.sin(q)[:, None] * Y) * r for t, r in ((.12, .062), (.2, .066), (.7, .052), (1.0, .056))], STEEL, .005, "lowerarm_" + d)
        s.head()
    def mantle(s, slot, off, drop, point, col=(1, 1, 1)):
        """A shoulder cape cut from the shirt, eased smooth, with a scalloped hem."""
        sh_ = 1.41 if s.male else 1.285; v, F = s.raw["shirt"]; hem = lambda v: sh_ - drop * (1 - .55 * sm(np.abs(v[:, 0]), .16, .30)) - point * np.exp(-(v[:, 0] / .10) ** 2) * (v[:, 1] < 0); ex = s.J["upperarm_l"][0] + .105
        m = (v[:, 2] > hem(v) - .05) & (np.abs(v[:, 0]) < ex + .04) & (v[:, 2] < sh_ + .125); v, F, _ = s.keep(v, F, m); v, F = s.sub(v, F, 1); v = s.relax(v, F, 10, .5); n = nrm(v, F); n[:, 2] = np.maximum(n[:, 2], -.1); f = 1 - np.abs(np.sin(np.arctan2(v[:, 0], -v[:, 1] - .02) * 8 + 1.2 * n3(v, 9))); low = sm(sh_ + .05 - v[:, 2], 0, .2); v = v + n * (off + .020 * low + .016 * f * low)[:, None]; v = s.push(v, [s.bod], .012); v, F, u = s.keep(v, F, (v[:, 2] > hem(v)) & (np.abs(v[:, 0]) < ex)); f = f[u]; low = low[u]; v = s.tidy(v, F, 14)
        s.put(slot, v, F, col, ao=1 - .30 * low * (1 - f)); a = np.linspace(0, 2 * np.pi, 31); s.tube(slot, [[math.sin(q) * .080 * s.S * 1.1, s.J["neck_01"][1] - .016 - math.cos(q) * .082 * s.S, sh_ + .098 - .030 * math.cos(q) ** 2 * (math.cos(q) > 0) + .006 * math.sin(5 * q)] for q in a], [.018, .022, .018], col, "neck_01", 8)
    def head(s):
        P = s.P; H = P["head"]; F = s.FO; top = A([0, -.050, 1.700]) - F
        if s.male and P.get("beard"): s.beard(max(.7, P["beard"]))
        if H in ("short", "mop"): s.hair(.011 if H == "short" else .018, .012 if H == "short" else .05, wild=1 if H == "short" else 1.25)
        if H in ("cap", "straw", "furhat"): s.hair(.011, .012)
        if H in ("bun", "braids"): s.hair(.012, .0)
        if H in ("scarf", "coif", "kerchief", "bandana"): s.hair(.0045, .0)
        if H == "bun":
            for (y, z, r) in ((.085, 1.668, .046), (.105, 1.672, .036)): c = A([0, y, z]) - F; a = np.linspace(0, 2 * np.pi * 2.2, 40); s.tube("hair", c + np.stack([np.cos(a) * r * .62, .008 * np.sin(a * .5), np.sin(a) * r * .62], 1), [.016, .021, .018], A(P["hair"]) * .65, "head")
        if H == "braids":
            for d in (-1, 1):
                p0, p1, p2 = [A(q) * [d, 1, 1] - F for q in ([.078, .015, 1.635], [.105, -.045, 1.52], [.092, -.115, 1.40])]
                for k in range(3): t = np.linspace(0, 1, 30); p = np.outer((1 - t) ** 2, p0) + np.outer(2 * t * (1 - t), p1) + np.outer(t * t, p2); q = t * 15 + k * 2.094; p = p + np.stack([np.cos(q), .6 * np.sin(q), 0 * q], 1) * .010; s.tube("hair", p, [.012, .013, .010, .005], A(P["hair"]) * (.5 + .12 * k), {"head": 1 - t.repeat(6), "spine_03": t.repeat(6)}, k=6)
                s.tube("wool", [p2 + [0, 0, .035], p2 + [0, 0, .015]], .014, (1, 1, 1), "spine_03")
        if H == "coif": s.wrap("linen", thick=.014, nape=1.50, knot=False)
        if H == "kerchief": s.wrap("linen", thick=.012, nape=1.55)
        if H == "scarf": s.wrap("linen", (.92, .88, .88), .018, nape=1.53)
        if H == "bandana": s.wrap("kit", (.30, .045, .035), .012, nape=1.60)
        if H == "cap": s.lathe("wool", top + [0, .004, .012], [(.094, -.012), (.100, .004), (.128, .020), (.130, .034), (.105, .058), (.060, .070), (.001, .073)], (.72, .66, .60), sy=1.16, tilt=-.10); a = np.linspace(-1.0, 1.0, 13); s.grid("wool", [[top + [math.sin(q) * r * .98, .004 - math.cos(q) * r * 1.16, z] for q in a] for r, z in ((.092, .010), (.115, .004), (.128, -.006))], (.6, .55, .5), .005, "head")
        if H == "straw": s.lathe("kit", top + [0, .0, .018], [(.205, -.030), (.17, -.010), (.105, .000), (.098, .030), (.088, .075), (.055, .092), (.001, .096)], STRAW, sy=1.10, wob=.10, seg=36); s.lathe("kit", top + [0, 0, .018], [(.108, .002), (.103, .024)], WINE, sy=1.10)
        if H == "furhat": s.lathe("wool", top + [0, 0, .015], [(.100, 0), (.104, .04), (.085, .085), (.045, .105), (.001, .108)], (.8, .8, .8), sy=1.14); s.fur([top + [math.cos(q) * .108, math.sin(q) * .122, .018] for q in np.linspace(0, 2 * np.pi, 25)], .026, FUR, 1500, "head")
        if H == "helm":
            c = top + [0, .002, -.004]; s.lathe("metal", c, [(.112, -.012), (.108, .0), (.110, .022), (.103, .062), (.080, .100), (.045, .132), (.012, .152), (.001, .156)], STEEL, sy=1.16, seg=32); s.lathe("metal", c, [(.116, -.014), (.117, .010)], GOLD, sy=1.16, seg=32); s.box("metal", c + [0, -.134, -.030], (.020, .008, .075), np.eye(3), STEEL, "head"); a = np.linspace(.85, 2 * np.pi - .85, 25); s.grid("metal", [[c + [math.sin(q) * r, -math.cos(q) * r * 1.14, z] for q in a] for r, z in ((.110, -.008), (.106, -.055), (.100, -.100), (.116, -.140))], A(STEEL) * .9, .005, "head")
    def finish(s):
        P = s.P; mats = {}
        for n in SLOTS:
            m = bpy.data.materials.new(n); m.use_nodes = True; N, L = m.node_tree.nodes, m.node_tree.links; B = N["Principled BSDF"]; B.inputs["Roughness"].default_value = .85 if n != "metal" else .38; B.inputs["Metallic"].default_value = float(n == "metal"); c = N.new("ShaderNodeVertexColor"); c.layer_name = "Col"; x = N.new("ShaderNodeMix"); x.data_type = "RGBA"; x.blend_type = "MULTIPLY"; x.inputs[0].default_value = 1; x.inputs[7].default_value = (*P.get(n, (1, 1, 1)), 1); L.new(c.outputs[0], x.inputs[6]); L.new(x.outputs[2], B.inputs["Base Color"]); mats[n] = m
            m["dye"] = P.get(n, (1, 1, 1))
        obs = []; tris = {}
        for slot in SLOTS:
            pp = [p for p in s.parts if p["slot"] == slot]
            if not pp: continue
            V = np.concatenate([p["v"] for p in pp]); C = np.concatenate([p["c"] for p in pp]); W = np.concatenate([p["w"] for p in pp]); F = []; off = 0
            for p in pp: F += [[i + off for i in f] for f in p["F"]]; off += len(p["v"])
            me = bpy.data.meshes.new(slot); me.from_pydata(V.tolist(), [], F); o = bpy.data.objects.new(slot, me); bpy.context.collection.objects.link(o); me.materials.append(mats[slot]); me.color_attributes.new("Col", "FLOAT_COLOR", "POINT").data.foreach_set("color", np.c_[C, np.ones(len(C))].astype("f4").ravel()); uv = []
            for p in me.polygons: q = V[list(p.vertices)]; nr = np.abs(A(p.normal)); a = 0 if nr[0] > nr[1] else 1; uv += [(w[1 - a] * 1.6, w[2] * 1.6) if nr[2] < .8 else (w[0] * 1.6, w[1] * 1.6) for w in q]
            me.uv_layers.new(name="UVMap").data.foreach_set("uv", A(uv).ravel()); me.shade_smooth(); W = np.where(W < .02, 0, W); k = np.sort(W, 1)[:, -4][:, None]; W = np.where(W >= k, W, 0); W = np.round(W / W.sum(1, keepdims=True), 3)
            for j, b in enumerate(s.names):
                if W[:, j].max() <= 0: continue
                g = o.vertex_groups.new(name=b); [g.add(np.nonzero(W[:, j] == x)[0].tolist(), float(x), "REPLACE") for x in np.unique(W[W[:, j] > 0, j])]
            obs.append(o); tris[slot] = sum(len(f) - 2 for f in F)
        for n in ("skin", "eyes"): q = s.__dict__["o_" + n]; q.name = n; q.data.materials[0].name = n; obs.append(q); tris[n] = len(q.data.polygons)
        if P.get("child"):                                                    # rounder head and softer jaw
            h = s.J["head"]
            for o in obs: v = co(o); g = o.vertex_groups.get("head"); w = np.zeros(len(v)); [w.__setitem__(i, e.weight) for i, q in enumerate(o.data.vertices) for e in q.groups if g and e.group == g.index]; v = v + (v - (h + [0, 0, .02])) * [.24, .20, .17] * w[:, None]; o.data.vertices.foreach_set("co", v.ravel())
        bpy.ops.object.select_all(action="DESELECT"); [o.select_set(True) for o in obs]; bpy.context.view_layer.objects.active = obs[0]; bpy.ops.object.join(); o = bpy.context.object; o.name = o.data.name = s.who; o.parent = s.arm; [o.modifiers.remove(m) for m in list(o.modifiers)]; o.modifiers.new("Armature", "ARMATURE").object = s.arm; o.data.update()
        for a in list(bpy.data.actions): bpy.data.actions.remove(a)
        [bpy.data.objects.remove(q) for q in list(bpy.data.objects) if q not in (o, s.arm)]; bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); s.arm.select_set(True)
        bpy.ops.export_scene.gltf(filepath=f"{OUT}/{s.who}.glb", export_format="GLB", use_selection=True, export_animations=False, export_vertex_color="ACTIVE", export_all_vertex_colors=False, export_yup=True, export_image_format="JPEG", export_jpeg_quality=88); print("BUILT", s.who, sum(tris.values()), tris)
if __name__ == "__main__":
    for w in ONLY or PEOPLE: p = Person(w); p.dress(); p.finish()
