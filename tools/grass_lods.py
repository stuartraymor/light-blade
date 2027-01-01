"""Build and verify the two-section Vale grass trials using only Python's stdlib.

Run python tools/grass_lods.py from any directory. No game assets are imported.
The input layout is the four-section Blender export in the meadow sample set.
Reject other layouts before writing so a re-export cannot silently mix blades.
"""

import copy
import hashlib
import json
import math
from pathlib import Path
import struct


ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "SourceAssets/samples/meadow/pieces"
TRIAL = ROOT / "Saved/LodTrial"
BLADES = {"grass0": 34, "grass1": 34, "grass2": 34, "grass_dry0": 26}
ATTRIBUTES = {"POSITION": 0, "NORMAL": 1, "COLOR_0": 2}
SOURCE_FACES = (0, 1, 5, 0, 5, 3, 2, 4, 9, 2, 9, 7,
                6, 8, 13, 6, 13, 11, 10, 12, 15, 10, 15, 14)
# Root pair, middle pair below the seam, middle pair above it, shared tip.
# Keeping the original local Y preserves local Z after glTF -> Unreal conversion,
# including the wind weight computed from the height in M_Windgrass.
SAMPLES = (0, 1, 9, 7, 6, 8, 15)
FACES = (0, 1, 2, 0, 2, 3, 4, 5, 6)
STRIDE = 36  # Three float32 triples per vertex.


def require(condition, message):
    if not condition:
        raise ValueError(message)


def decode(raw):
    magic, version, length, size, kind = struct.unpack_from("<4sIII4s", raw)
    require((magic, version, length, kind) == (b"glTF", 2, len(raw), b"JSON"),
            "Expected a glTF 2.0 binary file")
    doc = json.loads(raw[20:20 + size])
    length, kind = struct.unpack_from("<I4s", raw, 20 + size)
    data = raw[28 + size:]
    require(kind == b"BIN\0" and length == len(data) == doc["buffers"][0]["byteLength"]
            and length % 4 == size % 4 == 0, "Invalid binary chunk")
    return doc, data


def encode(doc, data):
    header = json.dumps(doc, separators=(",", ":"), sort_keys=True,
                        allow_nan=False).encode("utf8")
    header += b" " * (-len(header) % 4)
    return (struct.pack("<4sIII4s", b"glTF", 2, 28 + len(header) + len(data),
                        len(header), b"JSON") + header
            + struct.pack("<I4s", len(data), b"BIN\0") + data)


def records(doc, data):
    """Read packed or interleaved records without rounding any attributes."""
    require(len(doc["meshes"]) == len(doc["meshes"][0]["primitives"]) == 1,
            "Expected a single grass primitive")
    prim = doc["meshes"][0]["primitives"][0]
    require(prim["attributes"] == ATTRIBUTES and prim["indices"] == 3
            and prim.get("mode", 4) == 4 and len(doc["accessors"]) == 4,
            "Unexpected grass attributes or triangle mode")
    arrays = []
    for i, accessor in enumerate(doc["accessors"]):
        kind, shape, width = (5126, "VEC3", 12) if i < 3 else (5123, "SCALAR", 2)
        require((accessor["componentType"], accessor["type"]) == (kind, shape)
                and "sparse" not in accessor, "Unexpected accessor format")
        view = doc["bufferViews"][accessor["bufferView"]]
        start = view.get("byteOffset", 0)
        offset = start + accessor.get("byteOffset", 0)
        stride = view.get("byteStride", width)
        count = accessor["count"]
        require(view["buffer"] == 0 and width <= stride and start <= offset
                and offset + (count - 1) * stride + width <= start + view["byteLength"] <= len(data),
                "Invalid vertex or index range")
        arrays.append([data[j:j + width] for j in range(offset, offset + count * stride, stride)])
    require(len(arrays[0]) == len(arrays[1]) == len(arrays[2]), "Attribute counts differ")
    vertices = [b"".join(row) for row in zip(*arrays[:3])]
    faces = [struct.unpack("<H", item)[0] for item in arrays[3]]
    return vertices, faces


def indices(pattern, step, blades):
    return [base * step + i for base in range(blades) for i in pattern]


def reduce_blades(source, blades):
    doc, data = decode(source)
    original, faces = records(doc, data)
    require(len(original) == blades * 16 and faces == indices(SOURCE_FACES, 16, blades),
            "Blade topology changed")
    vertices = []
    for base in range(0, len(original), 16):
        strip = original[base:base + 16]
        require(strip[14] == strip[15], "Expected one collapsed source tip")
        for a, b in ((2, 3), (4, 5), (6, 7), (8, 9), (10, 11), (12, 13)):
            require(strip[a][:12] == strip[b][:12] and strip[a][24:] == strip[b][24:],
                    "Blade edge or colour is discontinuous")
        vertices.extend(strip[i] for i in SAMPLES)
    reduced = indices(FACES, len(SAMPLES), blades)
    vertex_data = b"".join(vertices)
    index_data = struct.pack(f"<{len(reduced)}H", *reduced)
    binary = vertex_data + index_data
    binary += b"\0" * (-len(binary) % 4)
    output = copy.deepcopy(doc)
    output["asset"]["generator"] = "Light Blade grass_lods.py"
    output["buffers"] = [{"byteLength": len(binary)}]
    output["bufferViews"] = [
        {"buffer": 0, "byteLength": len(vertex_data), "byteStride": STRIDE, "target": 34962},
        {"buffer": 0, "byteOffset": len(vertex_data), "byteLength": len(index_data), "target": 34963},
    ]
    for i, accessor in enumerate(output["accessors"][:3]):
        accessor.update(bufferView=0, byteOffset=i * 12, count=len(vertices))
    output["accessors"][3].update(bufferView=1, byteOffset=0, count=len(reduced))
    return encode(output, binary)


def validate(source, result, blades):
    doc, data = decode(source)
    original, _ = records(doc, data)
    out, binary = decode(result)
    vertices, faces = records(out, binary)
    for key in ("nodes", "meshes", "materials", "scenes", "extensionsUsed"):
        require(out.get(key) == doc.get(key), f"Changed source {key}")
    require(out["bufferViews"][0]["byteStride"] == STRIDE, "Expected interleaved vertices")
    require(vertices == [original[i] for i in indices(SAMPLES, 16, blades)],
            "A retained position, normal or colour changed")
    require(faces == indices(FACES, 7, blades), "Unexpected reduced indices")
    coords = [struct.unpack("<9f", v) for v in vertices]
    require(all(math.isfinite(c) for row in coords for c in row), "Non-finite vertex data")
    for key, op in (("min", min), ("max", max)):
        bounds = [op(axis) for axis in list(zip(*coords))[:3]]
        require(bounds == out["accessors"][0][key], f"Changed {key} bounds")
    for j in range(0, len(faces), 3):
        a, b, c = (coords[k] for k in faces[j:j + 3])
        x, y, z = (b[k] - a[k] for k in range(3))
        u, v, w = (c[k] - a[k] for k in range(3))
        normal = (y*w - z*v, z*u - x*w, x*v - y*u)
        for vertex in (a, b, c):
            require(sum(n * m for n, m in zip(normal, vertex[3:6])) > 0.,
                    f"Degenerate or reversed triangle {j // 3}")


def main():
    TRIAL.mkdir(parents=True, exist_ok=True)
    for name, blades in BLADES.items():
        target = TRIAL / (name + ".glb")
        source = (SOURCE / target.name).read_bytes()
        result = reduce_blades(source, blades)
        validate(source, result, blades)
        require(result == reduce_blades(source, blades), "Non-deterministic output")
        if not target.exists() or target.read_bytes() != result:
            target.write_bytes(result)
        require(target.read_bytes() == result, "Output verification failed")
        print(f"{target.name}: {blades} blades, {blades * 7} vertices, "
              f"{blades * 3} triangles, {len(result)} bytes, SHA256 {hashlib.sha256(result).hexdigest()}")


if __name__ == "__main__":
    main()
