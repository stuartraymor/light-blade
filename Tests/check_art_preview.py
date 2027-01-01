"""Offline /Game dependency check for the two UE 5.9 art preview meshes.

Scan narrow and UTF-16LE package names in the local project's uncooked files.
Engine/plugin mounts, shader compilation and animation playback need Unreal.
"""
import mmap
from pathlib import Path
import re


CONTENT = Path(__file__).resolve().parents[1] / "Content"
ART = "LightBlade/ArtExpansion"
WOLF = f"{ART}/Creatures/Beasts/SK_WolfDemonBeastVI/SK_WolfDemonBeastVI"
FERN = f"{ART}/Forest/Distance/Understory/Understory"
CLIPS = "Bite Defiance Fall Lunge Rake Run Stagger Survey Walk".split()
ROOTS = [
    f"{FERN}/StaticMeshes/Bracken9",
    f"{WOLF}/SkeletalMeshes/SK_WolfDemonBeastVI",
    *(f"{WOLF}/SkeletalMeshes/SK_WolfDemonBeastVIA_Diremaw_{clip}" for clip in CLIPS),
]
MAGIC = b"\xc1\x83\x2a\x9e"
NAMES = (
    (b"/Game/", re.compile(rb"[A-Za-z0-9_/-]+"), "ascii"),
    ("/Game/".encode("utf-16-le"), re.compile(rb"(?:[A-Za-z0-9_/-]\x00)+"), "utf-16-le"),
)


def references(file):
    with file.open("rb") as stream:
        if stream.read(4) != MAGIC:
            raise ValueError("invalid package header or unhydrated Git LFS pointer")
        with mmap.mmap(stream.fileno(), 0, access=mmap.ACCESS_READ) as data:
            if data[-4:] != MAGIC:
                raise ValueError("missing UE package footer")
            for prefix, pattern, encoding in NAMES:
                pos = 0
                while (start := data.find(prefix, pos)) != -1:
                    pos = start + len(prefix)
                    match = pattern.match(data, pos)
                    if match:
                        yield match.group().decode(encoding).rstrip("/")
                        pos = match.end()


def main():
    # Seed the clips explicitly because the skeleton does not list every animation.
    pending = dict.fromkeys(ROOTS, "preview")
    checked = set()
    failures = []
    while pending:
        package, source = pending.popitem()
        if package in checked:
            continue
        checked.add(package)
        try:
            names = set(references(CONTENT / (package + ".uasset")))
        except (OSError, ValueError) as error:
            failures.append(f"{source} -> /Game/{package}: {error}")
            continue
        if package not in names:
            failures.append(f"Internal package name does not match /Game/{package}")
        for name in names - checked:
            # Interchange also serializes the import destination directory.
            if not name or name.startswith("/") or package.startswith(name + "/"):
                continue
            pending.setdefault(name, package)
    if failures:
        raise SystemExit("\n".join(failures))
    materials = sum("/Materials/" in name for name in checked)
    textures = sum("/Textures/" in name for name in checked)
    if materials < 7 or textures < 12:
        raise SystemExit(f"Incomplete dependency graph: {materials} materials, {textures} textures")
    print(f"WolfDemonBeastVI and Bracken9 resolved {len(checked)} local packages "
          f"including {len(CLIPS)} wolf animations, {materials} materials and {textures} textures.")


if __name__ == "__main__":
    main()
