"""Clothing and posing tools shared by the realistic characters."""
import math, os
import numpy as np
import bpy, bmesh
from lbkit import *
from scipy.ndimage import gaussian_filter, map_coordinates
from scipy.spatial import cKDTree
from PIL import Image
from mathutils import Matrix, Vector
A = np.array
TEX = None
def tile(name, h, col, rough, k):
    n = h.shape[0]; dx, dy = [(np.roll(h, -1, a) - np.roll(h, 1, a)) * k for a in (1, 0)]; N = np.stack([-dx, dy, np.ones_like(h)], -1); N /= np.linalg.norm(N, axis=-1, keepdims=True); s = lambda a, f: Image.fromarray((np.clip(a, 0, 1) * 255).astype("u1")).save(f"{TEX}/{name}_{f}.jpg", quality=93); s(col, "diff"); s(N * .5 + .5, "nor_gl"); s(np.stack([np.ones_like(h), rough, 0 * h], -1), "arm")
def g(n, s, sd): a = gaussian_filter(np.random.default_rng(sd).standard_normal((n, n)), s, mode="wrap"); return a / a.std()
def cloth_textures(tex):
    global TEX; TEX = tex
    if os.path.exists(f"{TEX}/lb_leather_arm.jpg"): return
    n = 1024; y, x = np.mgrid[0:n, 0:n] * 2 * np.pi / n
    we = np.sin(x * 128 + g(n, 9, 1) * .8) * np.sin(y * 128 + g(n, 9, 2) * .8); th = g(n, (1, 26), 3) * .5 + g(n, (26, 1), 4) * .5; sl = g(n, 60, 5); h = we * .5 + th * .35; tile("lb_linen", h, A([.62, .56, .46]) * (1 + .10 * h + .10 * sl + .05 * th)[..., None], np.clip(.92 + .03 * h, 0, 1), .9)
    p = np.random.default_rng(8).random((5200, 2)) * n; P = np.concatenate([p + [i * n, j * n] for i in (-1, 0, 1) for j in (-1, 0, 1)]); P = P[(P > -40).all(1) & (P < n + 40).all(1)]; q = np.stack(np.mgrid[0:n, 0:n], -1).reshape(-1, 2); d, _ = cKDTree(P).query(q, 2); cell = np.clip((d[:, 1] - d[:, 0]).reshape(n, n) / 5, 0, 1) ** .6; sc = np.clip(g(n, (2, 20), 9) + g(n, (20, 2), 10) - 2.1, 0, 1); bl = g(n, 45, 11); ed = g(n, 14, 12); h = cell + .25 * g(n, 3, 13); c = A([.30, .165, .095]) * (.72 + .22 * cell + .07 * bl + .06 * ed)[..., None] + sc[..., None] * A([.20, .13, .09]); tile("lb_leather", h, c, np.clip(.58 - .10 * bl + .12 * (1 - cell), .3, .9), 1.1)
def get(o): v = np.empty(len(o.data.vertices) * 3); o.data.vertices.foreach_get("co", v); return v.reshape(-1, 3)
def put(o, v): o.data.vertices.foreach_set("co", v.ravel()); o.data.update()
def normals(o): v = np.empty(len(o.data.vertices) * 3); o.data.vertices.foreach_get("normal", v); return v.reshape(-1, 3)
def subdivide(o, k):
    b = bmesh.new(); b.from_mesh(o.data); bmesh.ops.remove_doubles(b, verts=b.verts, dist=1e-5); [bmesh.ops.subdivide_edges(b, edges=b.edges, cuts=1, use_grid_fill=True, smooth=.6) for _ in range(k)]; b.to_mesh(o.data); b.free(); o.data.shade_smooth()
_G = gaussian_filter(np.random.default_rng(2).standard_normal((96, 96, 96)), 1.6, mode="wrap"); _G /= _G.std()
def n3(p, f, off=0): return map_coordinates(_G, (np.asarray(p) * np.asarray(f) + off).T % 96, order=1, mode="grid-wrap")
def folds(p, s=1.): return s * (1 - np.abs(n3(p + .02 * np.stack([n3(p, 30), n3(p, 30, 9), n3(p, 30, 20)], 1), (38, 38, 60)))) + .4 * s * n3(p, 90, 7)
def boxuv(o, scale=3.4, tint=.62, var=.0):
    v, m = get(o), o.data; 
    while m.uv_layers: m.uv_layers.remove(m.uv_layers[0])
    uv, col = [], []
    for p in m.polygons:
        q = v[list(p.vertices)]; nr = np.abs(A(p.normal)); a = 0 if nr[0] > nr[1] else 1; uv += [(w[1 - a] * scale, w[2] * scale) if nr[2] < .8 else (w[0] * scale, w[1] * scale) for w in q]
    m.uv_layers.new(name="UVMap").data.foreach_set("uv", A(uv).ravel()); d = (tint + var * n3(v, 14, 3) - .10 * np.clip(n3(v, 26, 11), 0, 2)); [m.color_attributes.remove(c) for c in list(m.color_attributes)]; m.color_attributes.new("Col", "FLOAT_COLOR", "POINT").data.foreach_set("color", np.c_[np.repeat(np.clip(d, .08, 1)[:, None], 3, 1), np.ones(len(v))].astype("f4").ravel())
def dress(o, mat, **k): boxuv(o, **k); o.data.materials.clear(); o.data.materials.append(mat); o.data.shade_smooth()

def turn(arm, b, axis, deg):
    pb = arm.pose.bones[b]; bpy.context.view_layer.update(); M = pb.matrix.copy(); h = M.to_translation(); pb.matrix = Matrix.Translation(h) @ Matrix.Rotation(math.radians(deg), 4, Vector(axis)) @ Matrix.Translation(-h) @ M; bpy.context.view_layer.update()
def spin(arm, b, a, c):
    """Turn bone b so that world direction a becomes c."""
    pb = arm.pose.bones[b]; R = arm.matrix_world.to_3x3().inverted(); q = (R @ Vector(a)).rotation_difference(R @ Vector(c)); M = pb.matrix.copy(); h = M.to_translation(); pb.matrix = Matrix.Translation(h) @ q.to_matrix().to_4x4() @ Matrix.Translation(-h) @ M; bpy.context.view_layer.update()
def where(arm, b): bpy.context.view_layer.update(); return A((arm.matrix_world @ arm.pose.bones[b].matrix).translation)
def aim(arm, b, child, to): spin(arm, b, where(arm, child) - where(arm, b), to)
