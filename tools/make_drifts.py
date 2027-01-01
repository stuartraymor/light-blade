"""Make SourceAssets/Drifts/drift_a..c.glb: snow blown against the foot of a wall. Needs only numpy.
Three metres along X, the wall at Y=0, about 1.7 m out along +Y and half a metre high. The edge runs 12 cm under the ground."""
import json, struct, sys
from pathlib import Path
import numpy as np

def drift(seed, nx=25, ny=11):
    r = np.random.default_rng(seed)
    x = np.linspace(-1.5, 1.5, nx); v = np.linspace(0, 1, ny) ** 1.15
    wave = sum(r.uniform(.3, 1.) / k * np.sin(k * 2.1 * x + r.uniform(0, 6.28)) for k in (1, 2, 3))
    end = np.clip(1 - np.abs(x / 1.5) ** 3.2, 0, 1)
    high = (.46 + .10 * wave) * end; deep = (1.45 + .28 * np.roll(wave, 5)) * (.45 + .55 * end)
    X = np.repeat(x[:, None], ny, 1); Y = -.10 + v[None] * (deep[:, None] + .10)
    Z = high[:, None] * (1 - v[None]) ** 1.9 * (1 + .10 * np.sin(5.3 * X + 7 * v[None] + seed)) - .12 * v[None] ** 3 - .12 * (1 - end[:, None])
    P = np.stack([X, Z, Y], -1)                                             # glTF: up is Y, Unreal's Y is glTF's Z
    N = np.cross(np.gradient(P, axis=1), np.gradient(P, axis=0)); N /= np.linalg.norm(N, axis=-1, keepdims=True)
    N *= np.sign(N[..., 1:2]); i = np.arange(nx * ny).reshape(nx, ny)
    a, b, c, d = i[:-1, :-1].ravel(), i[1:, :-1].ravel(), i[1:, 1:].ravel(), i[:-1, 1:].ravel()
    F = np.stack([a, d, c, a, c, b], -1).reshape(-1, 3); flat = P.reshape(-1, 3)
    up = np.cross(flat[F[:, 1]] - flat[F[:, 0]], flat[F[:, 2]] - flat[F[:, 0]])[:, 1]
    assert (up > 0).mean() > .99, up.min()
    uv = np.stack([X / 3 + .5, np.repeat(v[None], nx, 0)], -1)
    return flat.astype("<f4"), N.reshape(-1, 3).astype("<f4"), uv.reshape(-1, 2).astype("<f4"), F.astype("<u2")

def glb(name, out, P, N, uv, F):
    parts = [P.tobytes(), N.tobytes(), uv.tobytes(), F.tobytes()]; views = []; at = 0; blob = b""
    for i, p in enumerate(parts):
        views.append({"buffer": 0, "byteOffset": at, "byteLength": len(p), "target": 34963 if i == 3 else 34962})
        p += b"\0" * (-len(p) % 4); blob += p; at += len(p)
    acc = [{"bufferView": 0, "componentType": 5126, "count": len(P), "type": "VEC3", "min": P.min(0).tolist(), "max": P.max(0).tolist()},
           {"bufferView": 1, "componentType": 5126, "count": len(N), "type": "VEC3"}, {"bufferView": 2, "componentType": 5126, "count": len(uv), "type": "VEC2"},
           {"bufferView": 3, "componentType": 5123, "count": F.size, "type": "SCALAR"}]
    doc = {"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"mesh": 0, "name": name}], "materials": [{"name": "drift"}],
           "meshes": [{"name": name, "primitives": [{"attributes": {"POSITION": 0, "NORMAL": 1, "TEXCOORD_0": 2}, "indices": 3, "material": 0}]}],
           "buffers": [{"byteLength": len(blob)}], "bufferViews": views, "accessors": acc}
    j = json.dumps(doc).encode(); j += b" " * (-len(j) % 4)
    (Path(out) / (name + ".glb")).write_bytes(struct.pack("<III", 0x46546C67, 2, 28 + len(j) + len(blob)) + struct.pack("<II", len(j), 0x4E4F534A) + j + struct.pack("<II", len(blob), 0x004E4942) + blob)

if __name__ == "__main__":
    out = Path(sys.argv[1] if len(sys.argv) > 1 else Path(__file__).parent.parent / "SourceAssets/Drifts"); out.mkdir(parents=True, exist_ok=True)
    for k, seed in zip("abc", (3, 11, 26)):
        m = drift(seed); glb("drift_" + k, out, *m); print("drift_" + k, len(m[3]), "triangles", m[0].min(0).round(2), m[0].max(0).round(2))
