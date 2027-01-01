"""Offline Handoff-05 validation. Optionally pass a -VanguardVI game log."""
import csv
import json
from pathlib import Path
import re
import struct
import sys

from check_art_preview import CONTENT, references


ROOT = CONTENT.parent
DOCS = ROOT / "SourceAssets/ArtExpansion/Documentation"
SOURCE = ROOT / "Source/LightBlade/Creatures/DBVanguard.cpp"
SUBJECTS = ("Lantern Warden", "Marching Axeman")


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1],
            a[2] * b[0] - a[0] * b[2],
            a[0] * b[1] - a[1] * b[0])


def rotate(v, q):
    # Rotate a joint's offset by its parent's unit quaternion.
    t = cross(q, v)
    return tuple(a + 2 * (q[3] * b + c) for a, b, c in zip(v, t, cross(q, t)))


def check_contacts(row, rake_key):
    # The Haunted VI source clips use tightly packed float keys and
    # translation-only bind transforms. Reject layout changes explicitly.
    with (DOCS / row["Source"]).open("rb") as stream:
        magic, version, _, size, chunk = struct.unpack("<4sIII4s", stream.read(20))
        assert (magic, version, chunk) == (b"glTF", 2, b"JSON")
        data = json.loads(stream.read(size))
        length, chunk = struct.unpack("<I4s", stream.read(8))
        assert chunk == b"BIN\0"
        binary = stream.read(length)

    def track(index):
        acc = data["accessors"][index]
        view = data["bufferViews"][acc["bufferView"]]
        fmt = {"VEC3": "<3f", "VEC4": "<4f"}[acc["type"]]
        assert acc["componentType"] == 5126 and "byteStride" not in view
        start = view.get("byteOffset", 0) + acc.get("byteOffset", 0)
        return list(struct.iter_unpack(fmt, binary[start:start + acc["count"] * struct.calcsize(fmt)]))

    nodes = data["nodes"]
    parent = {c: i for i, node in enumerate(nodes) for c in node.get("children", [])}
    names = {node["name"]: i for i, node in enumerate(nodes)}
    assert {"hipsIV", "headIV", "chestIV", "fl_footIV", "fr_footIV"} <= names.keys()
    for action, expected in (("Rake", (rake_key, 28)), ("Lunge", (16, 34))):
        clip = next(a for a in data["animations"] if a["name"].endswith("_" + action))
        curves = {}
        for channel in clip["channels"]:
            target = channel["target"]
            sampler = clip["samplers"][channel["sampler"]]
            curves[target["node"], target["path"]] = track(sampler["output"])
        keys = len(curves[names["hipsIV"], "translation"])
        reach = []
        for k in range(keys):
            grip = (0., 0., 0.)
            node = names["fl_footIV"]  # spear and axe are on this hand
            while node is not None:
                assert not {"matrix", "scale", "rotation"} & nodes[node].keys()
                if (node, "rotation") in curves:
                    grip = rotate(grip, curves[node, "rotation"][k])
                offsets = curves.get((node, "translation"))
                shift = offsets[k] if offsets else nodes[node]["translation"]
                grip = tuple(a + b for a, b in zip(grip, shift))
                node = parent.get(node)
            reach.append(grip[2])  # +Z in the source, +Y on import
        observed = (reach.index(max(reach)), keys - 1)
        assert observed == expected, (row["Subject"], action, observed, expected)


def main():
    with (DOCS / "CurrentMonsters.csv").open(encoding="utf-8-sig") as stream:
        roster = {row["Subject"]: row for row in csv.DictReader(stream)}
    clips = re.findall(r'\{TEXT\("(\w+)"\),\s*TEXT\("(\w+)"\),\s*TEXT\("(\w+)"\)\}', SOURCE.read_text())
    assert len(clips) == 7 and {c[0] for c in clips} == {"Survey", "Walk", "Run", "Rake", "Lunge", "Stagger", "Fall"}
    log = Path(sys.argv[1]).read_text(encoding="utf8", errors="replace") if len(sys.argv) == 2 else None
    for i, subject in enumerate(SUBJECTS):
        row = roster[subject]
        mesh = row["Mesh"].split(".")[0]
        name = mesh.rsplit("/", 1)[1]
        assert name.endswith("HauntVI") and name in SOURCE.read_text()
        skeleton = row["Skeleton"].split(".")[0].removeprefix("/Game/")
        packages = {p.split(".")[0] for p in row["Animation packages"].split("|")}
        required = [mesh]
        for fields in clips:
            stem = fields[i + 1]
            path = mesh.rsplit("/", 1)[0] + "/" + stem
            assert stem.endswith("_" + fields[0]) and path in packages, path
            required.append(path)
        for path in required:
            local = path.removeprefix("/Game/")
            refs = set(references(CONTENT / (local + ".uasset")))
            assert {local, skeleton} <= refs, path
        check_contacts(row, 14 - i)
        print(subject, "VI mesh, seven clips, skeleton and grip contact keys verified")
        if log is not None:
            assert f"VanguardVI: {name} site {26+i}, 7 clips" in log
            assert f"Hunter eyes: {name} on " in log
            assert "VanguardVI: incomplete" not in log
            print(subject, "gameplay component and helmet highlights loaded")


if __name__ == "__main__":
    main()
