"""Generate distance meshes without resaving any imported source packages.

Run with UE PythonScript, -nullrhi and no other project editor open.
Only /Game/LightBlade/World/Distance is an output of this script.
"""
import unreal as ue


LIB = ue.EditorAssetLibrary
EDITOR = ue.get_default_object(ue.StaticMeshEditorSubsystem)
MODELS = "/Game/LightBlade/Models"
DISTANCE = "/Game/LightBlade/World/Distance"

# (screen diameter, triangle fraction). Preserve the full crown and moss
# contours up close. Thin leaf cards need gentler reduction than solid rock.
ROCK = ((1., 1.), (.21, .44), (.085, .16))
TREE = ((1., 1.), (.25, .72), (.105, .48))
RECIPES = {"boulder_01": ROCK, "rock_moss_set_01": ROCK, "rock_moss_set_02": ROCK}
RECIPES.update({f"{kind}{n}": TREE for kind in ("oak", "fir") for n in range(3)})


def reduce_mesh(name, recipe):
    source_path = f"{MODELS}/{name}"
    destination = f"{DISTANCE}/{name}"
    source = ue.load_asset(source_path)
    if not source or EDITOR.get_lod_count(source) != 1:
        raise RuntimeError(f"Expected an unmodified single LOD mesh at {source_path}")
    options = ue.StaticMeshReductionOptions()
    options.set_editor_property("auto_compute_lod_screen_size", False)
    levels = []
    for screen, fraction in recipe:
        level = ue.StaticMeshReductionSettings()
        level.set_editor_property("percent_triangles", fraction)
        level.set_editor_property("screen_size", screen)
        levels.append(level)
    options.set_editor_property("reduction_settings", levels)
    if LIB.does_asset_exist(destination):
        mesh = ue.load_asset(destination)
    else:
        mesh = LIB.duplicate_asset(source_path, destination)
    if not mesh or mesh == source or mesh.get_num_triangles(0) != source.get_num_triangles(0):
        raise RuntimeError(f"Unexpected output mesh for {name}")
    EDITOR.set_lods(mesh, options)
    sizes = [s for s, _ in recipe]
    if EDITOR.get_lod_count(mesh) != len(recipe) or not EDITOR.set_lod_screen_sizes(mesh, sizes):
        raise RuntimeError(f"Could not configure levels for {name}")
    counts = [mesh.get_num_triangles(i) for i in range(len(recipe))]
    sections = [mesh.get_num_sections(i) for i in range(len(recipe))]
    ue.log(f"LandscapeLOD {name}: {counts} triangles, {sections} sections")
    if not counts[0] == source.get_num_triangles(0) > counts[1] > counts[2] > 0:
        raise RuntimeError(f"Reduction failed for {name}")
    if any(n != source.get_num_sections(0) for n in sections):
        raise RuntimeError(f"Missing material sections on {name}")
    if any(mesh.get_material(i) != source.get_material(i) for i in range(source.get_num_sections(0))):
        raise RuntimeError(f"Material slots changed on {name}")
    return mesh


pending = [reduce_mesh(name, recipe) for name, recipe in RECIPES.items()]
for asset in pending:
    if not LIB.save_loaded_asset(asset, False):
        raise RuntimeError(f"Failed to save {asset.get_path_name()}")
ue.log(f"LandscapeLOD saved {len(pending)} meshes")
