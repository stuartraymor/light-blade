"""Run with UnrealEditor-Cmd -run=pythonscript -nullrhi after importing creatures."""
import unreal as ue

editor = ue.get_editor_subsystem(ue.SkeletalMeshEditorSubsystem)
list_levels = getattr(editor, "list_lo_ds", None) or editor.list_lods

# The default reduction drops small spider material sections. Only use
# this recipe for models verified to retain all their sections.
for name in ("ghoul_wolf",):
    path = f"/Game/LightBlade/Trial/Creatures/{name}/{name}/SkeletalMeshes/{name}"
    mesh = ue.load_asset(path)
    original = list_levels(mesh)
    base = original[0]
    if len(original) == 1:
        if not editor.regenerate_lod(mesh, 3, False, False):
            raise RuntimeError(f"Reduction failed for {name}")
    levels = list_levels(mesh)
    assert len(levels) == 3 and levels[0].num_triangles == base.num_triangles
    for index, threshold in ((1, .34), (2, .17)):
        level = levels[index]
        assert level.is_generated and level.num_sections == base.num_sections, name
        assert 0 < level.num_triangles < levels[index-1].num_triangles
        # Preserve the imported mesh at fighting distance. Keep bones and
        # slot order for poseable rigs, painted eye glints and fur trims.
        editor.set_lod_properties(mesh, index, {
            "ScreenSize": f"(Default={threshold:.6f})", "LODHysteresis": "0.025000"
        })
    result = list_levels(mesh)
    assert abs(result[1].screen_size-.34)<.001 and abs(result[2].screen_size-.17)<.001
    ue.log(f"BladeLOD {name} {result}")
    if not ue.EditorAssetLibrary.save_loaded_asset(mesh, False):
        raise RuntimeError(f"Could not save {name}")
