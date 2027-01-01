"""Inventory Blender's indexed GLB triangles, material sections and vertex paint."""
import json
import struct
from pathlib import Path

def inspect(path):
    with path.open("rb") as stream:
        magic, version, length, size, kind = struct.unpack("<4sIII4s", stream.read(20))
        if (magic, version, length, kind) != (b"glTF", 2, path.stat().st_size, b"JSON"):
            raise ValueError(f"Bad glTF header in {path}")
        data = json.loads(stream.read(size))
    parts = [part for mesh in data["meshes"] for part in mesh["primitives"]]
    triangles = painted = 0
    for part in parts:
        attrs = part["attributes"]
        count = data["accessors"][part.get("indices", attrs["POSITION"])]["count"]
        if part.get("mode", 4) != 4 or count % 3:
            raise ValueError(f"Expected a triangle list in {path}")
        triangles += count // 3
        painted += "COLOR_0" in attrs
    return triangles, len(parts), painted, len(data.get("skins", []))

if __name__ == "__main__":
    samples = Path(__file__).resolve().parents[1] / "SourceAssets" / "samples"
    print("Source triangles | Sections | Painted | Skins | Model")
    for stats, name in sorted(((inspect(p), p.relative_to(samples)) for p in samples.rglob("*.glb")), reverse=True):
        print("%16d | %8d | %7d | %5d | %s" % (*stats, name))
