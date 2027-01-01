"""Shapes the Cinderveil open world from the world map picture. Usage: build_world.py <out dir>
Writes for Unreal: height.png (16 bit, 4033 x 4033, 2 m a point, 8 km across, Z scale 400), one 8 bit mask per ground
layer and world.json (sites, roads, rivers in centimetres from the world centre). X is east and Y is south, as on the map."""
import sys, os, json
import numpy as np
np.seterr(invalid="ignore")
from PIL import Image
from scipy.ndimage import gaussian_filter, zoom, distance_transform_edt, map_coordinates
from scipy.spatial import cKDTree
OUT = sys.argv[1]; os.makedirs(OUT, exist_ok=True)
SIZE, FULL, N = 8064.0, 4033, 1009
rng = np.random.default_rng(12)
P = lambda x, y: np.array([x / 1520 * SIZE, (y - 60) / 1020 * SIZE])        # map picture pixel to metres
line = lambda *p: np.array([P(*q) for q in p])

SITES = {  # name: (map pixel, flat radius m, ground height m, region)
    "Hearthhaven": ((1185, 600), 230, 62, "forest edge"), "RiversBend": ((725, 535), 330, 34, "river plain"), "Ironridge": ((315, 385), 210, 300, "snow"),
    "NorthPass": ((509, 195), 80, 330, "mountain"), "Greenvale": ((1345, 335), 190, 70, "farmland"), "Shadowfen": ((930, 795), 130, 30, "swamp"),
    "Baywatch": ((262, 868), 110, 9, "coast"), "EastLantern": ((1002, 565), 40, 48, "meadow"), "MeadowWatchtower": ((900, 330), 45, 88, "meadow"),
    "StandingStones": ((840, 700), 60, 58, "meadow"), "ForestRuins": ((1290, 760), 60, 60, "forest"), "SorcererRuin": ((1400, 960), 90, 66, "dark forest"),
    "SpiderCave": ((975, 935), 60, 44, "dark forest"), "MountainShrine": ((150, 300), 80, 520, "snow"), "FloodedCathedral": ((560, 480), 70, 190, "mountain"),
}
RIVERS = {"Veil": (line((1175, 60), (1165, 130), (1080, 200), (930, 262), (965, 330), (900, 400), (822, 470), (842, 560), (790, 618), (700, 628), (605, 640), (645, 712), (570, 790), (545, 850), (548, 900)), 22),
          "Ironfall": (line((330, 270), (225, 325), (212, 390), (228, 470), (200, 560), (250, 660), (300, 790), (290, 835), (330, 900)), 12),
          "Whisper": (line((1480, 640), (1390, 690), (1300, 790), (1200, 830), (1090, 860), (930, 850), (800, 870), (700, 860), (600, 880)), 7)}
ROADS = {"North": line((725, 500), (738, 400), (740, 215), (640, 185), (509, 195), (400, 240), (345, 300), (330, 340)), "West": line((655, 560), (560, 585), (430, 575), (230, 552), (200, 640), (250, 790), (270, 860)),
         "East": line((800, 550), (900, 580), (1002, 565), (1100, 585), (1160, 600)), "Farm": line((740, 215), (900, 200), (1060, 235), (1190, 250), (1345, 335)), "Lantern": line((1200, 625), (1240, 680), (1255, 740), (1290, 760), (1330, 850), (1400, 960)),
         "South": line((722, 600), (725, 700), (725, 790), (770, 880), (745, 985), (850, 985), (975, 935), (1100, 910), (1215, 890)), "Coast": line((725, 790), (600, 775), (512, 740), (430, 810), (330, 830), (270, 860)), "Fen": line((725, 790), (850, 800), (930, 795), (1040, 810), (1150, 830), (1240, 740)),
         "Greenvale": line((1345, 380), (1290, 480), (1215, 570))}
PEAKS = [(262, 85, 900, 520), (430, 100, 720, 420), (145, 190, 820, 460), (75, 350, 760, 430), (530, 290, 640, 330), (440, 430, 560, 300), (345, 640, 500, 300), (90, 600, 560, 330), (610, 215, 420, 230), (30, 130, 780, 420), (250, 470, 430, 230), (560, 420, 480, 240)]
COAST = line((-60, 850), (90, 835), (170, 850), (215, 872), (300, 890), (420, 872), (500, 842), (580, 848), (640, 900), (625, 945), (560, 965), (528, 1010), (560, 1130), (-60, 1130))

def noise(n, features, octaves=6, fall=.5, ridged=False, seed=0):
    """Fractal noise from smooth value lattices, about -1 to 1."""
    r = np.random.default_rng(seed); out = np.zeros((n, n), np.float32); amp, tot = 1., 0
    c = np.linspace(0, 1, n)
    for o in range(octaves):
        f = features * 2 ** o; g = r.uniform(-1, 1, (f + 4, f + 4)).astype(np.float32)
        a = c * f + 1; Y, X = np.meshgrid(a, a, indexing="ij"); l = map_coordinates(g, [Y, X], order=3 if n < 2000 else 2, mode="nearest") * 1.4
        if ridged: l = 1 - 2 * np.abs(l)
        out += amp * l; tot += amp; amp *= fall
    return out / tot
smooth = lambda x, a, b: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))
def spline(p, step=6.0):
    from scipy.interpolate import CubicSpline
    t = np.r_[0, np.cumsum(np.sqrt(np.linalg.norm(np.diff(p, axis=0), axis=1)))]; s = CubicSpline(t, p)(np.linspace(0, t[-1], 4000))
    d = np.r_[0, np.cumsum(np.linalg.norm(np.diff(s, axis=0), axis=1))]; k = np.arange(0, d[-1], step); return np.stack([np.interp(k, d, s[:, i]) for i in (0, 1)], 1)
def near(pts, n, reach):
    """Distance to a line and the index of its nearest point, on an n x n grid."""
    g = np.linspace(0, SIZE, n); X, Y = np.meshgrid(g, g); d, i = cKDTree(pts).query(np.c_[X.ravel(), Y.ravel()], distance_upper_bound=reach); return d.reshape(n, n), np.minimum(i, len(pts) - 1).reshape(n, n)

# ---- large shapes at 8 m
g = np.linspace(0, SIZE, N); X, Y = np.meshgrid(g, g)
wx, wy = noise(N, 6, 4, seed=1) * 150, noise(N, 6, 4, seed=2) * 150; XW, YW = X + wx, Y + wy
from matplotlib.path import Path
sea = Path(COAST).contains_points(np.c_[(X + wx * .5).ravel(), (Y + wy * .5).ravel()]).reshape(N, N)
cell = SIZE / (N - 1); shore = distance_transform_edt(~sea) * cell - distance_transform_edt(sea) * cell
mount = np.zeros((N, N))
for x, y, h, r in PEAKS:
    c = P(x, y); d = np.hypot(XW - c[0], (YW - c[1]) * .85) / (r * 3.0); mount = np.maximum(mount, .86 * h * np.exp(-(d ** 1.45) * 1.7)) + .05 * h * np.exp(-(d ** 2) * .8)
ridge = noise(N, 9, 6, .52, True, 3); rough = smooth(mount, 40, 420)
land = 34 + 46 * noise(N, 5, 4, .45, seed=4) + 20 * noise(N, 15, 4, seed=5) + smooth(X, 2500, 7600) * 22 + smooth(-Y, -4500, -300) * 24
H = land + mount * (.80 + .42 * ridge * rough); H = np.where(H > 620, 620 + (H - 620) * .62, H); H = np.where(shore > 0, np.minimum(H, 4 + shore * .16 + rough * 400 + smooth(shore, 40, 90) * 14 * (1 + noise(N, 14, 3, seed=6))) , np.maximum(-42, shore * .14 - 1.5))
H = np.maximum(H, np.where(shore > 0, 1.2, -60))

# ---- rain erosion: many drops at once, each carrying soil downhill
def erode(H, drops, steps=70, batch=12000):
    h = H.copy(); n = h.shape[0]; w = np.maximum(.15, rough).ravel(); w = w / w.sum()
    for _ in range(drops // batch):
        k = rng.choice(n * n, batch, p=w); p = np.stack([k // n, k % n], 1).astype(float) + rng.random((batch, 2)); p = np.clip(p, 2, n - 3); v = np.zeros((batch, 2)); soil = np.zeros(batch); water = np.ones(batch)
        for s in range(steps):
            i = p.astype(int); f = p - i; a, b = i[:, 0], i[:, 1]; h00, h01, h10, h11 = h[a, b], h[a, b + 1], h[a + 1, b], h[a + 1, b + 1]
            gy = (h10 - h00) * (1 - f[:, 1]) + (h11 - h01) * f[:, 1]; gx = (h01 - h00) * (1 - f[:, 0]) + (h11 - h10) * f[:, 0]
            v = v * .25 - np.stack([gy, gx], 1) * .75; L = np.linalg.norm(v, axis=1) + 1e-6; q = np.clip(p + v / L[:, None], 2, n - 3); j = q.astype(int); drop = h[a, b] - h[j[:, 0], j[:, 1]]
            cap = np.clip(drop, 0, 14) * water * .55; move = np.where((soil > cap) | (drop < 0), -np.minimum(soil, np.where(drop < 0, np.minimum(-drop, soil), (soil - cap) * .3)), np.minimum((cap - soil) * .16, np.maximum(drop, 0) * .3))
            np.add.at(h, (a, b), -move * .8); np.add.at(h, (a + 1, b), -move * .1); np.add.at(h, (a, b + 1), -move * .1); soil += move; water *= .975; p = q
    return h
H = erode(H, 240000, 60); H = H * .75 + gaussian_filter(H, .8) * .25

# ---- full detail at 2 m
F = map_coordinates(H, np.meshgrid(np.linspace(0, N - 1, FULL), np.linspace(0, N - 1, FULL), indexing="ij"), order=3)
big = lambda a: map_coordinates(a, np.meshgrid(np.linspace(0, N - 1, FULL), np.linspace(0, N - 1, FULL), indexing="ij"), order=1)
R = big(rough); S = big(shore); F += noise(FULL, 130, 4, .5, True, 7) * (.5 + 9 * R) * (S > 20) + noise(FULL, 500, 2, seed=8) * .25
g = np.linspace(0, SIZE, FULL); X, Y = np.meshgrid(g, g); at = lambda p, a: map_coordinates(a, [p[:, 1] / SIZE * (FULL - 1), p[:, 0] / SIZE * (FULL - 1)], order=1, mode="nearest")
flat = np.zeros((FULL, FULL), np.float32); info = dict(size_cm=SIZE * 100, z_scale=400, sites={}, rivers={}, roads={})
cm = lambda p, z: [[round(float((a - SIZE / 2) * 100)), round(float((b - SIZE / 2) * 100)), round(float(c * 100))] for (a, b), c in zip(p, z)]
for name, (px, r, h, region) in SITES.items():
    c = P(*px); d = np.hypot(X - c[0], Y - c[1]); q = F[d < r]; h = h if region == 'coast' else float(np.median(q)); m = 1 - smooth(d, r, r + max(60, 1.3 * float(np.ptp(q)))); F = F * (1 - m) + h * m; flat = np.maximum(flat, m)
    info["sites"][name] = dict(centre=cm([c], [h])[0], radius=r * 100, region=region)
river = np.full((FULL, FULL), 1e9, np.float32); wet = np.zeros((FULL, FULL), bool)
for name, (pts, half) in RIVERS.items():
    p = spline(pts); z = at(p, gaussian_filter(F, 12)) - 5; z = np.minimum.accumulate(z); k = 45; z = np.convolve(np.pad(z, k, mode="edge"), np.ones(2 * k + 1) / (2 * k + 1), "valid"); z = np.maximum(z, -.6)
    w = half * (1 + .35 * np.sin(np.arange(len(p)) * .02)) * np.interp(np.arange(len(p)) / len(p), [0, .5, 1], [.6, 1, 1.35]); d, i = near(p, FULL, 420)
    ww, zz = w[i], z[i]; valley = 1 - smooth(d, ww + 6, ww + 130 + 160 * (1 - R)); F = np.where(d < 420, np.minimum(F, F * (1 - valley) + (zz + 2.5 + np.maximum(0, d - ww) * .035) * valley), F)
    bed = zz - 3.2 * (1 - np.clip(d / (ww + .1), 0, 1) ** 2) * (half / 12) ** .5 - .2; F = np.where(d < ww, bed, np.where(d < ww + 14, np.minimum(F, zz + (d - ww) * .28), F)); river = np.minimum(river, np.where(d < 420, d - ww, 1e9)); wet |= d < ww
    info["rivers"][name] = dict(points=cm(p[::8], z[::8]), half_width=[round(float(a) * 100) for a in w[::8]])
road = np.full((FULL, FULL), 1e9, np.float32)
for name, pts in ROADS.items():
    p = spline(pts); z = at(p, gaussian_filter(F, 5)); k = 14; z = np.convolve(np.pad(z, k, mode="edge"), np.ones(2 * k + 1) / (2 * k + 1), "valid"); d, i = near(p, FULL, 40); m = (1 - smooth(d, 3.5, 22)) * ~wet; F = np.where(d < 40, F * (1 - m) + z[i] * m, F); road = np.minimum(road, np.where(d < 40, d, 1e9))
    info["roads"][name] = cm(p[::8], z[::8])

# ---- which ground goes where
gy, gx = np.gradient(gaussian_filter(F, 1), 2.0); slope = np.degrees(np.arctan(np.hypot(gx, gy))); n1, n2 = noise(FULL, 40, 4, seed=9), noise(FULL, 160, 3, seed=10); T = lambda x, y, r: np.exp(-(((X - P(x, y)[0]) / (r * 1.0)) ** 2 + ((Y - P(x, y)[1]) / r) ** 2))
forest = smooth(np.maximum.reduce([T(1330, 850, 1500), T(1000, 980, 900), T(1480, 700, 900), T(900, 770, 420), T(1000, 90, 800) * .9, T(120, 720, 700) * .9, T(1000, 280, 260) * .85, .30 + 0 * X]) + n1 * .30, .42, .62)
forest = forest * (1 - smooth(F + n1 * 40, 270, 340)) * (S > 30)
W = {}; free = np.ones_like(F)
def lay(name, m):
    global free
    m = np.clip(m, 0, 1) * free; W[name] = m; free = free - m
lay("Road", (1 - smooth(road + n2 * 1.6, 2.6, 5.0)) * (F > .5)); lay("Sand", (1 - smooth(F + n2 * 1.2, 2.5, 5.5)) * (S < 260)); lay("RiverBed", 1 - smooth(river + n2 * 2, 1, 6))
lay("Snow", smooth(F + n1 * 70 - np.maximum(0, slope - 34) * 9, 330, 420)); lay("Rock", smooth(slope + n1 * 7, 33, 42)); lay("Farmland", smooth(np.maximum(T(1330, 340, 800), T(1130, 640, 330) * .9) + n1 * .3, .42, .5) * (slope < 11) * (1 - flat * .8) * (river > 25))
lay("ForestFloor", forest * (1 - flat)); lay("DryGrass", smooth(n1 + .35 * n2 + smooth(F, 60, 240) * .9, .05, .45)); lay("Grass", free.copy())
Image.fromarray(np.clip(np.round(F * 100 / 400 * 128 + 32768), 0, 65535).astype(np.uint16)).save(f"{OUT}/height.png")
for k, m in W.items(): Image.fromarray((m * 255).round().astype(np.uint8)).save(f"{OUT}/mask_{k}.png")
Image.fromarray((forest * (1 - flat) * (slope < 34) * (road > 7) * (river > 4) * (F > 6) * 255).astype(np.uint8)).save(f"{OUT}/trees.png"); json.dump(info, open(f"{OUT}/world.json", "w"))
np.savez_compressed(f"{OUT}/preview.npz", h=F[::4, ::4].astype(np.float32), forest=(forest * (1 - flat))[::4, ::4].astype(np.float32), **{k: m[::4, ::4].astype(np.float32) for k, m in W.items()})
print("height", F.min().round(1), F.max().round(1), "slope mean", slope.mean().round(1), {k: round(float(m.mean()) * 100, 1) for k, m in W.items()})
