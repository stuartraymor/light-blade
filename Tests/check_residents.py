"""Validate the Handoff-05 village assets and shared trail materials offline.

Optionally pass an Unreal -VillagePreview -KaelenPreview log to verify the
runtime selections too. No editor, asset edits or save access are required.
"""
import csv
import json
from pathlib import Path
import re
import struct
import sys

from check_trail_rig import rig

ROOT = Path(__file__).resolve().parents[1]
ART = ROOT / "SourceAssets/ArtExpansion"
CONTENT = ROOT / "Content/LightBlade/ArtExpansion"
RUNTIME = CONTENT.parent / "World/ResidentFinishes"
ROLES = {
    "Smith": "Bram", "Guard": "Edric", "Healer": "Elsbeth", "Stablehand": "Cal",
    "Merchant": "Maret", "Wayfarer": "Aven", "Farmer": "Cobb", "Innkeeper": "Alba",
    "Elder": "Ansel", "Hunter": "Isa",
}
FINISHES = {"pine", "pack", "jerkin", "shirt"}


def read_header(stream):
    magic, version, _, length, chunk = struct.unpack("<4sIII4s", stream.read(20))
    assert (magic, version, chunk) == (b"glTF", 2, b"JSON")
    data = json.loads(stream.read(length))
    assert stream.read(8)[4:] == b"BIN\0"
    return data


def garment_uvs(name):
    with (ART / "Characters" / (name + ".glb")).open("rb") as stream:
        data = read_header(stream)
        base = stream.tell()
        result = {}
        for part in data["meshes"][0]["primitives"]:
            fabric = data["materials"][part["material"]]["name"]
            if fabric not in FINISHES:
                continue
            accessor = data["accessors"][part["attributes"]["TEXCOORD_0"]]
            view = data["bufferViews"][accessor["bufferView"]]
            assert accessor["type"] == "VEC2" and accessor["componentType"] == 5126
            assert view.get("byteStride", 8) == 8
            stream.seek(base + view.get("byteOffset", 0) + accessor.get("byteOffset", 0))
            size = accessor["count"] * 8
            result[fabric] = stream.read(size)
            assert len(result[fabric]) == size
        assert result.keys() == FINISHES
        return result


def check_packages():
    with (ART / "Documentation/Unreal.csv").open(encoding="utf-8-sig", newline="") as stream:
        packages = {row["Package"].split(".")[0]: row for row in csv.DictReader(stream)}
    for role in ROLES:
        asset = role + "MasterClose"
        source = ART / f"Characters/Close/{asset}.glb"
        bones = rig(source)
        assert len(bones) == 53 and {"head", "hand_r"} <= bones.keys(), role
        with source.open("rb") as stream:
            data = read_header(stream)
        targets = data["meshes"][0]["extras"]["targetNames"]
        assert {"Blink_L", "Blink_R", "BrowRaise", "Smile"} <= set(targets), role
        relative = f"Characters/Close/{asset}/{asset}/SkeletalMeshes/{asset}"
        key = "/Game/LightBlade/ArtExpansion/" + relative
        mesh, idle = packages[key], packages[key + "_Anim"]
        assert mesh["Class"] == "SkeletalMesh" and mesh["Missing materials"] == "0", role
        assert idle["Class"] == "AnimSequence" and float(idle["Length seconds"]) == 6, role
        assert idle["Skeleton"] == mesh["Skeleton"] and int(idle["Bones rotating"]) > 0, role
        for suffix in ("", "_Skeleton", "_Anim"):
            assert (CONTENT / (relative + suffix + ".uasset")).stat().st_size > 1024, (role, suffix)
    assert garment_uvs("Artisans/KaelenTrail") == garment_uvs("Close/KaelenTrailClose")
    for name in FINISHES:
        assert (CONTENT / f"Materials/Close/MI_Close_Kaelen_{name}.uasset").stat().st_size > 1024, name
    print("Ten matching resident rigs, idles and expression sets. Four matching Kaelen UV layouts and materials.")


def check_finishes():
    names = ["M_Complexion", "M_Locks"] + [f"MI_Close_{role}_skin" for role in ROLES]
    for name in names:
        output = RUNTIME / f"{name}.uasset"
        original = CONTENT / f"Materials/Close/{name}.uasset"
        assert output.is_file() and output.stat().st_size > 1024, f"Missing {output}"
        assert not output.samefile(original), f"Linked to the original art package: {output}"
    print("Verified twelve independent runtime material files for resident skin and brows.")


def check_log(path):
    log = path.read_text(encoding="utf8", errors="replace")
    fallback = re.search(r"^.*(?:missing usage flag MorphTargets|missing expression finish).*$",
                         log, re.IGNORECASE | re.MULTILINE)
    assert not fallback, fallback.group(0)
    for role, name in ROLES.items():
        match = rf"{role}Preview: {name} {role}MasterClose idle 6\.00 s at .*face=1"
        assert len(re.findall(match, log)) == 1, (role, name)
    assert re.search(r"KaelenPreview active KaelenTrail(?:Close)? bones=53 close finishes=4", log)
    assert not re.search(r"Ensure condition failed|Fatal error:|Error:|FAIL:", log)
    print("Runtime selected ten residents with facial controls and four Kaelen finishes.")


if __name__ == "__main__":
    check_packages()
    check_finishes()
    if len(sys.argv) > 1:
        check_log(Path(sys.argv[1]))
