"""Anime-style characters: smooth bodies from distance fields, drawn faces, hair locks, cel shading and ink outlines."""
import math
import numpy as np
import bpy
from scipy.interpolate import CubicSpline, PchipInterpolator
from skimage.measure import marching_cubes
from lbkit import unit

def cone(P, a, b, ra, rb):
    a, b = np.asarray(a, float), np.asarray(b, float); d = b - a; t = np.clip((P - a) @ d / (d @ d), 0, 1); return np.linalg.norm(P - a - t[:, None] * d, axis=1) - (ra + (rb - ra) * t)
def ball(P, c, r):
    q = (P - np.asarray(c, float)) / np.asarray(r, float); k = np.linalg.norm(q, axis=1); return (k - 1) * np.min(r) * .75 + (k - 1) * np.max(r) * .25
def blend(parts, k=.03):
    d = parts[0]
    for e in parts[1:]: h = np.clip(.5 + .5 * (d - e) / k, 0, 1); d = d * (1 - h) + e * h - k * h * (1 - h)
    return d
def surface(field, lo, hi, step=.0075):
    ax = [np.arange(l, h + step, step) for l, h in zip(lo, hi)]; G = np.stack(np.meshgrid(*ax, indexing="ij"), -1); V = np.concatenate([field(c) for c in np.array_split(G.reshape(-1, 3), 12)]).reshape(G.shape[:3]); v, f, *_ = marching_cubes(V, 0, spacing=(step,) * 3); v += lo
    for _ in range(3):   # pull points onto the true surface
        e = 1e-3; g = np.stack([field(v + e * np.eye(3)[i]) - field(v - e * np.eye(3)[i]) for i in range(3)], 1); g /= np.linalg.norm(g, axis=1, keepdims=True) + 1e-9; v -= g * field(v)[:, None]
    q = v[f]; n = np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]).mean(1) if False else np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]); c = q.mean(1)
    if (field(c[:500] + n[:500] / (np.linalg.norm(n[:500], axis=1, keepdims=True) + 1e-9) * .003) < 0).mean() > .5: f = f[:, ::-1]
    return v, f
def reach(field, centre, dirs, far=.45):
    """How far each ray from `centre` travels before it leaves the body."""
    a, b = np.zeros(len(dirs)), np.full(len(dirs), far)
    t = np.linspace(0, far, 90); inside = np.stack([field(centre + dirs * x) for x in t], 1) < 0; last = inside.shape[1] - 1 - np.argmax(inside[:, ::-1], 1); a = t[last]; b = t[np.minimum(last + 1, 89)]
    for _ in range(12): m = (a + b) / 2; i = field(centre + dirs * m[:, None]) < 0; a = np.where(i, m, a); b = np.where(i, b, m)
    return a

class Toon:
    def __init__(s, seed=1): s.parts = []; s.mats = {}; s.rng = np.random.default_rng(seed)
    def mat(s, name, light, shade, gloss=0., image=None, metal=None):
        """Flat light colour, a coloured shadow and one crisp band between them."""
        m = bpy.data.materials.new("lbt_" + name); m.use_nodes = True; N, L = m.node_tree.nodes, m.node_tree.links; N.clear(); out = N.new("ShaderNodeOutputMaterial"); lin = lambda c: tuple(((x + .055) / 1.055) ** 2.4 if x > .04 else x / 12.9 for x in c) + (1,)
        t = N.new("ShaderNodeBsdfToon"); t.inputs["Size"].default_value = .86; t.inputs["Smooth"].default_value = .06; e = N.new("ShaderNodeEmission"); add = N.new("ShaderNodeAddShader"); L.new(t.outputs[0], add.inputs[0]); L.new(e.outputs[0], add.inputs[1]); a, b = np.array(lin(light)[:3]), np.array(lin(shade)[:3])
        e.inputs[0].default_value = (*b, 1); e.inputs[1].default_value = .92; t.inputs[0].default_value = (*np.clip((a - b * .92) * 1.0, 0, 1), 1)
        if image:
            i = N.new("ShaderNodeTexImage"); i.image = image; i.extension = "EXTEND"
            for sock, col in ((e.inputs[0], b / a), (t.inputs[0], np.clip(1 - b / a * .92, 0, 1))): x = N.new("ShaderNodeMix"); x.data_type = "RGBA"; x.blend_type = "MULTIPLY"; x.inputs[0].default_value = 1; x.inputs[7].default_value = (*col, 1); L.new(i.outputs[0], x.inputs[6]); L.new(x.outputs[2], sock)
        last = add
        if metal:        # polished metal: bands that follow the way each bit of surface faces the viewer
            N.remove(t); N.remove(add); ge = N.new("ShaderNodeNewGeometry"); vt = N.new("ShaderNodeVectorTransform"); vt.vector_type = "NORMAL"; vt.convert_from = "WORLD"; vt.convert_to = "CAMERA"; L.new(ge.outputs["Normal"], vt.inputs[0]); do = N.new("ShaderNodeVectorMath"); do.operation = "DOT_PRODUCT"; do.inputs[1].default_value = (.42, .80, .30); L.new(vt.outputs[0], do.inputs[0]); mr = N.new("ShaderNodeMapRange"); mr.inputs[1].default_value = -1; L.new(do.outputs["Value"], mr.inputs[0]); r = N.new("ShaderNodeValToRGB"); cr = r.color_ramp; cr.interpolation = "LINEAR"
            while len(cr.elements) < len(metal): cr.elements.new(.5)
            for el, (at, col) in zip(cr.elements, metal): el.position = at; el.color = lin(tuple(int(col[i:i + 2], 16) / 255 for i in (0, 2, 4)))
            L.new(mr.outputs[0], r.inputs[0]); L.new(r.outputs[0], e.inputs[0]); e.inputs[1].default_value = 1; last = e; gloss = 0
        if gloss: g = N.new("ShaderNodeBsdfToon"); g.component = "GLOSSY"; g.inputs[0].default_value = (gloss,) * 3 + (1,); g.inputs["Size"].default_value = .22; g.inputs["Smooth"].default_value = .10; ad = N.new("ShaderNodeAddShader"); L.new(last.outputs[0], ad.inputs[0]); L.new(g.outputs[0], ad.inputs[1]); last = ad
        L.new(last.outputs[0], out.inputs[0]); m["flat"] = lin(light); s.mats[name] = m; return m
    def put(s, name, v, f, mats, bones, uv=None, ink=.0016, smooth=True):
        """mats: one name, or a list with a name for each face. bones: a bone name, or None to weigh by distance."""
        v = np.asarray(v, float); f = [list(map(int, q)) for q in f]; c = v.mean(0); vol = sum(np.dot(v[q[0]] - c, np.cross(v[q[i]] - c, v[q[i + 1]] - c)) for q in f for i in range(1, len(q) - 1))
        if vol < 0: f = [q[::-1] for q in f]     # every part faces outward, or its ink shell would hide it
        s.parts.append(dict(name=name, v=v, f=f, mats=mats, bones=bones, uv=uv, ink=ink, smooth=smooth))
    def tube(s, name, pts, wide, thick, facing, mat, bones, k=8, ink=.0013, ridge=.0):
        """A strip with a lens-shaped section: hair locks, cords, folds. `facing` is the outward direction at each point."""
        p = np.asarray(pts, float); n = len(p); T = np.gradient(p, axis=0); T /= np.linalg.norm(T, axis=1, keepdims=True) + 1e-9; F = np.broadcast_to(np.asarray(facing, float), p.shape); F = F - T * (F * T).sum(1, keepdims=True); F = F / (np.linalg.norm(F, axis=1, keepdims=True) + 1e-9); S = np.cross(T, F); a = np.arange(k) * 2 * np.pi / k
        w, t = np.broadcast_to(wide, n), np.broadcast_to(thick, n); V = (p[:, None] + S[:, None] * (np.cos(a)[None, :, None] * w[:, None, None]) + F[:, None] * ((np.sin(a) * (1 + ridge * (np.abs(np.cos(a)) < .3)))[None, :, None] * t[:, None, None])).reshape(-1, 3)
        Q = [[i * k + j, i * k + (j + 1) % k, (i + 1) * k + (j + 1) % k, (i + 1) * k + j] for i in range(n - 1) for j in range(k)] + [list(range(k))[::-1], [(n - 1) * k + j for j in range(k)]]; s.put(name, V, Q, mat, bones, ink=ink)
    def sheet(s, name, G, mat, bones, thick=.004, ink=.0016, trim=None, trim_w=.012, edges="lrb"):
        """Cloth from a grid of points G[row][column], with an optional border strip."""
        G = np.asarray(G, float); r, c = G.shape[:2]; du, dv = np.gradient(G, axis=1), np.gradient(G, axis=0); N = np.cross(du, dv); N /= np.linalg.norm(N, axis=2, keepdims=True) + 1e-9
        def slab(A, NN, m, th, nm):
            r, c = A.shape[:2]; V = np.concatenate([(A + NN * th / 2).reshape(-1, 3), (A - NN * th / 2).reshape(-1, 3)]); h = r * c; i = lambda a, b: a * c + b; Q = []
            for a in range(r - 1):
                for b in range(c - 1): q = [i(a, b), i(a, b + 1), i(a + 1, b + 1), i(a + 1, b)]; Q += [q, [x + h for x in q[::-1]]]
            ring = [i(0, b) for b in range(c)] + [i(a, c - 1) for a in range(1, r)] + [i(r - 1, b) for b in range(c - 2, -1, -1)] + [i(a, 0) for a in range(r - 2, 0, -1)]
            for x, y in zip(ring, ring[1:] + ring[:1]): Q.append([y, x, x + h, y + h])
            s.put(nm, V, Q, m, bones, ink=ink if nm == name else .0)
        slab(G, N, mat, thick, name)
        if trim:
            for e in edges:
                A, B, M = {"l": (G[:, 0], G[:, 1], N[:, 0]), "r": (G[:, -1], G[:, -2], N[:, -1]), "b": (G[-1], G[-2], N[-1]), "t": (G[0], G[1], N[0])}[e]; d = B - A; d /= np.linalg.norm(d, axis=1, keepdims=True) + 1e-9; H = np.stack([A - d * .001, A + d * trim_w], 1); slab(H, np.stack([M, M], 1), trim, thick + .004, name + "_trim_" + e)
    def finish(s, arm=None, weigh=None):
        ink = bpy.data.materials.new("lbt_ink"); ink.use_nodes = True; N, L = ink.node_tree.nodes, ink.node_tree.links; N.clear(); o = N.new("ShaderNodeOutputMaterial"); g = N.new("ShaderNodeNewGeometry"); t = N.new("ShaderNodeBsdfTransparent"); e = N.new("ShaderNodeEmission"); e.inputs[0].default_value = (.018, .012, .020, 1); m = N.new("ShaderNodeMixShader"); lp = N.new("ShaderNodeLightPath"); mu = N.new("ShaderNodeMath"); mu.operation = "MULTIPLY"
        iv = N.new("ShaderNodeMath"); iv.operation = "SUBTRACT"; iv.inputs[0].default_value = 1; L.new(g.outputs["Backfacing"], iv.inputs[1]); L.new(iv.outputs[0], mu.inputs[0]); L.new(lp.outputs["Is Camera Ray"], mu.inputs[1]); L.new(mu.outputs[0], m.inputs[0]); L.new(t.outputs[0], m.inputs[1]); L.new(e.outputs[0], m.inputs[2]); L.new(m.outputs[0], o.inputs[0]); obs = []
        for p in s.parts:
            me = bpy.data.meshes.new(p["name"]); me.from_pydata(p["v"].tolist(), [], p["f"]); names = [p["mats"]] if isinstance(p["mats"], str) else sorted(set(p["mats"]))
            for n in names: me.materials.append(s.mats[n])
            if not isinstance(p["mats"], str): me.polygons.foreach_set("material_index", [names.index(x) for x in p["mats"]])
            if p["uv"] is not None: me.uv_layers.new(name="UVMap").data.foreach_set("uv", np.concatenate([p["uv"][q] for q in p["f"]]).ravel())
            if p["smooth"]: me.shade_smooth()
            ob = bpy.data.objects.new(p["name"], me); bpy.context.collection.objects.link(ob); obs.append(ob)
            if arm:
                if isinstance(p["bones"], str): W = {p["bones"]: np.ones(len(p["v"]))}
                else: W = p["bones"] if isinstance(p["bones"], dict) else weigh(p["v"], p["bones"])
                for b, w in W.items():
                    vg = ob.vertex_groups.new(name=b); w = np.round(w, 2)
                    for x in np.unique(w[w > 0]): vg.add(np.nonzero(w == x)[0].tolist(), float(x), "REPLACE")
                ob.parent = arm; ob.modifiers.new("Armature", "ARMATURE").object = arm
            if p["ink"]:
                me.materials.append(ink); so = ob.modifiers.new("Ink", "SOLIDIFY"); so.thickness = p["ink"]; so.offset = 1; so.use_flip_normals = True; so.use_rim = False; so.material_offset = 40
        return obs

def export_toon(path, parts, obs, arm, mats):
    """glTF for the game: flat colours only. Shading bands and ink lines are made by the game's own material."""
    keep = {}
    for ob in obs:
        ink = ob.modifiers.get("Ink")
        if ink: ob.modifiers.remove(ink); ob.data.materials.pop(index=len(ob.data.materials) - 1)
        for i, m in enumerate(ob.data.materials):
            if m.name not in keep:
                n = bpy.data.materials.new(m.name.replace("lbt_", "lbc_")); n.use_nodes = True; B = n.node_tree.nodes["Principled BSDF"]; B.inputs["Roughness"].default_value = .35 if "steel" in m.name or "gold" in m.name else .8; B.inputs["Metallic"].default_value = .9 if "steel" in m.name or "gold" in m.name else 0; im = [x for x in m.node_tree.nodes if x.type == "TEX_IMAGE"]; B.inputs["Base Color"].default_value = m["flat"]
                if im: t = n.node_tree.nodes.new("ShaderNodeTexImage"); t.image = im[0].image; n.node_tree.links.new(t.outputs[0], B.inputs["Base Color"])
                keep[m.name] = n
            ob.data.materials[i] = keep[m.name]
    bpy.ops.object.select_all(action="DESELECT")
    for o in [*obs, arm]: o.select_set(True)
    bpy.context.view_layer.objects.active = obs[0]; arm.select_set(False); bpy.ops.object.join(); arm.select_set(True)
    bpy.ops.export_scene.gltf(filepath=path, use_selection=True, export_animations=False, export_rest_position_armature=True)
