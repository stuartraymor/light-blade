"""After tools/grass_lods.py, run via UE Python commandlet with -nullrhi."""
import os
import unreal as ue
from pathlib import Path

editor = ue.get_default_object(ue.StaticMeshEditorSubsystem)
trials = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir())) / "LodTrial"
pending = []
# The low grass fans are placed at much larger XY scales than the tall stems.
presets = (("grass2", 34, .170), ("grass_dry0", 26, .116),
           ("grass0", 34, .140), ("grass1", 34, .110))
selected = set(os.environ.get("LIGHTBLADE_GRASS", "").split())
if selected.difference(row[0] for row in presets):
    raise ValueError("Unknown grass mesh")
for name, blades, cutoff in presets:
    if selected and name not in selected:
        continue
    mesh = ue.load_asset(f"/Game/LightBlade/Trial/Town/{name}/{name}/StaticMeshes/{name}")
    if (not mesh or editor.get_lod_count(mesh) not in (1, 2)
            or mesh.get_num_triangles(0) != blades * 7 or mesh.get_num_sections(0) != 1):
        raise RuntimeError(f"Unexpected source mesh: {name}")
    original = mesh.get_bounds()
    index = editor.import_lod(mesh, 1, str(trials / (name + ".glb")))
    if (index != 1 or mesh.get_num_triangles(1) != blades * 3
            or mesh.get_num_sections(1) != 1 or len(mesh.get_editor_property("static_materials")) != 1):
        raise RuntimeError(f"Unexpected grass LOD layout: {name}")
    bounds = mesh.get_bounds()
    if any(abs(getattr(a, axis) - getattr(b, axis)) > .01
           for a, b in ((bounds.origin, original.origin), (bounds.box_extent, original.box_extent))
           for axis in "xyz"):
        raise RuntimeError(f"Grass bounds changed: {name}")
    if not editor.set_lod_screen_sizes(mesh, [1., cutoff]):
        raise RuntimeError(f"Cannot set grass screen sizes: {name}")
    pending.append(mesh)

for mesh in pending:
    if not ue.EditorAssetLibrary.save_loaded_asset(mesh, False):
        raise RuntimeError(f"Failed saving {mesh.get_name()}")
    ue.log(f"BladeLOD {mesh.get_name()} {editor.get_lod_screen_sizes(mesh)}")
