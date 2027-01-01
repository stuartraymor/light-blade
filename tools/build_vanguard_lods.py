"""Run in the Light Blade project with UnrealEditor-Cmd -run=pythonscript -nullrhi.

Only independent /Game/LightBlade/World/Distance meshes are writable.
Run again to check the saved copies without repeating reduction.
"""
from csv import DictReader
from hashlib import file_digest
from pathlib import Path

import unreal as ue


LIB = ue.EditorAssetLibrary
# PythonScript can load the editor module too late to instantiate the subsystem.
# These list, reduction and settings calls all operate on the supplied mesh.
EDITOR = ue.get_default_object(ue.SkeletalMeshEditorSubsystem)
levels = getattr(EDITOR, "list_lo_ds", None) or EDITOR.list_lods
CONTENT = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_content_dir())).resolve()
ROSTER = CONTENT.parent / "SourceAssets/ArtExpansion/Documentation/CurrentMonsters.csv"
DISTANCE = "LightBlade/World/Distance"
SUBJECTS = ("Lantern Warden", "Marching Axeman", "Antlered Forest Horror",
            "Skull Hound", "Spineback Corpse Crawler", "Spiked Spider", "Ossuary Hound",
            "Orb Spider", "Root Spriggan")
# Keep LOD 0 in striking range. Use the same screen thresholds as pack_lods.py.
THRESHOLDS = (.34, .17)


def source_hashes(paths):
    result = {}
    for package in paths:
        if not package.startswith("/Game/LightBlade/ArtExpansion/Creatures/") or ".." in package:
            raise RuntimeError(f"Invalid Handoff-05 package: {package}")
        folder = (CONTENT / package.removeprefix("/Game/")).parents[2]
        for path in folder.rglob("*.uasset"):
            with path.open("rb") as stream:
                result[path] = file_digest(stream, "sha256").digest()
    return result


def slots(mesh):
    return [(str(slot.material_slot_name), slot.get_editor_property("material_interface"))
            for slot in mesh.get_editor_property("materials")]


def sections(mesh, index):
    return [(s.material_slot_name, s.num_triangles) for s in EDITOR.list_sections(mesh, index)]


def prepare(original):
    # Interchange shortened the crawler's mesh name independently of its folder.
    name = original.rsplit("/", 1)[-1]
    destination = f"/Game/{DISTANCE}/{name}"
    output = CONTENT / DISTANCE / (name + ".uasset")
    if output.exists() and (output.is_symlink() or output.stat().st_nlink != 1):
        raise RuntimeError(f"Refusing to edit linked output {output}")
    source = ue.load_asset(original)
    if not source or not source.get_editor_property("skeleton"):
        raise RuntimeError(f"Missing source rig at {original}")
    if len(levels(source)) > 1:
        ue.log(f"VanguardLOD skipped {name}, already has multiple source LODs")
        return False
    base = levels(source)[0]
    layout = sections(source, 0)
    if base.is_generated or not layout or len(layout) != base.num_sections:
        raise RuntimeError(f"Unexpected source sections on {name}")

    mesh = (ue.load_asset(destination) if LIB.does_asset_exist(destination)
            else LIB.duplicate_asset(original, destination))
    if not mesh or mesh == source or mesh.get_path_name() != f"{destination}.{name}":
        raise RuntimeError(f"Could not make independent copy at {destination}")

    def validate_base():
        lod = levels(mesh)[0]
        if (lod.is_generated or lod.num_triangles != base.num_triangles
                or lod.num_vertices != base.num_vertices or sections(mesh, 0) != layout
                or mesh.get_editor_property("skeleton") != source.get_editor_property("skeleton")
                or slots(mesh) != slots(source)):
            raise RuntimeError(f"LOD 0, materials or skeleton differ at {destination}")

    validate_base()
    count = 1 + len(THRESHOLDS)
    generated = len(levels(mesh)) == 1
    if generated:
        if not EDITOR.regenerate_lod(mesh, count, False, False):
            raise RuntimeError(f"Could not reduce {name}")
        for index, size in enumerate(THRESHOLDS, 1):
            EDITOR.set_lod_properties(mesh, index, {
                "ScreenSize": f"(Default={size:.6f})", "LODHysteresis": "0.025000"
            })
        validate_base()

    chain = levels(mesh)
    if len(chain) != count:
        raise RuntimeError(f"Unexpected LOD count on {name}: {len(chain)}")
    expected_slots = sorted(slot for slot, _ in layout)
    for index, size in enumerate(THRESHOLDS, 1):
        lod = chain[index]
        reduced = sections(mesh, index)
        if (not lod.is_generated or abs(lod.screen_size - size) > .001
                or not 0 < lod.num_triangles < chain[index - 1].num_triangles
                or lod.num_sections != base.num_sections
                or sorted(slot for slot, n in reduced if n > 0) != expected_slots):
            raise RuntimeError(f"Invalid reduction for {name} LOD {index}: {lod}, {reduced}")
    ue.log(f"VanguardLOD {name}: {[lod.num_triangles for lod in chain]} triangles, "
           f"{base.num_sections} sections per LOD, original skeleton and material slots")
    if generated and not LIB.save_loaded_asset(mesh, False):
        raise RuntimeError(f"Failed to save {mesh.get_path_name()}")
    return True


if CONTENT.drive.upper() != "C:" or (CONTENT / DISTANCE).resolve() != CONTENT / DISTANCE:
    raise RuntimeError("Run from the C: game project with a local Distance folder")
with ROSTER.open(encoding="utf-8-sig") as stream:
    roster = {row["Subject"]: row["Mesh"].split(".")[0] for row in DictReader(stream)}
paths = [roster[s] for s in SUBJECTS]
before = source_hashes(paths)
completed = 0
failures = []
try:
    for path in paths:
        try:
            completed += int(prepare(path))
        except Exception as error:
            # In particular, small spider sections can vanish during reduction.
            # Save only verified copies. The others keep their original rig.
            failures.append(path)
            ue.log_warning(f"VanguardLOD rejected {path}: {error}")
finally:
    if before != source_hashes(paths):
        raise RuntimeError("Vanguard source packages changed during generation")
ue.log(f"VanguardLOD verified {completed} distance meshes and {len(before)} unchanged source packages")
if failures:
    raise RuntimeError(f"Could not generate {len(failures)} distance mesh(es), see VanguardLOD warnings")
