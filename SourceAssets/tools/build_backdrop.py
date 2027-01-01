"""Far land around the playable map: mountains north and west, wooded hills east, sea to the south-west. Usage: build_backdrop.py <world dir> [png]
Writes backdrop.glb (metres from the world centre, Z up, north = +Y), meant to sit just outside the landscape and never be walked on."""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lbkit import *
from PIL import Image
from scipy.ndimage import gaussian_filter, map_coordinates
W = sys.argv[1]; Image.MAX_IMAGE_PIXELS = None; h = (np.asarray(Image.open(f"{W}/height.png")).astype(float) - 32768) / 128 * 4; HALF = 4032.; n = h.shape[0]
at = lambda x, y: map_coordinates(h, [(HALF - y) / 2, (x + HALF) / 2], order=1, mode="nearest")
def noise(x, y, s, sd, o=6, ridged=False):
    out, amp, tot = 0, 1., 0
    for k in range(o):
        g = np.random.default_rng(sd + k).uniform(-1, 1, (64, 64)); q = map_coordinates(g, [(y * 2 ** k / s) % 64, (x * 2 ** k / s) % 64], order=3, mode="grid-wrap") * 1.5; q = 1 - 2 * np.abs(q) if ridged else q; out = out + q * amp; tot += amp; amp *= .5
    return out / tot
smooth = lambda x, a, b: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))
# rings of points hugging the map edge, stretching out to 26 km
per = 1024; t = np.arange(per) / per * 4; side = t.astype(int); f = t - side; q = np.select([(side == i)[:, None] for i in range(4)], [np.c_[-1 + 2 * f, 1 + 0 * f], np.c_[1 + 0 * f, 1 - 2 * f], np.c_[1 - 2 * f, -1 + 0 * f], np.c_[-1 + 0 * f, -1 + 2 * f]]); ang = np.arctan2(q[:, 1], q[:, 0]); edge = at(q[:, 0] * HALF, q[:, 1] * HALF); wide = lambda k: gaussian_filter(edge, k, mode="wrap")
ds = np.r_[-6, 0, 22000 * np.linspace(.004, 1, 74) ** 1.9]; V, C = [], []
for d in ds:
    m = smooth(d, 0, 9000)[()]; circ = np.stack([np.cos(ang), np.sin(ang)], 1); p = q * HALF * (1 - m) + circ * HALF * 1.12 * m + circ * d * m + np.sign(q) * (np.abs(q) == 1) * d * (1 - m); x, y = p.T; wx, wy = noise(x, y, 3200, 5, 3) * 700, noise(x, y, 3200, 9, 3) * 700
    base = wide(1 + d / 60); sea = smooth(-(x * .55 + y * .83) - 2300 + wx * .8, -500, 900) * smooth(x, 3800, 1500); mt = np.maximum(smooth(y * .75 - x * .55, 1500, 5200), smooth(np.hypot(x, y), 9500, 17000) * .8); r = noise(x + wx, y + wy, 5200, 20, 7, True); hills = 60 + 75 * noise(x, y, 2600, 40, 5) + smooth(d, 200, 3000) * 60; far = hills + mt * (330 + 900 * np.clip(r * .5 + .5, 0, 1) ** 1.5) * smooth(d, 100, 3200)
    z = base * (1 - smooth(d, 30, 1600)) + far * smooth(d, 30, 1600); z = z * (1 - sea) + sea * -45; z = np.where(edge < 0, np.minimum(z, -8 + d * .004 * (1 - sea) * 30 * smooth(d, 600, 3000)), z); z = edge + 0 if d == 0 else (edge - 3 if d < 0 else z); V.append(np.stack([x, y, z], 1))
V = np.stack(V); rings = len(ds); du = np.roll(V, -1, 1) - np.roll(V, 1, 1); dv = np.gradient(V, axis=0); N = np.cross(dv, du); N /= np.linalg.norm(N, axis=2, keepdims=True) + 1e-9; N *= np.sign(N[..., 2:]); z = V[..., 2]; sl = N[..., 2]; j = noise(V[..., 0], V[..., 1], 900, 70, 4); wood = smooth(noise(V[..., 0], V[..., 1], 2600, 80, 4) + .25, -.1, .25) * (z < 420) * (z > 8)
mix = lambda a, b, w: a * (1 - w[..., None]) + np.array(b) * w[..., None]; col = np.zeros((*z.shape, 3)) + [.15, .22, .065]; col = mix(col, [.30, .28, .11], smooth(j + z / 500, .1, .6)); col = mix(col, [.035, .075, .028], wood); col = mix(col, [.25, .245, .24], smooth(-sl, -.86, -.72)); col = mix(col, [.86, .89, .94], smooth(z + j * 90 - (1 - sl) * 260, 370, 480)); col = mix(col, [.55, .48, .34], smooth(-z, -7, -2))
i = lambda a, b: a * per + b % per; F = [[i(a, b), i(a + 1, b), i(a + 1, b + 1), i(a, b + 1)] for a in range(rings - 1) for b in range(per)]
reset(); me = bpy.data.meshes.new("backdrop"); me.from_pydata(V.reshape(-1, 3).tolist(), [], F); me.update()
if me.polygons[20000].normal.z < 0: me.flip_normals()
me.color_attributes.new("Col", "FLOAT_COLOR", "POINT").data.foreach_set("color", np.dstack([col, np.ones(z.shape)]).astype("f4").ravel()); m = bpy.data.materials.new("lb_backdrop"); m.use_nodes = True; v = m.node_tree.nodes.new("ShaderNodeVertexColor"); v.layer_name = "Col"; B = m.node_tree.nodes["Principled BSDF"]; m.node_tree.links.new(v.outputs[0], B.inputs[0]); B.inputs["Roughness"].default_value = .95; me.materials.append(m); me.shade_smooth(); ob = bpy.data.objects.new("backdrop", me); bpy.context.collection.objects.link(ob); export(f"{W}/backdrop.glb", [ob]); print("triangles", len(F) * 2, "height", z.min().round(), z.max().round())
np.savez_compressed(f"{W}/backdrop.npz", V=V.reshape(-1, 3).astype("f4"), F=np.array(F, "i4"), C=col.reshape(-1, 3).astype("f4"))
