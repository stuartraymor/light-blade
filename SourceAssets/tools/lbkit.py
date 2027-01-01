"""Shared building blocks for Light Blade models. Metres, Z up. Geometry gathers per material, then becomes one object."""
import math, os
import numpy as np
import bpy

def unit(v): v = np.asarray(v, float); return v / np.linalg.norm(v)

def _template(bevel):
    """A unit box whose corners are cut. Returns a function of size giving 24 points, and its faces."""
    pts, index = [], {}
    for ix in (-1, 1):
        for iy in (-1, 1):
            for iz in (-1, 1):
                for axis in range(3):
                    index[(ix, iy, iz, axis)] = len(pts); pts.append(((ix, iy, iz), axis))
    signs = np.array([p[0] for p in pts], float); axes = np.array([p[1] for p in pts])
    faces = []
    for axis in range(3):
        a, b = [k for k in range(3) if k != axis]
        for s in (-1, 1):
            ring = []
            for sa, sb in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                c = [0, 0, 0]; c[axis], c[a], c[b] = s, sa, sb
                ring.append(index[(*c, axis)])
            faces.append(ring)
    if bevel:
        for axis in range(3):
            a, b = [k for k in range(3) if k != axis]
            for sa in (-1, 1):
                for sb in (-1, 1):
                    lo, hi = [0] * 3, [0] * 3
                    lo[axis], hi[axis] = -1, 1
                    for c in (lo, hi): c[a], c[b] = sa, sb
                    faces.append([index[(*lo, a)], index[(*hi, a)], index[(*hi, b)], index[(*lo, b)]])
        for ix in (-1, 1):
            for iy in (-1, 1):
                for iz in (-1, 1): faces.append([index[(ix, iy, iz, k)] for k in range(3)])
    # Wind every face outward.
    probe = signs * 1.0
    for i, k in enumerate(axes): probe[i, [q for q in range(3) if q != k]] *= 0.9
    for f in faces:
        p = probe[f]; n = np.cross(p[1] - p[0], p[2] - p[0])
        if n @ p.mean(0) < 0: f.reverse()
    return signs, axes, faces
_BOX = {b: _template(b) for b in (True, False)}

class Kit:
    def __init__(self, seed=1): self.rng = np.random.default_rng(seed); self.parts = {}

    def add(self, mat, pts, faces, uvs, tint=1.0):
        P = self.parts.setdefault(mat, dict(v=[], f=[], uv=[], c=[], n=0))
        P["f"] += [[i + P["n"] for i in f] for f in faces]; P["v"].append(np.asarray(pts, float)); P["uv"] += [np.asarray(u, float) for u in uvs]
        col = np.ones(3) * np.asarray(tint, float); P["c"] += [col] * len(faces); P["n"] += len(pts)

    def box(self, mat, centre, size, axes=None, bevel=0.012, jitter=0.0, tint=None, scale=1.0, spread=0.18):
        """axes: three rows, the directions of size x, y and z. Texture V runs along the longest side."""
        size = np.asarray(size, float); R = np.eye(3) if axes is None else np.asarray(axes, float)
        signs, ax, faces = _BOX[bevel > 0]
        half = size / 2; local = signs * half; b = min(bevel, size.min() * 0.3)
        if bevel > 0:
            for k in range(3): local[ax != k, k] -= signs[ax != k, k] * b
        if jitter:
            corner = ((signs + 1) / 2 @ [4, 2, 1]).astype(int); local = local + self.rng.uniform(-jitter, jitter, (8, 3))[corner]
        long = int(np.argmax(size)); off = self.rng.random(2) * 7; uvs = []
        for f in faces:
            p = local[f]; n = np.abs(np.cross(p[1] - p[0], p[2] - p[0])); k = int(np.argmax(n)); o = [q for q in range(3) if q != k]
            if o[1] != long and o[0] == long: o.reverse()
            uvs.append(p[:, o] / scale + off)
        t = self.rng.uniform(1 - spread, 1 + spread) if tint is None else np.asarray(tint) * self.rng.uniform(1 - spread / 2, 1 + spread / 2)
        self.add(mat, local @ R + np.asarray(centre, float), faces, uvs, t)

    def beam(self, mat, a, b, w, d, facing, **kw):
        """A timber from a to b. w is its width across the wall and d its depth along `facing`."""
        a, b = np.asarray(a, float), np.asarray(b, float); L = np.linalg.norm(b - a); z = (b - a) / L
        y = np.asarray(facing, float); y = unit(y - z * (y @ z)); x = np.cross(y, z)
        self.box(mat, (a + b) / 2, (w, d, L), (x, y, z), **{"jitter": 0.008, **kw})

    def quad(self, mat, pts, scale=1.4, tint=1.0):
        p = np.asarray(pts, float); u = unit(p[1] - p[0]); n = unit(np.cross(p[1] - p[0], p[2] - p[0])); v = np.cross(n, u)
        self.add(mat, p, [list(range(len(p)))], [np.stack([p @ u, p @ v], 1) / scale], tint)

    def finish(self, name, materials, smooth=()):
        out = []
        for mat, P in self.parts.items():
            me = bpy.data.meshes.new(f"{name}_{mat}"); me.from_pydata(np.concatenate(P["v"]).tolist(), [], P["f"])
            me.uv_layers.new(name="UVMap").data.foreach_set("uv", np.concatenate(P["uv"]).ravel())
            sizes = [len(f) for f in P["f"]]; col = np.repeat(np.c_[np.clip(np.array(P["c"]) * 0.72, 0, 1), np.ones(len(sizes))], sizes, 0)
            me.color_attributes.new("Col", "BYTE_COLOR", "CORNER").data.foreach_set("color", col.ravel())
            me.materials.append(materials[mat]); ob = bpy.data.objects.new(f"{name}_{mat}", me); bpy.context.collection.objects.link(ob); out.append(ob)
            if mat in smooth: me.shade_smooth()
        return out

def textured(name, tex, colour=(1, 1, 1), bump=1.0, rough=1.0):
    """Photo-style material: base colour x vertex tint, normal map and roughness, in a form that exports to glTF."""
    m = bpy.data.materials.new(name); m.use_nodes = True; nt = m.node_tree; N, L = nt.nodes, nt.links; B = N["Principled BSDF"]
    def img(suffix, data):
        t = N.new("ShaderNodeTexImage"); t.image = bpy.data.images.load(f"{tex}_{suffix}.jpg", check_existing=True)
        if data: t.image.colorspace_settings.name = "Non-Color"
        return t
    d = img("diff", False); v = N.new("ShaderNodeVertexColor"); v.layer_name = "Col"
    a = N.new("ShaderNodeMix"); a.data_type = "RGBA"; a.blend_type = "MULTIPLY"; a.inputs[0].default_value = 1
    L.new(d.outputs[0], a.inputs[6]); L.new(v.outputs[0], a.inputs[7])
    g = N.new("ShaderNodeMix"); g.data_type = "RGBA"; g.blend_type = "MULTIPLY"; g.inputs[0].default_value = 1; g.clamp_result = False
    L.new(a.outputs[2], g.inputs[6]); g.inputs[7].default_value = (*[c * 1.55 for c in colour], 1); L.new(g.outputs[2], B.inputs["Base Color"])
    s = N.new("ShaderNodeSeparateColor"); L.new(img("arm", True).outputs[0], s.inputs[0]); L.new(s.outputs[1], B.inputs["Roughness"])
    n = N.new("ShaderNodeNormalMap"); n.inputs[0].default_value = bump; L.new(img("nor_gl", True).outputs[0], n.inputs[1]); L.new(n.outputs[0], B.inputs["Normal"])
    return m

def plain(name, colour, rough=0.6, metal=0.0, glow=0.0):
    m = bpy.data.materials.new(name); m.use_nodes = True; B = m.node_tree.nodes["Principled BSDF"]
    B.inputs["Base Color"].default_value = (*colour, 1); B.inputs["Roughness"].default_value = rough; B.inputs["Metallic"].default_value = metal
    if glow: B.inputs["Emission Color"].default_value = (*colour, 1); B.inputs["Emission Strength"].default_value = glow
    return m

def reset(): bpy.ops.wm.read_factory_settings(use_empty=True)

def shoot(path, eye, target, lens=40, size=(1400, 820), samples=72, sun=(48, 0, 35), sun_power=4.2, sun_colour=(1, 0.89, 0.73), sky=(0.42, 0.55, 0.75), sky_power=0.75, exposure=0.0, look="AgX - Medium High Contrast"):
    from mathutils import Vector
    S = bpy.context.scene; S.render.engine = "CYCLES"; S.cycles.device = "CPU"; S.cycles.samples = samples; S.cycles.use_denoising = True
    S.render.resolution_x, S.render.resolution_y = size; S.render.filepath = path; S.render.threads_mode = "AUTO"
    S.view_settings.view_transform = "Standard" if look == "None" else "AgX"; S.view_settings.exposure = exposure
    try: S.view_settings.look = look
    except TypeError: pass
    w = S.world or bpy.data.worlds.new("w"); S.world = w; w.use_nodes = True
    w.node_tree.nodes["Background"].inputs[0].default_value = (*sky, 1); w.node_tree.nodes["Background"].inputs[1].default_value = sky_power
    if "Sun" not in bpy.data.objects:
        l = bpy.data.lights.new("Sun", "SUN"); bpy.context.collection.objects.link(bpy.data.objects.new("Sun", l))
        c = bpy.data.cameras.new("Cam"); bpy.context.collection.objects.link(bpy.data.objects.new("Cam", c))
    s = bpy.data.objects["Sun"]; s.data.energy = sun_power; s.data.angle = 0.012; s.data.color = sun_colour; s.rotation_euler = [math.radians(a) for a in sun]
    c = bpy.data.objects["Cam"]; c.data.clip_end = 60000; c.data.lens = lens; c.location = eye; c.rotation_euler = (Vector(target) - Vector(eye)).to_track_quat("-Z", "Y").to_euler(); S.camera = c
    bpy.ops.render.render(write_still=True)

def export(path, objects):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objects: o.select_set(True)
    bpy.ops.export_scene.gltf(filepath=path, use_selection=True, export_image_format="JPEG", export_apply=True)
