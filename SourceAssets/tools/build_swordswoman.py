"""Silver-haired swordswoman, drawn style, after her picture. Usage: build_swordswoman.py <folk_f.glb> <out dir> [quick]"""
import sys, os, math
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lbkit import *
from toonkit import *
from dresskit import aim, spin, where
from PIL import Image, ImageDraw, ImageFilter
from mathutils import Matrix, Vector
BASE, OUT = sys.argv[1:3]; QUICK = len(sys.argv) > 3; os.makedirs(OUT, exist_ok=True); reset(); T = Toon(3); rng = T.rng
hexc = lambda h: tuple(int(h[i:i + 2], 16) / 255 for i in (0, 2, 4))

# ---------------------------------------------------------------- drawn face, seen from the front
FX, FZ, FW = 0, 1.405, .21                         # picture covers x +-.105 and z from 1.405 up .21
def face():
    n = 2048; S = n / FW; im = Image.new("RGB", (n, n), (253, 226, 209)); X = lambda x: n / 2 + x * S; Y = lambda z: n - (z - FZ) * S
    def curve(pts, k=60): p = np.array(pts, float); t = np.linspace(0, 1, len(p)); q = CubicSpline(t, p)(np.linspace(0, 1, k)); return [(X(a), Y(b)) for a, b in q]
    soft = Image.new("L", (n, n), 0); d = ImageDraw.Draw(soft)
    for s in (-1, 1): d.ellipse([X(s * .046) - .015 * S, Y(1.478) - .006 * S, X(s * .046) + .015 * S, Y(1.478) + .006 * S], fill=95)
    im.paste((246, 172, 160), mask=soft.filter(ImageFilter.GaussianBlur(45)))
    for s in (-1, 1):
        cx, cz = s * .0365, 1.5030; inner, outer = cx - s * .0175, cx + s * .0195
        top = [(inner, cz - .0030), (cx - s * .009, cz + .0062), (cx + s * .003, cz + .0092), (cx + s * .013, cz + .0068), (outer, cz + .0008)]; low = [(outer, cz + .0008), (cx + s * .013, cz - .0072), (cx, cz - .0098), (cx - s * .010, cz - .0080), (inner, cz - .0030)]
        shape = Image.new("L", (n, n), 0); ImageDraw.Draw(shape).polygon(curve(top) + curve(low), fill=255); eye = Image.new("RGB", (n, n), (250, 248, 252)); e = ImageDraw.Draw(eye); ix, iz, rx, rz = cx - s * .0005, cz - .0004, .0098, .0118
        for i in range(60):                        # iris, dark above and light below
            f = i / 59; c = tuple(int(a * (1 - f) + b * f) for a, b in zip((70, 40, 118), (197, 150, 246))); y0 = iz + rz - 2 * rz * f; h = math.sqrt(max(0, 1 - (1 - 2 * f) ** 2)) * rx; e.rectangle([X(ix - h), Y(y0), X(ix + h), Y(y0 - 2 * rz / 58)], fill=c)
        e.ellipse([X(ix - rx), Y(iz + rz), X(ix + rx), Y(iz - rz)], outline=(52, 28, 88), width=int(.0011 * S)); e.ellipse([X(ix - .0040), Y(iz + .0052), X(ix + .0040), Y(iz - .0050)], fill=(44, 20, 78)); e.ellipse([X(ix - .0062), Y(iz - .0040), X(ix + .0062), Y(iz - .0098)], fill=(214, 178, 252))
        e.ellipse([X(ix - .0066), Y(iz + .0078), X(ix - .0014), Y(iz + .0020)], fill="white"); e.ellipse([X(ix + .0030), Y(iz - .0036), X(ix + .0056), Y(iz - .0064)], fill="white")
        sh = Image.new("L", (n, n), 0); ImageDraw.Draw(sh).polygon(curve(top) + [(x, y + .0036 * S) for x, y in curve(top)[::-1]], fill=120); eye.paste((120, 100, 160), mask=sh.filter(ImageFilter.GaussianBlur(5))); im.paste(eye, mask=shape); d = ImageDraw.Draw(im)
        up = curve(top); w = [(.0008 + .0036 * math.sin(math.pi * min(1, (i / 59) * .78 + .14))) * S for i in range(60)]; d.polygon(up + [(x, y - q) for (x, y), q in zip(up, w)][::-1], fill=(44, 32, 48))
        ox, oy = X(outer), Y(cz + .0008); d.polygon([(ox - s * .004 * S, oy - .0052 * S), (ox + s * .0058 * S, oy - .0050 * S), (ox + s * .0005 * S, oy + .0014 * S)], fill=(44, 32, 48)); d.line(curve(low)[8:46], fill=(150, 104, 112), width=int(.00075 * S)); d.line(curve([(inner + s * .003, cz + .0085), (cx, cz + .0142), (outer - s * .003, cz + .0092)]), fill=(204, 142, 132), width=int(.0007 * S))
        b0 = curve([(cx - s * .0215, cz + .0128), (cx - s * .001, cz + .0205), (cx + s * .0225, cz + .0212)]); d.polygon(b0 + [(x, y - (.0036 * (1 - i / 59) ** .7 + .0004) * S) for i, (x, y) in enumerate(b0)][::-1], fill=(98, 88, 112))
    d = ImageDraw.Draw(im); d.line(curve([(.0012, 1.4790), (.0044, 1.4722), (.0010, 1.4700)]), fill=(214, 146, 130), width=int(.0010 * S)); d.line(curve([(-.0115, 1.4500), (-.004, 1.4508), (0, 1.4500), (.004, 1.4508), (.0115, 1.4502)]), fill=(166, 88, 88), width=int(.0010 * S)); d.line(curve([(-.0050, 1.4456), (0, 1.4446), (.0050, 1.4456)]), fill=(236, 172, 160), width=int(.0014 * S))
    im = im.resize((1024, 1024), Image.LANCZOS); p = f"{OUT}/swordswoman_face.png"; im.save(p); return bpy.data.images.load(p)
T.mat("face", (1, 1, 1), (.90, .74, .74), image=face())
for n, l, s, g in (("skin", "FDE2D1", "E3AFA3", 0), ("hair", "DFDCEB", "A29DBC", .035), ("hair2", "C9C5DB", "8D88AA", .02), ("navy", "433D63", "272340", 0), ("dark", "343248", "1D1B2C", 0), ("white", "EDE8DE", "A9A2B0", 0), ("lining", "D9D3CC", "9C95A4", 0), ("gold", "E0B968", "94682F", .5), ("brown", "67412F", "3A231C", .05), ("tan", "84583B", "4E3023", .05)): T.mat(n, hexc(l), hexc(s), g)
T.mat("steel", hexc("D9DEE8"), hexc("767F98"), metal=[(0, "4A4F62"), (.30, "6B7186"), (.42, "9AA0B2"), (.50, "8A90A4"), (.60, "C3C8D4"), (.76, "E0E4EB"), (.86, "FFFFFF"), (1, "E8ECF2")]); T.mat("steel2", hexc("AEB6C6"), hexc("596078"), metal=[(0, "2F3344"), (.4, "5C6278"), (.6, "868DA0"), (.85, "C9CED8"), (1, "9298AA")])

# ---------------------------------------------------------------- body
bpy.ops.import_scene.gltf(filepath=BASE); arm = [o for o in bpy.data.objects if o.type == "ARMATURE"][0]; J = {b.name: np.array(b.head_local) for b in arm.data.bones}
def limbs(P, legs=True, arms=True, torso=True):
    out = []
    if torso: out += [ball(P, (0, .004, .885), (.150, .108, .105)), ball(P, (0, .002, 1.02), (.108, .080, .12)), ball(P, (0, .004, 1.165), (.128, .092, .125)), cone(P, (-.115, .006, 1.292), (.115, .006, 1.292), .048, .048), ball(P, (.056, -.066, 1.180), (.062, .058, .060)), ball(P, (-.056, -.066, 1.180), (.062, .058, .060)), cone(P, (0, .010, 1.30), (0, -.012, 1.44), .046, .041)]
    for s in (-1, 1):
        m = np.array([s, 1, 1])
        if arms: out += [cone(P, J["upperarm_l"] * m, J["lowerarm_l"] * m, .047, .037), cone(P, J["lowerarm_l"] * m, J["hand_l"] * m, .038, .026)]
        if legs: out += [cone(P, (s * .083, 0, .86), J["calf_l"] * m, .086, .051), cone(P, J["calf_l"] * m, J["foot_l"] * m + [0, 0, .01], .050, .034), ball(P, (s * .150, .000, .365), (.046, .050, .10))]
    return blend(out, .028)
suit = lambda P: limbs(P) - .006
v, f = surface(suit, (-.50, -.24, .08), (.50, .18, 1.42), .0085); c = v[f].mean(1); cut = (np.abs(c[:, 0]) < .40) | (c[:, 2] > 1.02)
vneck = (np.abs(c[:, 0]) < np.clip((c[:, 2] - 1.115) * .62, 0, .085)) & (c[:, 1] < -.03) & (c[:, 2] < 1.262)
bare = (np.abs(c[:, 0]) < np.clip((c[:, 2] - 1.200) * .75, 0, .07)) & (c[:, 1] < -.03) & (c[:, 2] < 1.335)
mats = np.where(c[:, 2] < .93, "dark", "navy"); mats = np.where(vneck, "white", mats); 
T.put("body", v, f[cut], list(mats[cut]), None)
# boots with turned cuffs, straps
def leg(P, s, o): m = np.array([s, 1, 1]); return blend([cone(P, J["calf_l"] * m + [0, 0, .09], J["calf_l"] * m, .060, .052), cone(P, J["calf_l"] * m, J["foot_l"] * m, .050, .037), ball(P, (s * .150, .0, .365), (.046, .050, .10)), cone(P, J["foot_l"] * m + [0, .012, -.03], J["ball_l"] * m + [0, -.045, .010], .040, .030), cone(P, J["foot_l"] * m + [0, .03, -.045], J["foot_l"] * m + [0, .03, .02], .034, .034)], .03) - o
axis = lambda z: np.stack([np.interp(z, [.09, .467, .86], [.166, .135, .083]), np.interp(z, [.09, .467, .86], [-.03, -.045, -.0]), z], -1)
for s in (-1, 1):
    v, f = surface(lambda P: np.maximum(leg(P, s, .011), np.maximum(P[:, 2] - .555, .004 - P[:, 2])), (min(s * .05, s * .27), -.28, -.01), (max(s * .05, s * .27), .11, .58), .0075); T.put(f"boot{s}", v, f, "brown", None)
    a = np.linspace(0, 2 * np.pi, 33); D = np.stack([np.cos(a), np.sin(a), 0 * a], 1)
    def band(z, o, field, cen): C = cen(np.full(33, z)) if callable(cen) else np.array(cen); R = np.array([reach(field, C[0], D, .2)]).ravel(); return C + D * (R + o)[:, None] * [1, 1, 1]
    L = lambda P: leg(P, s, .011); cen = lambda z: axis(z) * [s, 1, 1]
    for z0, h, fl, m in ((.560, .080, .020, "tan"), (.215, .070, .024, "tan")): T.sheet(f"cuff{s}{z0}", [band(z0, .004, L, cen), band(z0 - h * .5, .004 + fl * .6, L, cen), band(z0 - h, .004 + fl, L, cen) + np.c_[0 * a, 0 * a, .012 * np.cos(a * 2)]], m, "calf_l" if s > 0 else "calf_r", .006)
    T.sheet(f"sole{s}", [np.stack([[s * .170 + math.cos(q) * .043 * (1 - .10 * math.sin(q)), -.085 + math.sin(q) * .128, z] for q in a]) for z in (.022, .002)], "dark", "foot_l" if s > 0 else "foot_r", .01)
S_ = lambda P: suit(P); TH = np.linspace(0, 2 * np.pi, 49)
def hoop(z, o, field=S_, tilt=0., cx=0., cy=0., phase=0., th=TH):
    """Points around the torso; angle 0 is the front."""
    D = np.stack([np.sin(th), -np.cos(th), 0 * th], 1); zz = z + tilt * np.sin(th + phase); torso = lambda P: limbs(P, legs=z < .8, arms=False) - .006; R = np.array([reach(torso, np.array([cx, cy, q]), d[None], .3)[0] for q, d in zip(zz, D)]); return np.c_[np.full(len(th), cx), np.full(len(th), cy), zz] + D * (R + o)[:, None]
def belt(name, z, w, tilt, o, mat="brown", phase=0., bone="spine_01"): T.sheet(name, [hoop(z + w / 2, o, tilt=tilt, phase=phase), hoop(z - w / 2, o, tilt=tilt, phase=phase)], mat, bone, .006)
belt("belt_chest", 1.100, .024, 0, .005, "tan", bone="spine_02"); belt("belt_a", .955, .036, .020, .011, "brown"); belt("belt_b", .935, .032, -.026, .018, "tan")
plate = lambda n, c, w, h, d, m, b, ink=.0012: (lambda K: None)(None) or T.put(n, np.array([[x * w / 2, y * d / 2, z * h / 2] for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)]) + np.asarray(c), [[0, 1, 3, 2], [4, 6, 7, 5], [0, 4, 5, 1], [2, 3, 7, 6], [0, 2, 6, 4], [1, 5, 7, 3]], m, b, ink=ink, smooth=False)
def buckle(n, x, z, w, h, o, b): p = hoop(z, o, th=np.array([math.asin(np.clip(x / .12, -1, 1))]))[0]; plate(n, p, w, h, .006, "steel", b); plate(n + "i", p - [0, .003, 0], w * .55, h * .5, .006, "brown", b, 0)
buckle("bk1", -.012, 1.100, .034, .034, .010, "spine_02"); buckle("bk2", -.055, .945, .040, .046, .018, "spine_01"); buckle("bk3", .058, .915, .040, .046, .024, "spine_01")
for z in (1.052, .997):                        # clasps
    for x in (-.026, .026): p = hoop(z, .006, th=np.array([x / .1]))[0]; plate(f"cl{z}{x}", p, .040, .011, .006, "steel", "spine_01"); plate(f"cd{z}{x}", p + [math.copysign(.020, x), 0, 0], .012, .020, .008, "steel", "spine_01")
front = np.array([hoop(z, .004, th=np.array([-.045, .045])) for z in np.linspace(1.10, .97, 6)]); T.sheet("placket", front, "gold", "spine_01", .003, ink=0)
for s in (-1, 1):                              # gold edge of the bodice
    zz = np.linspace(1.115, 1.262, 9); p = np.array([hoop(z, .004, th=np.array([math.asin(np.clip(s * (z - 1.115) * .62 / .135, -.9, .9))]))[0] for z in zz]); T.tube(f"vtrim{s}", p, .0048, .0030, (0, -1, 0), "gold", "spine_03", ink=.0008)
# high collar
a = np.linspace(.20, 2 * np.pi - .20, 37); T.sheet("collar", [np.stack([[math.sin(q) * r, -.004 - math.cos(q) * r * .98, z - .012 * math.cos(q) * (z > 1.36)] for q in a]) for r, z in ((.060, 1.325), (.0545, 1.352), (.0555, 1.384), (.0600, 1.408))], "navy", "neck_01", .005, trim="gold", trim_w=.0065, edges="lrt")

# coat skirts, open at the front, and the white points under them
def skirt(name, a0, a1, top, length, flare, mat, trim, wave=.0, corner=0., rows=16, cols=30, o=.012):
    th = np.linspace(a0, a1, cols); base = hoop(top, o, th=th); D = np.stack([np.sin(th), -np.cos(th), 0 * th], 1); G = []
    for i in range(rows):
        t = i / (rows - 1); e = np.abs(np.linspace(-1, 1, cols)); L = length + corner * e ** 4 if np.isscalar(corner) else length; q = base + D * ((flare * t ** 1.15 + .030 * math.sin(min(1, t * 3) * np.pi / 2)) + wave * t * np.sin(th * 7))[:, None] if np.ndim(wave * th) else base; q = q.copy(); q[:, 2] -= t * L; G.append(q)
    T.sheet(name, G, mat, {"pelvis": np.ones(rows * cols * 2)} if False else "pelvis", .005, trim=trim, trim_w=.012)
skirt("coat_l", .50, 2.95, .965, .50, .125, "navy", "gold", .016, .10); skirt("coat_r", 2 * np.pi - 2.95, 2 * np.pi - .50, .965, .50, .125, "navy", "gold", .016, .10)
skirt("points_l", .06, .95, .945, .105, .020, "white", "gold", .0, .075, 8, 12, .006); skirt("points_r", 2 * np.pi - .95, 2 * np.pi - .06, .945, .105, .020, "white", "gold", .0, .075, 8, 12, .006)

# thigh strap, hip pouch and gold scrollwork on the coat corners
s_ = .5; C_ = np.array([.105, -.006, .70]); q_ = np.linspace(0, 2 * np.pi, 33); T.sheet("thigh_strap", [C_ + np.c_[np.cos(q_) * .083, np.sin(q_) * .083, 0 * q_ + z] for z in (.016, -.016)], "tan", "thigh_l", .006); plate("strap_buckle", C_ + [.02, -.086, 0], .034, .040, .006, "steel", "thigh_l")
p_ = hoop(.915, .040, th=np.array([-1.35]))[0]; plate("pouch", p_, .050, .085, .100, "tan", "pelvis"); plate("pouch_flap", p_ + [-.004, 0, .032], .054, .092, .045, "brown", "pelvis")
for prt in [q for q in T.parts if q["name"] in ("coat_l", "coat_r")]:
    GG = prt["v"][:16 * 30].reshape(16, 30, 3); lead = 0 if prt["name"] == "coat_l" else 29; st = 1 if lead == 0 else -1
    for k_, (a_, b_) in enumerate(((1.2, 0), (2.4, 1.6), (1.6, 3.1))): u_ = np.linspace(0, 1, 26); rr_, cc_ = 14.2 - 6.5 * u_, lead + st * (1.6 + a_ * np.sin(u_ * np.pi) + .8 * np.sin(u_ * 9 + b_)); r0, c0 = np.clip(rr_.astype(int), 0, 14), np.clip(cc_.astype(int), 0, 28); fr_, fc_ = (rr_ - r0)[:, None], (cc_ - c0)[:, None]; pt = (GG[r0, c0] * (1 - fr_) + GG[r0 + 1, c0] * fr_) * (1 - fc_) + (GG[r0, c0 + 1] * (1 - fr_) + GG[r0 + 1, c0 + 1] * fr_) * fc_; o_ = pt - np.c_[0 * u_, 0 * u_, pt[:, 2]]; o_ /= np.linalg.norm(o_, axis=1, keepdims=True); T.tube(f"scroll_{prt['name']}{k_}", pt + o_ * .008, .0024 * np.sin(np.pi * (u_ * .9 + .08)), .0016, o_, "gold", "pelvis", ink=0)
# hands from the base model, gloved to the knuckles
hand = [o for o in bpy.data.objects if o.name.startswith("skin")][0]; n = len(hand.data.vertices); hv = np.empty(n * 3); hand.data.vertices.foreach_get("co", hv); hv = hv.reshape(-1, 3); hf = [list(p.vertices) for p in hand.data.polygons if hv[list(p.vertices), 2].max() < 1.06]; use = np.unique(np.concatenate(hf)); back = -np.ones(n, int); back[use] = np.arange(len(use)); names = {g.index: g.name for g in hand.vertex_groups}; HW = {}
for i, q in enumerate(use):
    for g in hand.data.vertices[int(q)].groups: HW.setdefault(names[g.group], np.zeros(len(use)))[i] = g.weight
hf = [[back[i] for i in q] for q in hf]; hv = hv[use]; w = np.minimum(np.linalg.norm(hv - J["hand_l"], axis=1), np.linalg.norm(hv - J["hand_l"] * [-1, 1, 1], axis=1)); T.put("hands", hv, hf, ["brown" if w[q].mean() < .098 else "skin" for q in hf], HW, ink=.0010)
for o in list(bpy.data.objects):
    if o.type == "MESH": bpy.data.objects.remove(o)

# ---------------------------------------------------------------- armour
def round_limb(A, B, t, r, k=25, start=0., span=2 * np.pi, out=None):
    d = unit(B - A); x = unit(np.cross(d, [0, 1, 0]) if out is None else np.asarray(out) - d * (np.asarray(out) @ d)); y = np.cross(d, x); q = np.linspace(start, start + span, k); return A + (B - A) * t + (np.cos(q)[:, None] * x + np.sin(q)[:, None] * y) * np.asarray(r).reshape(-1, 1)
for s, side in ((1, "l"), (-1, "r")):
    m = np.array([s, 1, 1]); E, W, U = J["lowerarm_l"] * m, J["hand_l"] * m, J["upperarm_l"] * m; q = np.linspace(0, 2 * np.pi, 25)
    T.sheet(f"bracer{side}", [round_limb(E, W, t, r + .004 * np.cos(q) * (t < .3), out=(s, 0, .4)) for t, r in ((.10, .060), (.20, .051), (.45, .044), (.75, .038), (.93, .040), (1.0, .046))], "steel", f"lowerarm_{side}", .005, trim="steel2", trim_w=.008, edges="tb")
    for t in (.35, .62): T.sheet(f"brstrap{side}{t}", [round_limb(E, W, t + d, .0515 - t * .016) for d in (-.045, .045)], "brown", f"lowerarm_{side}", .004)
    T.sheet(f"armband{side}", [round_limb(U, E, t, .048) for t in (.72, .82)], "tan", f"upperarm_{side}", .005)
U, E = J["upperarm_l"], J["lowerarm_l"]          # three plates on her left shoulder
for i, (t0, t1, r0, r1) in enumerate(((.52, .74, .068, .076), (.34, .58, .076, .084))): T.sheet(f"lame{i}", [round_limb(U, E, t0 + (t1 - t0) * k, r0 + (r1 - r0) * k, 21, -1.75, 3.5, out=(1, 0, .75)) for k in (0, .5, 1)], "steel", "upperarm_l", .006, trim="steel2", trim_w=.007, edges="b")
C, d = U + np.array([.012, 0, .012]), unit(E - U); o_ = unit(np.array([1, 0, .75]) - d * (np.array([1, 0, .75]) @ d)); y_ = np.cross(d, o_); G = []
for i in range(9):
    p = i / 8 * 1.72; ring = []
    for q in np.linspace(-1.9, 1.9, 23): ring.append(C + (-d * math.cos(p) + (o_ * math.cos(q) + y_ * math.sin(q)) * math.sin(p)) * (.092 + .008 * (i == 8)) * np.array([1, 1.02, 1]))
    G.append(ring)
T.sheet("pauldron", G, "steel", "clavicle_l", .006, trim="steel2", trim_w=.010, edges="b"); pts = [C + (-d * math.cos(p) + (o_ * math.cos(q) + y_ * math.sin(q)) * math.sin(p)) * .0965 for p, q in zip(.62 + .55 * np.sin(np.linspace(0, 5.2, 40)) * np.linspace(.4, 1, 40) * .6 + .25, np.linspace(-1.45, 1.3, 40))]; T.tube("scroll", pts, .0026, .0022, np.array(pts) - C, "steel2", "clavicle_l", ink=0)

# ---------------------------------------------------------------- cape: draped collar and a long back
th = np.linspace(0, 2 * np.pi, 49); fold = lambda z: .0055 * np.sin(z * 150 + 2.6 * np.cos(th - .9)) * (np.cos(th) > -.3)
ring = lambda rx, ry, z, dip, y0=.0: np.stack([(rx + fold(z)) * np.sin(th) * (1 + .03 * np.sin(5 * th)), y0 - (ry + fold(z)) * np.cos(th), z - dip * (np.cos(th) * .5 + .5) ** 1.5 + .006 * np.sin(6 * th + z * 40)], 1)
T.sheet("drape", [*[ring(a_, b_, z_, d_, .004) for a_, b_, z_, d_ in zip(*(PchipInterpolator(np.linspace(0, 1, 5), c_)(np.linspace(0, 1, 26)) + (0 * np.linspace(0, 1, 26) if i_ < 2 else 0) for i_, c_ in enumerate(([.070, .105, .145, .168, .166], [.066, .088, .108, .118, .118], [1.375, 1.372, 1.342, 1.306, 1.284], [.034, .045, .052, .052, .046]))))]], "white", "spine_03", .007)
rows, cols = 22, 34; G = []
for i in range(rows):
    t = i / (rows - 1); u = np.linspace(-1, 1, cols); sp = .155 + .30 * t ** .9; x = u * sp - .20 * t ** 1.6; y = .105 + .030 * (1 - u ** 2) + .20 * t ** 1.3 - .05 * np.abs(u) ** 3 * (1 - t) + .034 * t ** .7 * np.sin(u * 8.5 + 1.2 * t); z = 1.305 - t * (.98 + .10 * np.abs(u) ** 3) + .10 * t ** 2 * (u < 0) * np.abs(u); G.append(np.stack([x, y, z], 1))
T.sheet("cape", G, "white", "spine_03", .005, trim="gold", trim_w=.014)
b = np.array([.118, -.108, 1.262]); k = 20
for r, dpt, m_ in ((.030, .008, "steel2"), (.024, .014, "steel"), (.008, .018, "gold")): qq = np.arange(k) * 2 * np.pi / k; V = np.concatenate([b + np.stack([np.cos(qq) * r, 0 * qq + y, np.sin(qq) * r], 1) for y in (0, -dpt)]); T.put(f"brooch{r}", V, [[i, (i + 1) % k, k + (i + 1) % k, k + i] for i in range(k)] + [list(range(k, 2 * k))], m_, "spine_03", ink=.001, smooth=False)
T.tube("cord", CubicSpline([0, .5, 1], [(.095, -.120, 1.268), (.045, -.126, 1.258), (-.012, -.118, 1.274)])(np.linspace(0, 1, 14)), .0062, .0055, (0, -1, 0), "gold", "spine_03", ink=.001)

# ---------------------------------------------------------------- head: rings from chin to crown
HZ = np.array([1.4205, 1.4245, 1.434, 1.448, 1.466, 1.486, 1.508, 1.532, 1.560, 1.590, 1.618, 1.640, 1.652, 1.656]); half = PchipInterpolator(HZ, [.004, .0125, .0265, .0420, .0555, .0640, .0685, .0705, .0720, .0715, .0625, .0430, .0200, .002]); fr = PchipInterpolator(HZ, [.0800, .0880, .0915, .0905, .0890, .0890, .0880, .0905, .0940, .0910, .0790, .0560, .0270, .002]); bk = PchipInterpolator(HZ, [-.055, -.040, -.012, .015, .042, .066, .086, .099, .106, .104, .090, .063, .030, .002])
YC = -.012; zz = np.concatenate([np.linspace(1.4205, 1.436, 7), np.linspace(1.441, 1.61, 38), np.linspace(1.617, 1.656, 11)]); k = 72; q = np.arange(k) * 2 * np.pi / k; V = []
for z in zz:
    c_, s_ = np.cos(q), np.sin(q); e = .86; x = half(z) * np.sign(s_) * np.abs(s_) ** e; y = np.where(c_ > 0, -fr(z) * np.abs(c_) ** (1.02), bk(z) * np.abs(c_) ** .9); nose = .0135 * np.exp(-((z - 1.4745) / .0072) ** 2 - (x / .0060) ** 2) + .0045 * np.exp(-((z - 1.488) / .013) ** 2 - (x / .0055) ** 2); lips = .0022 * np.exp(-((z - 1.4490) / .0055) ** 2 - (x / .012) ** 2); sock = .0038 * np.exp(-((z - 1.504) / .012) ** 2 - ((np.abs(x) - .034) / .018) ** 2)
    V.append(np.stack([x, YC + y - (nose + lips - sock) * (c_ > .2), np.full(k, z)], 1))
V = np.concatenate(V); F = [[i * k + j, i * k + (j + 1) % k, (i + 1) * k + (j + 1) % k, (i + 1) * k + j] for i in range(len(zz) - 1) for j in range(k)] + [list(range(k))[::-1], [(len(zz) - 1) * k + j for j in range(k)]]
q0 = V[F[k * 20 + 5]]; F = F if np.cross(q0[1] - q0[0], q0[2] - q0[0]) @ (q0.mean(0) - [0, 0, q0[0, 2]]) > 0 else [g[::-1] for g in F]
UV = np.stack([(V[:, 0] - FX) / FW + .5, (V[:, 2] - FZ) / FW], 1); UV[V[:, 1] > -.02] = (.5, .93); T.put("head", V, F, "face", "head", uv=UV, ink=.0012)
for s in (-1, 1): T.put(f"ear{s}", *(lambda v, f: (v, f))(*surface(lambda P: blend([ball(P, (s * .0725, -.004, 1.500), (.0075, .014, .022)), ball(P, (s * .070, -.006, 1.484), (.006, .009, .012))], .008), (s * .0725 - .02, -.03, 1.46), (s * .0725 + .02, .03, 1.54), .003)), "skin", "head", ink=.0008)

# ---------------------------------------------------------------- hair
def skull(z, a, o):      # a = 0 is the front
    z = np.clip(z, 1.43, 1.6555); c_, s_ = np.cos(a), np.sin(a); return np.stack([(half(z) + o) * np.sign(s_) * np.abs(s_) ** .9, YC + np.where(c_ > 0, -(fr(z) + o) * np.abs(c_), (bk(z) + o) * np.abs(c_) ** .95), z], -1)
cap = []; 
for z in np.r_[np.linspace(1.47, 1.63, 14), np.linspace(1.637, 1.656, 7)]: aa = np.linspace(0, 2 * np.pi, 49); lim = np.interp(z, [1.47, 1.545, 1.60, 1.625], [1.75, 1.40, .85, 0.]); aa = lim + aa / (2 * np.pi) * (2 * np.pi - 2 * lim); cap.append(skull(np.full(49, z), aa, .0125) + [0, 0, .0125 * (z - 1.47) / .186])
T.sheet("hair_cap", cap, "hair", "head", .010, ink=.0012)
CEN = np.array([0, .0, 1.53])
def lock(name, pts, w, thick=.0075, pw=.75, tip=.0006, bones="head", grow=.10, n=22):
    p = np.array(pts, float); d = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]; t = np.linspace(0, 1, n); P = CubicSpline(d / d[-1], p)(t); prof = np.minimum(1, (t + .06) / grow) ** .6 * (1 - t ** 2.6) ** pw; cen = np.where(P[:, 2:] > 1.47, CEN, np.c_[0 * t, 0 * t + .0, P[:, 2]]); T.tube(name, P, w * prof + tip, thick * prof + tip * .7, P - cen, "hair2" if name[:4] in ("back", "stra") and int(name[-1]) % 2 else "hair", bones, 8, ridge=.25)
def fringe(name, a0, a1, z1, w, bow=.018, off=.0): 
    part = np.array([.012, -.045, 1.672]); z = np.linspace(1.655, z1, 5)[1:]; a = np.linspace(a0, a1, 4); lock(name, [part, *[skull(np.array(zz_), np.array(aa_), .013 + bow * math.sin(math.pi * min(1, (i + 1) / 4.3)) * .7 + off) + [0, 0, .010 * (i == 0)] for i, (zz_, aa_) in enumerate(zip(z, a))]], w)
for i, (a0, a1, z1, w) in enumerate(((-.10, -.16, 1.520, .0105), (-.32, -.42, 1.519, .0150), (-.55, -.68, 1.514, .0150), (-.80, -.86, 1.488, .0150), (-1.02, -1.10, 1.462, .0150), (.18, .52, 1.528, .0110), (.45, .82, 1.512, .0145), (.75, 1.06, 1.482, .0150), (1.00, 1.24, 1.455, .0140), (-.20, -.22, 1.522, .0100), (-.68, -.78, 1.504, .0110))): fringe(f"fringe{i}", a0, a1, z1, w, off=.0025 * (i % 3))
crown = np.array([.010, -.010, 1.676])
for s in (-1, 1):                              # face-framing lengths
    for j, (x, w, zend) in enumerate(((.079, .0135, 1.16), (.086, .0120, 1.24), (.072, .0085, 1.29))): lock(f"side{s}{j}", [crown, (s * .055, -.045 + .012 * j, 1.642), (s * .085, -.050 + .020 * j, 1.565), (s * x, -.062 + .018 * j, 1.47), (s * (x + .012), -.085 + .018 * j, 1.36), (s * (x + .020), -.128 + .02 * j, zend + .06), (s * (x + .002), -.140 + .02 * j, zend)], w, bones="head")
n = 30                                          # long back hair, lifted by the wind toward her right
for i in range(n):
    u = i / (n - 1) * 2 - 1; a = math.pi + u * 1.62; layer = i % 3; top = skull(np.array(1.632), np.array(a), .017) + [0, 0, .008]; mid = skull(np.array(1.535), np.array(a), .021 + .004 * layer); low = skull(np.array(1.445), np.array(math.pi + u * 1.45), .034 + .005 * layer); wind = .30 * (.55 + .45 * rng.random()) * (1.15 - u) / 2; z = rng.uniform(.98, 1.10) + .10 * wind / .3
    bx = u * .115; lock(f"back{i}", [crown, top, mid, low, (bx * 1.15 - wind * .22, .118 + .012 * layer, 1.34), (bx * 1.25 - wind * .62, .150 + .012 * layer, 1.20 + .02 * math.sin(i)), (bx * 1.2 - wind * 1.05 + .02 * math.sin(i * 2.1), .150, z)], .0165 + .003 * (layer == 0), .009, .7)
for i in range(6): y = .05 + .02 * i; lock(f"stray{i}", [(-.075, .03, 1.52), (-.10, .055, 1.43), (-.17 - .02 * i, .085, 1.34 - .02 * i), (-.27 - .025 * i, .10, 1.27 - .025 * i), (-.36 - .03 * i, .11, 1.25 - .035 * i)], .0065, .004)
def braid(name, path, r0, r1, turns):           # two strands crossing
    P = CubicSpline(np.linspace(0, 1, len(path)), np.array(path, float))(np.linspace(0, 1, turns))
    for i in range(turns - 1):
        d = unit(P[i + 1] - P[i]); o = unit(P[i] - np.array([0, 0, P[i][2]])); sd = np.cross(d, o); s = 1 if i % 2 else -1; r = r0 + (r1 - r0) * i / turns; L = np.linalg.norm(P[i + 1] - P[i]); t = np.linspace(-1, 1, 9); pp = P[i] + d * (t * L * 1.25)[:, None] + sd * (s * r * (.55 - .75 * t))[:, None] + o * (.25 * r * (1 - t ** 2))[:, None]; T.tube(f"{name}{i}", pp, r * .62 * np.sqrt(1 - .93 * t ** 2), r * .55 * np.sqrt(1 - .93 * t ** 2), o, "hair", "head", 8, ink=.0010)
braid("braid", [(.052, -.060, 1.628), (.083, -.030, 1.588), (.097, .012, 1.555), (.094, .055, 1.535)], .0155, .0150, 9); braid("plait", [(.092, -.020, 1.50), (.098, -.040, 1.43), (.104, -.070, 1.36), (.108, -.112, 1.29), (.104, -.128, 1.22)], .0105, .0065, 17)

# ---------------------------------------------------------------- sword, held point down in her left hand
def prism(name, outline, th, mat, M, ink=.0014, ridge=0.):
    p = np.array(outline, float); n = len(p); c = np.c_[p[:, 0], np.full(n, th / 2), p[:, 1]]; V = np.concatenate([c, c * [1, -1, 1]]); F = [list(range(n)), list(range(n, 2 * n))[::-1]] + [[(i + 1) % n, i, n + i, n + (i + 1) % n] for i in range(n)]
    if ridge: V = np.concatenate([V, [[0, ridge, p[:, 1].min() + .06], [0, ridge, p[:, 1].max()], [0, -ridge, p[:, 1].min() + .06], [0, -ridge, p[:, 1].max()]]])
    T.put(name, V @ M[:3, :3].T + M[:3, 3], F, mat, "hand_l", ink=ink, smooth=False)
h0 = J["hand_l"]; grip = np.array([.462, -.226, .962]); zax = unit(np.array([-.30, .55, .62])); xax = unit(np.cross([0, 1, 0.2], zax)); yax = np.cross(zax, xax); MM = np.eye(4); MM[:3, :3] = np.stack([xax, yax, zax], 1); MM[:3, 3] = grip
sym = lambda pts: pts + [(-x, z) for x, z in pts[::-1] if x > 1e-6]
prism("blade", sym([(.021, -.09), (.030, -.14), (.024, -.19), (.0225, -.60), (.018, -.86), (.0, -.98)]), .009, "steel", MM); prism("fuller", sym([(.006, -.10), (.0045, -.55), (.0, -.62)]), .0115, "steel2", MM, 0)
prism("guard", sym([(.018, -.055), (.060, -.066), (.098, -.050), (.116, -.066), (.108, -.092), (.092, -.086), (.055, -.098), (.024, -.125), (.0, -.150)]), .022, "steel2", MM); prism("gem", sym([(.0, -.062), (.013, -.080), (.0, -.100)]), .030, "gold", MM, .0008)
t = np.linspace(-.055, .105, 23); T.tube("grip", grip + zax * t[:, None], .0125 + .0012 * (np.arange(23) % 2), .0125 + .0012 * (np.arange(23) % 2), yax, "brown", "hand_l", ink=.001); prism("pommel", sym([(.012, .100), (.022, .118), (.014, .140), (.0, .160)]), .024, "steel", MM)

# ---------------------------------------------------------------- skin to the game's skeleton, pose, picture
main = ["pelvis", "spine_01", "spine_02", "spine_03", "neck_01"] + [f"{b}_{s}" for s in "lr" for b in ("clavicle", "upperarm", "lowerarm", "hand", "thigh", "calf", "foot", "ball")]
seg = {b: (np.array(arm.data.bones[b].head_local), None) for b in main}; ends = dict(pelvis="spine_01", spine_01="spine_02", spine_02="spine_03", spine_03="neck_01", neck_01="head"); 
for s in "lr": ends.update({f"clavicle_{s}": f"upperarm_{s}", f"upperarm_{s}": f"lowerarm_{s}", f"lowerarm_{s}": f"hand_{s}", f"hand_{s}": f"middle_01_{s}", f"thigh_{s}": f"calf_{s}", f"calf_{s}": f"foot_{s}", f"foot_{s}": f"ball_{s}"})
def weigh(P, _):
    D = []
    for b in main:
        a = J[b]; e = J[ends[b]] if b in ends else a + [0, -.05, 0]; r = dict(pelvis=.13, spine_01=.10, spine_02=.105, spine_03=.12, neck_01=.045).get(b, .075 if "thigh" in b else .05); d = cone(P, a, e, r, r); d = np.where((P[:, 0] * (1 if b.endswith("_l") else -1) < -.004) & (b[-2:] in ("_l", "_r")), 9, d); D.append(d)
    D = np.stack(D, 1); w = np.exp(-(D - D.min(1, keepdims=True)) / .012); w[w < .06] = 0; w /= w.sum(1, keepdims=True); return {b: w[:, i] for i, b in enumerate(main) if w[:, i].max() > 0}
obs = T.finish(arm, weigh); print("triangles", sum(sum(len(p.vertices) - 2 for p in o.data.polygons) for o in obs), "parts", len(obs))
bpy.context.view_layer.objects.active = arm; bpy.ops.wm.save_as_mainfile(filepath=f"{OUT}/swordswoman.blend")
def turn(b, axis, deg):
    pb = arm.pose.bones[b]; bpy.context.view_layer.update(); M = pb.matrix.copy(); h = M.to_translation(); pb.matrix = Matrix.Translation(h) @ Matrix.Rotation(math.radians(deg), 4, Vector(axis)) @ Matrix.Translation(-h) @ M; bpy.context.view_layer.update()
turn("head", (0, 0, 1), -10); turn("thigh_l", (0, 1, 0), -3); turn("thigh_r", (0, 1, 0), 3)
aim(arm, "upperarm_r", "lowerarm_r", (-.50, -.10, -.86)); aim(arm, "lowerarm_r", "hand_r", np.array([-.085, -.205, 1.245]) - where(arm, "lowerarm_r")); aim(arm, "hand_r", "middle_01_r", (.62, -.25, .60))
aim(arm, "upperarm_l", "lowerarm_l", (.62, .16, -.77)); aim(arm, "lowerarm_l", "hand_l", np.array([.215, -.215, .985]) - where(arm, "lowerarm_l"))
R0 = np.array((arm.matrix_world @ arm.pose.bones["hand_l"].matrix).to_3x3()) @ np.linalg.inv(np.array(arm.data.bones["hand_l"].matrix_local.to_3x3())); spin(arm, "hand_l", R0 @ -zax, (.60, -.42, -.70))
for f_ in ("index", "middle", "ring", "pinky"):
    for sd in "lr":
        for n_, dg in (("01", 45), ("02", 60), ("03", 40)): h_ = where(arm, f"index_01_{sd}") - where(arm, f"pinky_01_{sd}"); turn(f"{f_}_{n_}_{sd}", tuple(h_ / np.linalg.norm(h_)), dg if sd == "r" else -dg)
G = Kit(2); G.quad("floor", [(-4, -4, 0), (4, -4, 0), (4, 5, 0), (-4, 5, 0)]); T.mat("floor", hexc("D8C9A8"), hexc("A08E78")); G.finish("floor", {"floor": T.mats["floor"]})
res = dict(sun=(48, 0, -32), sun_power=3.1, sun_colour=(1, 1, 1), sky=(.55, .66, .74), sky_power=1.0, look="None")
def pic(name, eye, at, lens, size, n): shoot(f"{OUT}/{name}.png", eye, at, lens, size, n, **res)
bpy.context.scene.view_settings.view_transform = "Standard"
import lbkit
_old = bpy.ops.render.render
class V_: pass
bpy.context.scene.render.film_transparent = False
pic("swordswoman", (-.45, -4.1, 1.16), (.10, 0, .87), 56, (760, 900) if QUICK else (1140, 1350), 24 if QUICK else 64); pic("swordswoman_face_view", (-.18, -1.3, 1.50), (.0, 0, 1.475), 72, (800, 700), 24 if QUICK else 64)
export_toon(f"{OUT}/swordswoman.glb", T.parts, obs, arm, T.mats)
