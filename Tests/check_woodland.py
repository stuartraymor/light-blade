"""Validate Handoff-05 foliage offline, optionally check a test-native.bat roster log."""
import argparse
import json
from pathlib import Path
import re
import struct

from check_art_preview import CONTENT, references


ART = CONTENT.parent / "SourceAssets/ArtExpansion"
FLOOR = "Forest/Distance/Understory"
VALE = "Grasslands/Sunfield"
# GLB source, triangle count, upper edge in cm, maximum instances per world.
ACCENTS = {
    "TrailingIvy": (FLOOR, 1276, 260, 4),
    "HazelBrake": (FLOOR, 2156, 161, 6),
    "CopperLitter": (FLOOR, 270, 5, 36),
    "SF_Bent_Far": (VALE, 432, 103, 25),
}


def source_meshes(group):
    with (ART / (group + ".glb")).open("rb") as stream:
        magic, version, _, size, kind = struct.unpack("<4sIII4s", stream.read(20))
        assert (magic, version, kind) == (b"glTF", 2, b"JSON"), group
        document = json.loads(stream.read(size))
    return document["accessors"], {m["name"]: m["primitives"] for m in document["meshes"]}


def check_assets():
    groups = {group: source_meshes(group) for group in (FLOOR, VALE)}
    pending = {"LightBlade/" + path for path in (
        "Materials/M_bark_oak", "Trial/M_MeadowPaint", "World/M_WindgrassTuft",
        f"ArtExpansion/{FLOOR}/Understory/Materials/WF_Blade",
    )}
    for name, (group, count, height, _) in ACCENTS.items():
        accessors, meshes = groups[group]
        sections = meshes[name]
        assert len(sections) in (1, 2) and all("COLOR_0" in s["attributes"] for s in sections), name
        assert sum(accessors[s["indices"]]["count"] for s in sections) == count * 3, name
        top = max(accessors[s["attributes"]["POSITION"]]["max"][1] for s in sections)
        assert abs(top * 100 - height) < 2, (name, top)
        pending.add(f"LightBlade/ArtExpansion/{group}/{Path(group).name}/StaticMeshes/{name}")

    checked = set()
    while pending:
        name = pending.pop()
        checked.add(name)
        paths = set(references(CONTENT / (name + ".uasset")))
        assert name in paths, name
        # Bark textures retain their original import name after migration.
        if name.startswith("LightBlade/Tex/"):
            paths.difference_update({"DarkBlade/Tex", name.replace("LightBlade/", "DarkBlade/", 1)})
        # Interchange also records the destination folder as a /Game path.
        pending.update(dep for dep in paths - checked if dep and not dep.startswith("/")
                       and not name.startswith(dep + "/"))
    print(f"Verified {len(ACCENTS)} reduced meshes and {len(checked)} local Unreal packages.")


def check_log(path):
    text = path.read_text(encoding="utf-8", errors="replace")
    assert "LogExit: Exiting" in text and "Woodland skipped" not in text
    for name, (_, triangles, _, cap) in ACCENTS.items():
        found = re.findall(rf"Woodland {name} instances=(\d+) triangles=(\d+)", text)
        assert found, f"Missing {name}. Run test-native.bat roster."
        for row in found:
            instances, total = map(int, row)
            assert 0 < instances <= cap and 0 < total <= instances * triangles, (name, row)
        print(name, found)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path, nargs="?")
    args = parser.parse_args()
    check_assets()
    if args.log:
        check_log(args.log)
