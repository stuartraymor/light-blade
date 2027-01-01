"""Write every town piece at three detail levels as GLB without pictures, and the tables the game code reads.
    python export_towns.py models [part/of]      -> ../models/<name>.glb  (name, name_lod1, name_lod2)
    python export_towns.py tables                -> ../code/DBTownPlans.inl
Blender X, Y, Z become Unreal X, -Y, Z."""
import json, math, sys
from pathlib import Path
import towns, plans
OUT = Path(__file__).resolve().parent.parent
USED = sorted({m for p in plans.PLANS.values() for m, *_ in p} | {"town_smoke"})
if sys.argv[1] == "models":
    import bpy
    i, n = map(int, sys.argv[2].split("/")) if len(sys.argv) > 2 else (0, 1); (OUT / "models").mkdir(exist_ok=True)
    for name in USED[i::n]:
        bpy.ops.wm.read_factory_settings(use_empty=True); mats = {}; row = []
        class Slots(dict):
            def __missing__(self, key): self[key] = bpy.data.materials.new(key); return self[key]
        mats = Slots()
        for level in (0, 1, 2):
            ob = towns.build(name, level).finish(name + ("" if level == 0 else f"_lod{level}"), mats); row.append(sum(len(p.vertices) - 2 for p in ob.data.polygons))
        bpy.ops.export_scene.gltf(filepath=str(OUT / "models" / (name + ".glb")), export_format="GLB", export_yup=True, export_materials="EXPORT", export_image_format="NONE", export_animations=False, export_normals=True, export_texcoords=True, export_tangents=False)
        print(name, *row, flush=True)
else:
    f = lambda v: f"{round(float(v), 1):g}"; L = ["// Written by tools/export_towns.py. Do not edit by hand.", "// Boxes: centre and half size in centimetres, turn in degrees. Marks: T a light, F a brazier with its light, B the lighthouse lamp, D where someone stands at a door, S a chimney, L a door lamp that lights the lane where it is dark.", ""]
    L += ["static const FTownBox TownBoxes[] =", "{"]; span, marks = {}, []; n = 0
    for name in USED:
        k = towns.build(name, 2); a = n; q = len(marks)
        for c, h, t in k.solid: L.append("\t{{%s,%s,%s},{%s,%s,%s},%s}," % (*(f(v) for v in (c[0] * 100, -c[1] * 100, c[2] * 100, *(h * 100))), f(-t))); n += 1
        marks += [(kind, p) for kind, p in k.marks if (kind != "door" or p[2] < 1.5 and not any(abs(p[0] - c[0]) < h[0] and abs(p[1] - c[1]) < h[1] for c, h, t in k.solid if h[2] > 1.8)) and kind in ("torch", "fire", "beacon", "door", "smoke", "lamp")]; span[name] = (a, n - a, q, len(marks) - q)
    L += ["};", "", "static const FTownMark TownMarks[] =", "{"] + ["\t{TEXT('%s'),{%s,%s,%s}}," % (kind[0].upper(), f(p[0] * 100), f(-p[1] * 100), f(p[2] * 100)) for kind, p in marks]
    L += ["};", "", "static const FTownPiece TownPieces[] =", "{"] + ['\t{TEXT("%s"),%d,%d,%d,%d},' % (m, *span[m]) for m in USED]
    L += ["};", "", "// Town, piece, metres forward and right of the arrival point, turn, scale.", "static const FTownLot TownLots[] =", "{"]
    for town, lots in plans.PLANS.items():
        for m, x, y, a, s in lots: s = s if isinstance(s, tuple) else (s,) * 3; L.append('\t{TEXT("%s"),%d,%g,%g,%g,{%g,%g,%g}},' % (town, USED.index(m), x, y, a, *s))
    L += ["};", "", "static const FTownPaving TownPavings[] =", "{"] + ['\t{TEXT("%s"),%g,%g,%g,%g},' % (t, *r) for t, v in plans.PAVE.items() for r in v] + ["};", ""]
    (OUT / "code").mkdir(exist_ok=True); (OUT / "code/DBTownPlans.inl").write_text("\n".join(L)); print(len(USED), "pieces", n, "boxes", len(marks), "marks")
