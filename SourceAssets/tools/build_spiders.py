"""Spiders, centipede and egg grub after 'Spiders and Centipedes'. Usage: build_spiders.py <out> [quick]"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from monsterkit import *
OUT = sys.argv[1]; QUICK = len(sys.argv) > 2; os.makedirs(OUT, exist_ok=True); reset(); M = monster_materials(); ALL = []
def spider(name, seed, col, col2, thick=1., spikes=1., fat=1., spots=False, boss=False, moss=0., eye=(1, .52, .05), high=1., venom=None):
    B = Beast(name, seed); r = B.rng; col, col2 = A(col) * .72, A(col2) * .62; joint = A([.050, .018, .014]); B.bone("root", (0, 0, 0), (0, 0, .2)); B.bone("body", (0, .1, .55 * high), (0, -.4, .55 * high), "root"); B.bone("abdomen", (0, .1, .6 * high), (0, .8, .75 * high), "body"); h = .56 * high; green = A([.09, .13, .025])
    def paint(d, c):
        if spots: v = d * 1.0; q = ease(n3(v + seed, 3.1, 3), .55, .75)[:, None] * (d[:, 2:] > -.3); c = c * (1 - q) + A([.035, .025, .02]) * q
        if moss: q = np.clip(d[:, 2:] * .7 + .5 * n3(d + seed, 5)[:, None], 0, 1) * moss; c = c * (1 - q) + green * q
        return c
    ab = A([0, .50 * fat ** .5 + .02, h + .16 * fat]); ar = A([.34, .43, .33]) * fat; tilt = .32 if not boss else .15; Mt = A([[1, 0, 0], [0, math.cos(tilt), -math.sin(tilt)], [0, math.sin(tilt), math.cos(tilt)]])
    B.ball("chitin" if boss else "hide", "abdomen", ab, ar, col, 48, 30, .018 * fat, 7, Mt, paint=paint); B.ball("chitin", "body", (0, .02, h), (.13, .14, .12), joint * .9, 20, 12)
    cr = A([.205, .27, .15]) * (1.18 if boss else 1); cc = A([0, -.20, h + .01]); B.ball("chitin", "body", cc, cr, col2, 40, 22, .014, 8, power=.92, paint=paint)
    nose = cc + [0, -cr[1] * .72, cr[2] * .10]                              # head block, eyes, fangs
    B.ball("chitin", "body", nose, A([.125, .13, .105]) * (1.12 if boss else 1), col2 * 1.05, 26, 16, .008, 12)
    for s in (-1, 1):
        for x, z, q in ((.032, .062, .021), (.082, .050, .017), (.050, .018, .016), (.098, .010, .013)): x *= s; p = nose + [x, -.125 * math.sqrt(max(.05, 1 - (x / .14) ** 2 - (z / .13) ** 2)) - .004, z]; B.ball("eye", "body", p, q, A(eye), 12, 8, grain=0); B.ball("chitin", "body", p + [0, .010, 0], q * 1.35, col2 * .4, 12, 8)
        f = B.bone(f"fang_{'l' if s > 0 else 'r'}", nose + [s * .05, -.05, -.05], nose + [s * .05, -.14, -.25], "body"); B.tube("chitin", f, [nose + [s * .050, -.06, -.02], nose + [s * .060, -.135, -.075], nose + [s * .055, -.14, -.16]], [.044, .054, .036], col2 * .9, 12, 9); B.spike("chitin", f, nose + [s * .055, -.14, -.15], (s * -.05, -.10, -1), .17, .026, A([.03, .012, .01]), A([.02, .01, .01]), (-s * .12, .35, 0))
        if venom is not None: [B.tube("egg", f, [nose + [s * .05 + q, -.11, -.29], nose + [s * .05 + q, -.11, -.29 - l]], [.004, .0025, .006], venom, 5, 4, grain=0) for q, l in ((0, .22), (.012 * s, .10))]
        pb = B.bone(f"palp_{'l' if s > 0 else 'r'}", nose + [s * .10, 0, -.04], nose + [s * .16, -.24, -.2], "body"); q = [nose + [s * .10, .0, -.04], nose + [s * .19, -.13, .05], nose + [s * .18, -.25, -.08], nose + [s * .13, -.27, -.23]]; B.tube("chitin", pb, q, A([.030, .034, .026, .020, .006]) * thick, col, 10, 16, tipcol=col * .5)
    for s in (-1, 1):                                                       # eight legs in four parts each
        for i, (az, reach, kn) in enumerate(((52, 1.62, .80), (82, 1.45, .95), (112, 1.40, .95), (148, 1.55, 1.0)) if boss else ((34, 1.25, 1.0), (68, 1.15, .93), (112, 1.10, .92), (150, 1.28, 1.0))):
            a = math.radians(az); d = A([s * math.sin(a), -math.cos(a), 0]); sw = A([-d[1], d[0], 0]) * r.normal(0, .05); side = "l" if s > 0 else "r"; b0 = cc * [0, 1, 1] + d * [.17, .22, 0] * (1.1 if boss else 1) + [0, 0, -.045]; J = [b0, b0 + d * .13 + [0, 0, -.01], d * reach * .50 + [0, -.10, h * 1.00 + .42 * kn * high], d * reach * .86 + sw + [0, -.10, h * .62], d * reach * 1.04 + sw + [0, -.10, 0]]; J = [A(q, float) for q in J]; nm = ["coxa", "femur", "tibia", "tarsus"]; par = "body"; R = A([.056, .058, .044, .030]) * thick
            for k in range(4):
                b = B.bone(f"{nm[k]}{i}_{side}", J[k], J[k + 1], par); par = b; u = unit(J[k + 1] - J[k]); L = np.linalg.norm(J[k + 1] - J[k]); prof = [(.7, .95, 1.1, 1), (.62, 1.05, 1.0, .82, 1.02), (.72, 1.12, .98, .80, .92), (.80, 1.02, .75, .45, .04)][k]; c0 = col2 * (.95 if k % 2 else 1.1); up = unit(np.cross(np.cross(u, [0, 0, 1]) + 1e-4, u)); bow = up * L * (.05, .10, .09, -.05)[k]
                B.tube("chitin", b, [J[k] + u * L * .02, (J[k] + J[k + 1]) / 2 + bow, J[k + 1] - u * L * .015], np.outer(prof, [1, 1.18]) * R[k] * (.74 if boss else 1), c0, 12, 14, up, .004 * thick, 14, lambda q, t: 1 + .10 * np.cos(q * 4), tipcol=c0 * (.25 if k == 3 else .8))
                if k < 3: B.ball("wet", b, J[k + 1], R[k] * .78, joint, 12, 8)
                for j in range(int((0, 7, 7, 4)[k] * spikes)): t = r.uniform(.12, .9); w = unit(up * r.uniform(.2, 1) + np.cross(u, up) * r.normal(0, .8)); B.spike("chitin", b, J[k] + u * L * t + bow * 4 * t * (1 - t) + w * R[k] * .85, w * .8 + u * .55, r.uniform(.045, .085) * thick ** .7, .009 * thick, c0 * .8, c0 * 1.5, k=5, n=4)
                if k in (1, 2): B.spike("chitin", b, J[k + 1] - u * L * .06 + up * R[k] * .7, up * .9 + u * .8, (.20 if boss else .085) * thick ** .5, R[k] * (.62 if boss else .4), c0, c0 * 1.8)
    def on(th, ph, o=1.): d = A([math.sin(th) * math.sin(ph), math.cos(th), math.sin(th) * math.cos(ph)]); return ab + Mt @ (d * ar * o), unit(Mt @ (d / ar))
    for i in range(int((46 if not boss else 0) * spikes)): p, n = on(r.uniform(.25, 2.7), r.uniform(-1.5, 1.5)); B.spike("chitin", "abdomen", p, n + [0, .4, 0], r.uniform(.05, .11) * (1.5 if spots else 1), .017, col * 1.1, col * 2.0, k=6, n=5)
    if not boss:
        for i in range(520): p, n = on(math.acos(r.uniform(-.95, .95)), r.uniform(-2.2, 2.2), .99); B.spike("hair", "abdomen", p, n + r.normal(0, .3, 3) + [0, .5, -.1], r.uniform(.03, .07), .0022, col * r.uniform(.6, 1.6), k=3, n=3)
        for i in range(12): a = r.uniform(-1.2, 1.2); t = r.uniform(-.6, .7); p = cc + cr * A([math.sin(a) * math.sqrt(1 - t * t), t, math.cos(a) * math.sqrt(1 - t * t)]); B.spike("chitin", "body", p, p - cc + [0, .1, .03], .06, .014, col2, col2 * 1.9, k=6, n=4)
    else:                                                                  # overlapping horned plates, great horns, egg sacs
        for row in range(12):
            th = .32 + row * .225
            for j in range(9 - (row in (0, 11)) * 3): m = 9 - (row in (0, 11)) * 3; ph = (j - (m - 1) / 2) * .31 + (row % 2) * .12; p, n = on(th, ph, 1.0); bk = unit(Mt @ A([0, -.2, .15]) - n * 0 + n * .55); f = unit(np.cross(n, [1, 0, 0])); B.spike("chitin", "abdomen", p - n * .02, n * .62 + A([0, -.55, .25]) * (1 if th < 1.5 else -.6), r.uniform(.14, .22), .098, col * r.uniform(.75, 1.15), col * 2.1, n * .25, 9, 7, .55, n)
        for s in (-1, 1):
            for th, ph, l, w in ((.95, .62, .62, .10), (1.9, .72, .78, .125), (2.0, .62, .34, .060), (.55, 1.05, .28, .05), (1.7, .28, .26, .05)): p, n = on(th, s * ph); B.spike("chitin", "abdomen", p, n + [s * .10, -.1, .5], l, w, A([.11, .075, .055]), A([.035, .025, .022]), (-s * .30, -.18, .10), 11, 14)
            for i in range(17): p, n = on(r.uniform(.9, 2.1), s * r.uniform(1.25, 1.95), .97); q = r.uniform(.035, .068); B.ball("egg", "abdomen", p, q, A([.30, .36, .17]), 14, 10, grain=.2); B.ball("wet", "abdomen", p - n * q * .55, q * 1.25, joint * 1.2, 12, 8)
        for row in range(5):
            for j in range(-3, 4): t = -.72 + row * .30; a = j * .36 + (row % 2) * .1; p = cc + cr * A([math.sin(a) * math.sqrt(1 - t * t), t, math.cos(a) * math.sqrt(1 - t * t)]); n = unit((p - cc) / cr ** 2); B.spike("chitin", "body", p - n * .012, n * .8 + [0, .55, .0], r.uniform(.07, .115), .048, col2 * r.uniform(.8, 1.15), col2 * 2.2, k=8, n=6, flat=.6, up=n)
        for i in range(26): p, n = on(r.uniform(1.2, 2.8), r.uniform(-3, 3)); n[2] < .1 and B.tube("wet", "abdomen", [p, p + [r.normal(0, .02), 0, -r.uniform(.05, .2)]], [.012, .008, .003], joint, 5, 5)
    B.finish(M); ALL.append(B); return B
def centipede(name="centipede", segs=19):
    B = Beast(name, 21); r = B.rng; L = 3.4; blk, red = A([.050, .045, .046]), A([.17, .055, .040]); t = np.linspace(0, 1, segs + 1); path = curve([(0, -1.7, .78), (0, -1.35, .80), (0, -.9, .62), (0, -.3, .36), (0, .5, .33), (0, 1.7, .30)], segs + 1); T, U, S = frames(path); par = B.bone("root", (0, 0, 0), (0, 0, .2)); lime = A([.25, .95, .05]); names = []
    for i in range(segs): par = B.bone(f"seg_{i:02d}", path[i], path[i + 1], par); names.append(par)
    w = lambda q: .165 * np.interp(q, [0, .08, .3, .75, 1], [.92, 1.12, 1.08, .85, .35])
    for i in range(segs):
        p, q = path[i], path[i + 1]; b = names[i]; u, s_, z = T[i], S[i], U[i]; W = w(t[i]); l = np.linalg.norm(q - p); B.tube("wet", b, [p - u * l * .2, q + u * l * .25], np.outer([.8, 1, 1, .85], [W * .86, W * .66]), red * r.uniform(.8, 1.1), 16, 8, z, .004, 16)
        k, n = 19, 8; V, F = [], []                                        # back plate: an arched shell that flares and lifts at its rear edge
        for a in range(n):
            y = a / (n - 1); fl = 1 + .16 * y ** 2
            for j in range(k): an = (j / (k - 1) * 2 - 1); th = an * 1.75; edge = .34 * abs(an) ** 3 * y; V.append(p + u * l * (-.25 + 1.62 * y + edge) + s_ * math.sin(th) * W * 1.12 * fl + z * (math.cos(th) * W * .86 * fl + .015 + .018 * math.exp(-(an / .10) ** 2) + .012 * math.exp(-((abs(an) - .45) / .08) ** 2)))
        n0 = len(V); V += [v_ - z * .012 - (v_ - p) * .03 for v_ in V[:n0]]; F = [[a * k + j, a * k + j + 1, (a + 1) * k + j + 1, (a + 1) * k + j] for a in range(n - 1) for j in range(k - 1)]; F += [[x + n0 for x in f[::-1]] for f in F] + [[(n - 1) * k + j, (n - 1) * k + j + 1, n0 + (n - 1) * k + j + 1, n0 + (n - 1) * k + j] for j in range(k - 1)]; yy = np.tile(np.repeat(np.linspace(0, 1, n), k), 2); V = A(V); V = V + z * (.004 * n3(V, 16))[:, None]; B.add("chitin", b, V, F, blk * (1 + .5 * yy[:, None]) + red * .30 * (yy[:, None] > .93), .5, 14)
        for s in (-1, 1): B.spike("chitin", b, p + u * l * 1.15 + s_ * s * W * 1.10 + z * W * .12, u * .9 + s_ * s * .7 + z * .1, .13 * W / .165, .030, blk * 1.2, red * 1.3, z * .3)
        B.spike("chitin", b, p + u * l * 1.05 + z * W * .98, u * .8 + z * .8, .085, .022, blk * 1.3, blk * 3)
        if i > 0 and i < segs - 1:
            for s in (-1, 1):
                sd = "l" if s > 0 else "r"; b0 = p + u * l * .5 + s_ * s * W * .72 - z * W * .3; f = A([b0[0] + s * .50 * (W / .165) ** .6, b0[1] + .10 * math.sin(i * 1.1 + s), 0 if b0[2] < .62 else .16]); kn = (b0 + f) / 2 + [s * .07, 0, .5 * f[2] + .10 + .08 * (b0[2] > .5)]; an_ = kn * .35 + f * .65 + [s * .07, 0, .035]; pr = b
                for m_, (x, y, r0, r1) in enumerate(((b0, kn, .030, .034), (kn, an_, .030, .022), (an_, f, .021, .003))): bn = B.bone(f"leg{i:02d}_{m_}_{sd}", x, y, pr); pr = bn; B.tube("chitin", bn, [x, (x + y) / 2 + [0, 0, .015], y], [r0 * .8, r0 * 1.1, r1 * 1.1, r1], (red * .9 if m_ == 0 else blk * 1.4), 9, 9, tipcol=red * .4 if m_ == 2 else blk * 1.6); m_ < 2 and B.ball("wet", bn, y, r1 * .95, red, 9, 6)
    hd, f_ = path[0], -T[0]; b = B.bone("head", hd, hd + f_ * .35, "root"); B.ball("chitin", b, hd + f_ * .10 + [0, 0, .015], (.185, .21, .105), blk * 1.15, 30, 18, .008, 12, power=.9); B.ball("wet", b, hd + f_ * .12 - [0, 0, .06], (.13, .17, .06), red, 20, 10)
    for s in (-1, 1):
        for x, y, z, q in ((.115, .19, .055, .021), (.135, .12, .062, .018), (.075, .245, .040, .017)): B.ball("glow", b, hd + f_ * y + [s * x, 0, z], q, lime * .8, 10, 8, grain=0)
        bn = B.bone(f"antenna_{'l' if s > 0 else 'r'}", hd + f_ * .26, hd + f_ * .8 + [s * .5, 0, .2], b); B.tube("chitin", bn, [hd + f_ * .26 + [s * .06, 0, .03], hd + f_ * .52 + [s * .25, 0, .22], hd + f_ * .60 + [s * .62, 0, .26], hd + f_ * .40 + [s * .95, 0, .08]], [.017, .014, .011, .003], red, 8, 46, shape=lambda q, t: 1 + .20 * np.sin(t * 110))
        c0 = hd + f_ * .10 + [s * .15, 0, -.06]; bn = B.bone(f"pincer_{'l' if s > 0 else 'r'}", c0, hd + f_ * .62 + [s * .05, 0, -.25], b); B.tube("chitin", bn, [c0, hd + f_ * .24 + [s * .33, 0, -.12], hd + f_ * .50 + [s * .36, 0, -.24]], [.050, .066, .055], red * .8, 12, 12, tipcol=blk * 1.3); cl = curve([hd + f_ * .48 + [s * .37, 0, -.23], hd + f_ * .74 + [s * .30, 0, -.33], hd + f_ * .84 + [s * .06, 0, -.42]], 18); B.tube("chitin", bn, cl, [[.058, .038], [.054, .034], [.034, .022], [.003, .003]], blk * 1.4, 12, 18, tipcol=A([.10, .03, .02])); [B.spike("chitin", bn, cl[j] - [s * .035, 0, 0], (-s, .2, 0), .045, .012, A([.10, .16, .04]), lime * .6, k=5, n=4) for j in range(2, 15, 2)]; B.tube("glow", bn, cl[3:] - A([s * .030, 0, -.004]), [.006, .005, .002], lime * .25, 5, 14, grain=0)
        B.spike("chitin", b, hd + f_ * .30 + [s * .035, 0, -.07], f_ + [-s * .1, 0, -.9], .15, .020, red * .7, lime * .5, (-s * .2, 0, 0)); e = path[-1]; B.spike("chitin", names[-1], e + [s * .03, -.03, 0], (s * .45, 1, .45), .42, .022, red, blk, (s * .1, 0, .25), 7, 12)
    B.finish(M); ALL.append(B); return B
def grub():
    B = Beast("egg_grub", 31); r = B.rng; B.bone("root", (0, 0, 0), (0, 0, .1)); par = "root"; c = A([.14, .10, .062]); n = 9
    for i in range(n):
        t = i / (n - 1); y = -.42 + t * .84; W = .19 * math.sin(math.pi * (.20 + .66 * t)) ** .7; z = W * .92; par = B.bone(f"seg_{i}", (0, y, z), (0, y + .1, z), par); B.ball("wet", par, (0, y, z), (W, .072, W * .96), c * r.uniform(.85, 1.15), 28, 14, .005, 14)
        if i > 0: B.ball("chitin", par, (0, y + .01, z + .012), (W * 1.03, .050, W * .99), c * .62, 26, 12, .004, 14)
        if 1 < i < n - 1:
            for q in range(5): a = (q - 2) * .42 + (i % 2) * .2; e = r.uniform(.030, .052); p = A([math.sin(a) * W, y, z + math.cos(a) * W]); B.ball("egg", par, p, e, A([.34, .52, .32]), 14, 10, grain=.15); B.ball("egg", par, p + [0, 0, e * .1], e * .45, A([.75, 1, .7]), 8, 6, grain=0)
        for s in (-1, 1): B.tube("chitin", par, [(s * W * .7, y, z * .5), (s * W * 1.10, y - .02, z * .42), (s * W * 1.12, y - .03, 0)], [.018, .015, .003], c * .7, 7, 9)
    B.ball("chitin", "seg_0", (0, -.50, .10), (.095, .085, .085), A([.11, .055, .035]), 22, 14, .004, 14)
    for s in (-1, 1): B.ball("eye", "seg_0", (s * .055, -.555, .125), .013, A([.02, .015, .01]), 8, 6, grain=0); B.spike("chitin", "seg_0", (s * .03, -.56, .06), (-s * .1, -1, -.6), .07, .014, c * .5, c * .3, (-s * .4, 0, 0)); B.tube("chitin", "seg_0", [(s * .05, -.55, .16), (s * .10, -.62, .22), (s * .16, -.66, .17)], [.007, .005, .002], c, 5, 9)
    B.finish(M); ALL.append(B); return B
S1 = spider("moss_spiderling", 1, (.115, .125, .045), (.12, .115, .05), .85, .9, .95, moss=.7); S2 = spider("bark_spider", 2, (.20, .145, .070), (.19, .135, .070), .95, 1.2, 1.0); S3 = spider("spotted_webspinner", 3, (.50, .43, .30), (.20, .15, .11), 1.05, 1.1, 1.12, spots=True, eye=(.8, .85, .10), venom=A([.45, .95, .08]), high=1.05); Q = spider("gloomweaver_queen", 4, (.125, .088, .068), (.150, .112, .088), 1.75, 1.1, 1.55, boss=True, eye=(.95, .70, .12), high=1.35, venom=A([.4, .7, .1])); C = centipede(); G = grub()
print({b.name: b.tris for b in ALL})
if not QUICK: [b.save(f"{OUT}/{b.name}.glb") for b in ALL]
if os.environ.get("EXPORT"): sys.exit()
if os.environ.get("SHEET"):
    K = Kit(1); K.quad("f", [(-20, -9, 0), (20, -9, 0), (20, 14, 0), (-20, 14, 0)]); K.finish("floor", {"f": plain("floor", (.20, .22, .23), .9)}); S1.place((-4.6, 1.2, 0), 25); S2.place((-4.4, 4.2, 0), 25); S3.place((-1.7, 4.4, 0), 10); Q.place((2.6, 3.6, 0), -14, 1.7); C.place((-1.3, .6, 0), -58); G.place((-3.0, -.2, 0), -60)
    shoot(f"{OUT}/sheet.png", (0, -7.6, 3.1), (-.3, 2.4, .7), 34, (1400, 760), 20, sun=(48, 0, -35), sun_power=3.6, sky=(.5, .6, .65), sky_power=.7, exposure=.4); sys.exit()
logs = [([(-7, 3.2, 1.7), (-4.9, 2.9, 1.75), (-2.8, 2.5, 1.0), (-1.0, 2.0, .15)], [.52, .46, .40, .34]), ([(-6.5, -1.6, .35), (-4.3, -1.5, .22), (-2.0, -1.7, -.05)], [.46, .42, .30]), ([(-1.5, .35, .10), (.6, .2, .16), (2.7, .8, .30)], [.24, .27, .20]), ([(6.4, -2.6, 1.0), (4.6, -2.2, .25), (2.2, -2.9, -.2)], [.40, .34, .20])]
F = forest(5, (.040, .098, .098), 14., logs, pool=(1.6, 0, 1.5), mush=30, near=((-6.6, 4.6, 1.05, 14, .4, 4, 9), (6.9, 5.2, .70, 14, -.3, 4, 8), (1.0, 9.5, .60, 14, .5, 4, 8)))
S1.place((-4.75, -1.55, .60), 38, .62); S2.place((-3.9, 2.75, 1.78), 32, .80, (0, 12)); S3.place((-1.05, 3.0, 1.55), 12, .95, (28, 0)); Q.place((3.05, 3.9, F.gz(3, 3.9) - .05), -20, 1.75); C.place((.15, .5, .28), -62, 1.0); G.place((-2.75, -1.65, .24), -52, .85)
WB = Beast("web", 8); r = WB.rng                                          # sagging web between roots and trees
def strand(a, b, sag=.1, w=.0024): a, b = A(a, float), A(b, float); WB.tube("web", "x", [a, (a + b) / 2 - [0, 0, sag * np.linalg.norm(b - a)], b], [w, w * .7, w], (.40, .45, .44), 4, 10, grain=0)
hub = A([-1.0, 3.7, 1.7]); ends = [hub + A([math.cos(a) * l, r.normal(0, .3), math.sin(a) * l * .85]) for a, l in zip(np.linspace(0, 6.28, 27)[:-1], r.uniform(1.9, 3.3, 26))]
for e in ends: strand(hub, e, .03)
for q in np.linspace(.14, .95, 15):
    for i in range(26): strand(hub + (ends[i] - hub) * q, hub + (ends[(i + 1) % 26] - hub) * q, .10, .0022)
for i in range(70): e = ends[r.integers(26)]; strand(e, hub + (ends[r.integers(26)] - hub) * r.uniform(.4, 1) + r.normal(0, .2, 3), .08, .002)
for i in range(26): strand((3.9 + r.normal(0, .5), 4.6, 4.0 + r.normal(0, .3)), (6.4 + r.normal(0, .1), 5.0, 4.4 + r.uniform(-1.5, 1.4)), .06, .003); strand((2.2 + r.normal(0, .2), 4.3, 4.0 + r.normal(0, .3)), (-.6 + r.normal(0, .3), 5.6, 4.6 + r.uniform(-.4, 1.2)), .07, .003)
ft = A([4.05, 2.35, .9]); [strand(ft + r.normal(0, .05, 3), ft * [1, 1, 0] + [r.normal(0, .55), r.normal(0, .3), .02], .05, .003) for _ in range(44)]
WB.bones = {}; WB.finish(M); mist(*F.fog, 7.5)
for p, w, c, s, at in (((2.5, 7.5, 9), 900, (.55, .95, .90), 4, (2.5, 3, 1)), ((-4.5, -5.5, 5.5), 520, (.95, .92, .80), 3, (-1.5, 1.5, .8)), ((5.5, -4.5, 4.5), 420, (.80, .92, .95), 3, (2.8, 3, 1.5)), ((-1, 6.5, 5), 350, (.45, .9, .85), 3, (-2, 2.5, 1.5))): lamp(p, w, c, s, at)
shoot(f"{OUT}/spiders_and_centipedes.png", (-.25, -7.8, 2.55), (-.05, 2.6, 1.42), 32, (1200, 675) if QUICK else (1600, 900), 24 if QUICK else 60, sun=(35, 0, 160), sun_power=.5, sun_colour=(.6, .95, .9), sky=(.055, .125, .125), sky_power=.9, exposure=.55); glowup(f"{OUT}/spiders_and_centipedes.png")
