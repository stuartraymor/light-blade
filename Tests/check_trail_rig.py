"""Compare only GLB headers and inverse bind tables, without loading geometry."""
from pathlib import Path
import json
import struct

SOURCE = Path(__file__).resolve().parents[1] / "SourceAssets"


def rig(path):
    with path.open("rb") as stream:
        magic, version, _, length, tag = struct.unpack("<4sIII4s", stream.read(20))
        assert (magic, version, tag) == (b"glTF", 2, b"JSON")
        data = json.loads(stream.read(length))
        _, tag = struct.unpack("<I4s", stream.read(8))
        assert tag == b"BIN\0"
        skin, = data["skins"]
        joints = skin["joints"]
        a = data["accessors"][skin["inverseBindMatrices"]]
        v = data["bufferViews"][a["bufferView"]]
        assert a["type"] == "MAT4" and a["componentType"] == 5126 and a["count"] == len(joints)
        assert v.get("byteStride", 64) == 64 and v["buffer"] == 0
        stream.seek(v.get("byteOffset", 0) + a.get("byteOffset", 0), 1)
        matrices = list(struct.iter_unpack("<16f", stream.read(len(joints)*64)))
        nodes = data["nodes"]
        parents = {child: n["name"] for n in nodes for child in n.get("children", []) if child in joints}
        return {nodes[j]["name"]: (parents.get(j), bind) for j, bind in zip(joints, matrices, strict=True)}


if __name__ == "__main__":
    base = rig(SOURCE / "models/hero.glb")
    assert len(base) == 53 and "hand_r" in base
    for variant in ("Artisans/KaelenTrail", "Close/KaelenTrailClose"):
        target = rig(SOURCE / "ArtExpansion/Characters" / (variant + ".glb"))
        assert target.keys() == base.keys(), variant
        for name, (parent, matrix) in base.items():
            other_parent, other = target[name]
            assert parent == other_parent, (variant, name, parent, other_parent)
            assert all(abs(a-b) < 1e-5 for a, b in zip(matrix, other)), (variant, name)
        print(f"{variant}: 53 matching joints, parents and inverse binds, including hand_r.")
