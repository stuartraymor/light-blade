"""Grow the Whisperfang deep-forest kit from the reduced Whisperfang trees.

Pure Python, no packages. Reads ../ArtExpansion/Forest/Distance (never writes
there) and writes DeepForest.glb beside this file. Metres, right-handed, Y up.
Each tree keeps its trunk, limbs and crown, and gains a buttressed, twisted
foot with surface roots. Oaks get a matching <name>_Moss mesh that shares the
tree's pivot, so one transform places both.
"""
import json, math, random, struct
from math import cos, exp, pi, sin, tau
from pathlib import Path

HERE = Path(__file__).resolve().parent
FAR = HERE.parent / "ArtExpansion" / "Forest" / "Distance"
FORMAT = {5120: "b", 5121: "B", 5122: "h", 5123: "H", 5125: "I", 5126: "f"}
WIDTH = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}


def read(path):
    raw = path.read_bytes()
    size = struct.unpack("<I", raw[12:16])[0]
    doc = json.loads(raw[20:20 + size])
    blob = raw[28 + size:]

    def values(index):
        a = doc["accessors"][index]
        view = doc["bufferViews"][a["bufferView"]]
        n, kind = WIDTH[a["type"]], a["componentType"]
        item = struct.calcsize(FORMAT[kind]) * n
        stride = view.get("byteStride", item)
        at = view.get("byteOffset", 0) + a.get("byteOffset", 0)
        rows = [struct.unpack_from(f"<{n}{FORMAT[kind]}", blob, at + i * stride) for i in range(a["count"])]
        if kind in (5121, 5123) and a.get("normalized"):
            top = 255. if kind == 5121 else 65535.
            rows = [tuple(v / top for v in r) for r in rows]
        return rows

    out = {}
    for mesh in doc["meshes"]:
        parts = {}
        for p in mesh["primitives"]:
            t = p["attributes"]
            colour = [c if len(c) == 4 else (*c, 1.) for c in values(t["COLOR_0"])]
            parts[doc["materials"][p["material"]]["name"]] = Part(
                values(t["POSITION"]), values(t["NORMAL"]), values(t["TEXCOORD_0"]), colour,
                [r[0] for r in values(p["indices"])])
        out[mesh["name"]] = parts
    return out


class Part:
    def __init__(self, p=(), n=(), uv=(), c=(), i=()):
        self.p, self.n, self.uv, self.c, self.i = map(list, (p, n, uv, c, i))

    def grid(self, rows, colours, uvs, closed):
        """Add a quad grid with smooth, outward normals."""
        start, h, w = len(self.p), len(rows), len(rows[0])
        for y in range(h):
            for x in range(w):
                left = rows[y][(x - 1) % (w - 1) if closed else max(0, x - 1)]
                right = rows[y][(x + 1) % (w - 1) if closed else min(w - 1, x + 1)]
                down, up = rows[max(0, y - 1)][x], rows[min(h - 1, y + 1)][x]
                self.p.append(rows[y][x])
                self.n.append(unit(cross(sub(up, down), sub(right, left))))
                self.c.append(colours[y][x])
                self.uv.append(uvs[y][x])
        for y in range(h - 1):
            for x in range(w - 1):
                a = start + y * w + x
                self.i += [a, a + w, a + 1, a + 1, a + w, a + w + 1]


def sub(a, b): return tuple(x - y for x, y in zip(a, b))
def add(a, b, s=1.): return tuple(x + y * s for x, y in zip(a, b))
def cross(a, b): return (a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0])
def unit(a):
    d = math.sqrt(sum(x * x for x in a))
    return tuple(x / d for x in a) if d > 1e-9 else (0., 1., 0.)


def bole(bark, low, high):
    """Centre and radius of the main stem in a height band (median, ignores limbs)."""
    ring = [p for p in bark.p if low <= p[1] <= high and p[0]**2 + p[2]**2 < 16.]
    if len(ring) < 6:
        return None
    cx = sorted(p[0] for p in ring)[len(ring) // 2]
    cz = sorted(p[2] for p in ring)[len(ring) // 2]
    return cx, cz, sorted(math.hypot(p[0] - cx, p[2] - cz) for p in ring)[len(ring) // 2]


def moss(rng, upness, height, reach):
    """Linear tint. Moss lies on upward faces near the ground."""
    green = max(0., min(1., .15 + upness * 1.05 + rng.uniform(-.24, .24))) * exp(-height / reach)
    bark = rng.uniform(.62, .92)
    return tuple(b * bark * (1 - green) + m * green for b, m in zip((.92, .76, .60), (.46, .47, .13))) + (1.,)


def girth(bark, height, centre, radius, around):
    """Radius of the real trunk in each direction at one height, and its centre."""
    cuts = []
    for t in range(0, len(bark.i), 3):
        tri = [bark.p[bark.i[t + k]] for k in range(3)]
        ends = []
        for a, b in ((0, 1), (1, 2), (2, 0)):
            u, v = tri[a], tri[b]
            if (u[1] < height) != (v[1] < height):
                f = (height - u[1]) / (v[1] - u[1])
                ends.append((u[0] + (v[0] - u[0]) * f, u[2] + (v[2] - u[2]) * f))
        if len(ends) == 2 and all(math.dist(e, centre) < radius * 1.65 for e in ends):
            cuts.append(ends)
    if len(cuts) < 6:
        return centre, None
    xs, zs = [e[0] for c in cuts for e in c], [e[1] for c in cuts for e in c]
    middle = ((min(xs) + max(xs)) / 2, (min(zs) + max(zs)) / 2)
    reach = []
    for x in range(around):
        a = x / around * tau
        dx, dz, best = cos(a), sin(a), 0.
        for (ux, uz), (vx, vz) in cuts:
            ex, ez, ox, oz = vx - ux, vz - uz, ux - middle[0], uz - middle[1]
            det = dz * ex - dx * ez
            if abs(det) < 1e-9:
                continue
            d, f = (oz * ex - ox * ez) / det, (dx * oz - dz * ox) / det
            if d > 0. and -.02 <= f <= 1.02:
                best = max(best, d)
        reach.append(best or radius)
    soft = [sum(reach[(x + k) % around] * w for k, w in ((-2, .1), (-1, .22), (0, .36), (1, .22), (2, .1))) for x in range(around)]
    return middle, soft


def repaint(bark, rng):
    """Bring the delivered white bark and vivid root moss into one palette."""
    for k, c in enumerate(bark.c):
        green = max(0., min(1., (c[1] - c[0]) / .42))
        wood = (.92, .76, .60)
        value = rng.uniform(.66, .86)
        bark.c[k] = tuple(value * (w * (1 - green) + m * green) for w, m in zip(wood, (.56, .55, .17))) + (1.,)


def foot(bark, rng, radius, centre, lobes, spread, height):
    """Fluted buttresses that wrap the old trunk, and roots that leave them."""
    ridge = [(k * tau / lobes + rng.uniform(-.27, .27), rng.uniform(.55, 1.25), rng.uniform(.22, .38)) for k in range(lobes)]
    turn = rng.choice((-1, 1)) * rng.uniform(.06, .12)
    around, tall = 40, 13
    rows, tint, uvs = [], [], []
    trunk, spot = [], centre
    for y in range(tall + 1):
        h = max(1.1, -1.1 + (height + 1.1) * (y / tall)**1.55)
        spot, reach = girth(bark, h, spot, radius, around)
        trunk.append((spot, reach or (trunk[-1][1] if trunk else [radius] * around)))
    for y in range(tall + 1):
        f = y / tall
        h = -1.1 + (height + 1.1) * f**1.55
        s = max(h, 0.) / height
        flare = spread * exp(-s * 5.2) + .16 * (1 - s)
        # Close the collar just inside the original stem.
        body = 1.09 - .22 * max(0., (s - .66) / .34)
        hub, reach = trunk[y]
        row, shade, tex = [], [], []
        for x in range(around + 1):
            a = tau * (x % around) / around
            crest = 0.
            for at, size, width in ridge:
                d = (a - at - turn * h + pi) % tau - pi
                crest = max(crest, size * exp(-(d / width)**2))
            knot = .045 * sin(a * 5 + h * 1.9) + .035 * sin(a * 11 - h * 2.7)
            r = reach[x % around] * body * (1 + flare * crest + knot * (1 - s))
            row.append((hub[0] + r * cos(a), h, hub[1] + r * sin(a)))
            hollow = .52 + .48 * min(1., crest + s * 1.1)
            m = moss(rng, .30 * crest + .35 * exp(-max(h, 0.)), max(h, 0.), 3.6)
            shade.append(tuple(v * hollow for v in m[:3]) + (1.,))
            tex.append((x / around * round(radius * 4.2), h * .42))
        rows.append(row); tint.append(shade); uvs.append(tex)
    bark.grid(rows, tint, uvs, True)
    for at, size, _ in ridge:
        if size < .72:
            continue
        # Snaking surface roots, half buried.
        a = at + rng.uniform(-.1, .1)
        start = radius * (1 + spread * size * .72)
        length = radius * rng.uniform(1.9, 3.7) * size
        rows, tint, uvs = [], [], []
        bend, phase = rng.uniform(.15, .42), rng.uniform(0, 6)
        for y in range(13):
            f = y / 12
            r = start + length * f
            b = a + bend * sin(f * 4.6 + phase) * f
            thick = radius * .34 * size * (1 - .88 * f)
            here = (centre[0] + r * cos(b), .05 + thick * .32 - .30 * f**2 + .10 * thick * sin(f * 9. + phase), centre[1] + r * sin(b))
            side = (-sin(b), 0., cos(b))
            row, shade, tex = [], [], []
            for x in range(7):
                q = tau * (x % 6) / 6
                row.append(add(add(here, side, thick * cos(q)), (0, 1, 0), thick * .86 * sin(q)))
                shade.append(moss(rng, max(0., sin(q)) * .8, 0., 3.))
                tex.append((x / 3., f * length * .5))
            rows.append(row); tint.append(shade); uvs.append(tex)
        bark.grid(rows, tint, uvs, True)


def drape(bark, rng, count, low, high):
    """Hanging moss, rooted on the real undersides of the limbs."""
    spots = []
    for t in range(0, len(bark.i), 3):
        a, b, c = (bark.p[bark.i[t + k]] for k in range(3))
        n = unit(tuple(sum(bark.n[bark.i[t + k]][j] for k in range(3)) for j in range(3)))
        m = tuple(sum(v) / 3 for v in zip(a, b, c))
        if n[1] < -.42 and low < m[1] < high and math.hypot(m[0], m[2]) > 2.1:
            spots.append(m)
    rng.shuffle(spots)
    veil, used = Part(), []
    for m in spots:
        if len(used) >= count:
            break
        if any(math.dist(m, o) < .75 for o in used):
            continue
        used.append(m)
        for _ in range(rng.randint(5, 8)):
            length = rng.uniform(.5, 1.0) * rng.uniform(1.0, 3.3)
            a = rng.uniform(0, tau)
            side = (cos(a), 0., sin(a))
            top = add(m, (rng.uniform(-.34, .34), .10, rng.uniform(-.34, .34)))
            wide, sway = rng.uniform(.045, .11), rng.uniform(-.13, .13)
            value = rng.uniform(.55, 1.1)
            start = len(veil.p)
            for k, w in enumerate((.6, 1., .72, .08)):
                f = k / 3
                mid = add(add(top, (0, -length * f, 0)), side, sway * sin(f * 5.))
                for s in (-1, 1):
                    veil.p.append(add(mid, side, s * wide * w * rng.uniform(.7, 1.2)))
                    veil.n.append(unit((-side[2], .55, side[0])))
                    veil.c.append((.17 * value, .215 * value, .085 * value, f))
                    veil.uv.append(((s + 1) / 2, f))
            for k in range(3):
                j = start + 2 * k
                veil.i += [j, j + 2, j + 1, j + 1, j + 2, j + 3]
    return veil


def shelves(rng):
    """Bracket fungus in a short climbing cluster. Faces local +X."""
    part = Part()
    for k in range(9):
        h, a = .25 + k * .21 + rng.uniform(-.06, .06), rng.uniform(-.75, .75)
        r = rng.uniform(.09, .21) * (1.15 - k * .06)
        base = (.02 - .12 * abs(a), h, a * .55)
        start = len(part.p)
        part.p += [base, add(base, (0, -.035, 0))]
        part.n += [(0, 1, 0), (0, -1, 0)]
        part.c += [(.10, .20, .24, .15), (.20, .52, .62, .75)]
        part.uv += [(0, 0)] * 2
        for j in range(8):
            q = a * .5 - pi / 2 + pi * j / 7
            rim = add(base, (r * cos(q), -.012 + .03 * cos(q * 3), r * sin(q)))
            part.p += [rim, add(rim, (0, -.018, 0))]
            part.n += [unit((cos(q) * .3, 1, sin(q) * .3)), unit((cos(q) * .5, -1, sin(q) * .5))]
            part.c += [(.30, .62, .70, .55), (.26, .72, .86, 1.)]
            part.uv += [(1, 0)] * 2
        for j in range(7):
            t = start + 2 + 2 * j
            part.i += [start, t + 2, t, start + 1, t + 1, t + 3, t, t + 2, t + 1, t + 1, t + 2, t + 3]
    return part


def write(path, meshes):
    doc = dict(asset=dict(version="2.0", generator="grow.py"), scene=0, scenes=[dict(nodes=[])], nodes=[],
               meshes=[], materials=[], accessors=[], bufferViews=[])
    blob, names = bytearray(), []

    def put(rows, kind, fmt, n, target, bounds=False):
        flat = [v for r in rows for v in r] if n > 1 else rows
        data = struct.pack(f"<{len(flat)}{fmt}", *flat)
        doc["bufferViews"].append(dict(buffer=0, byteOffset=len(blob), byteLength=len(data), target=target))
        blob.extend(data); blob.extend(b"\0" * (-len(blob) % 4))
        a = dict(bufferView=len(doc["bufferViews"]) - 1, componentType=5126 if fmt == "f" else 5125, count=len(rows), type=kind)
        if bounds:
            a.update(min=[min(c) for c in zip(*rows)], max=[max(c) for c in zip(*rows)])
        doc["accessors"].append(a)
        return len(doc["accessors"]) - 1

    for name, parts in meshes.items():
        prims = []
        for slot, p in parts.items():
            if slot not in names:
                names.append(slot)
                doc["materials"].append(dict(name=slot, doubleSided=slot not in ("DW_Bark", "DW_Pine")))
            assert len(p.p) == len(p.n) == len(p.uv) == len(p.c) and max(p.i) < len(p.p), name
            prims.append(dict(attributes=dict(
                POSITION=put(p.p, "VEC3", "f", 3, 34962, True), NORMAL=put(p.n, "VEC3", "f", 3, 34962),
                TEXCOORD_0=put(p.uv, "VEC2", "f", 2, 34962), COLOR_0=put(p.c, "VEC4", "f", 4, 34962)),
                indices=put(p.i, "SCALAR", "I", 1, 34963), material=names.index(slot)))
        doc["meshes"].append(dict(name=name, primitives=prims))
        doc["nodes"].append(dict(name=name, mesh=len(doc["meshes"]) - 1))
        doc["scenes"][0]["nodes"].append(len(doc["nodes"]) - 1)
        print(f"{name:18}", {k: len(v.i) // 3 for k, v in parts.items()},
              "top %.2f" % max(q[1] for p in parts.values() for q in p.p))
    doc["buffers"] = [dict(byteLength=len(blob))]
    text = json.dumps(doc, separators=(",", ":")).encode()
    text += b" " * (-len(text) % 4)
    path.write_bytes(struct.pack("<4sII", b"glTF", 2, 28 + len(text) + len(blob)) +
                     struct.pack("<I4s", len(text), b"JSON") + text + struct.pack("<I4s", len(blob), b"BIN\0") + blob)


SLOTS = dict(WF_Heartwood="DW_Bark", WF_Resin="DW_Pine", WF_Sessile="DW_Leaf", WF_Needles="DW_Needle",
             WF_Snag="DW_Bark", WF_Blade="DW_Blade", WF_Ochre="DW_Blade")
# name: (buttress lobes, flare, collar height m, hanging moss clusters)
TREES = dict(CrownOak=(8, 1.55, 7.5, 46), ArchOak=(7, 1.35, 5.6, 38), HollowRoad=(7, 1.45, 5.2, 34),
             WidowOak=(6, 1.25, 4.6, 34), NeedleSpire=(7, .95, 5.4, 0), BlackFir=(6, .85, 4.6, 0),
             WindPine=(6, .90, 4.6, 0), Copse=(5, .80, 2.4, 0), YoungFir=(0, 0, 0, 0))
PLANTS = ("HazelBrake", "TrailingIvy", "Bracken15", "Bracken9", "NurseLog", "SplitStump", "ShedBough", "CopperLitter")

if __name__ == "__main__":
    trees, plants, kit = read(FAR / "Whisperfang.glb"), read(FAR / "Understory.glb"), {}
    for order, (name, (lobes, spread, collar, veils)) in enumerate(TREES.items()):
        rng = random.Random(9100 + order)
        parts = {SLOTS[k]: v for k, v in trees[name].items()}
        bark = parts.get("DW_Bark") or parts["DW_Pine"]
        if veils:
            kit[name + "_Moss"] = {"DW_Moss": drape(bark, rng, veils, 4.2, 19.)}
        repaint(bark, rng)
        if lobes:
            found = bole(bark, .9, 2.6) or bole(bark, .3, 4.)
            print(f"  {name} stem centre {found[0]:.2f} {found[1]:.2f} radius {found[2]:.2f}")
            foot(bark, rng, found[2], found[:2], lobes, spread, collar)
        kit[name] = parts
    for name in PLANTS:
        parts = {}
        for slot, part in plants[name].items():
            parts[SLOTS[slot]] = part
            if SLOTS[slot] == "DW_Bark":
                repaint(part, random.Random(name))
        kit[name] = parts
    kit["Shelves"] = {"DW_Glow": shelves(random.Random(77))}
    write(HERE / "DeepForest.glb", kit)
