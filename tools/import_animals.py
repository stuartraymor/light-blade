"""Import the sculpted wild animals and add two lighter levels of detail. 
Run via UnrealEditor-Cmd -run=pythonscript -script=<this file> -AllowCommandletRendering, with the project's tools folder in place.
Models are read from SourceAssets/samples/animals, or from Saved/Incoming/animals when they are not there. Start the game with -OldAnimals to compare with the simple shapes."""
import sys
from pathlib import Path
import unreal as u
project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
sys.path.insert(0, str(project / "tools"))
from import_trial import bring, lib

levels = u.get_editor_subsystem(u.SkeletalMeshEditorSubsystem)
listed = getattr(levels, "list_lo_ds", None) or levels.list_lods
for name in ("stag", "hind", "fox", "coyote", "hare", "squirrel"):
    # import_trial joins this onto SourceAssets/samples and adds .glb
    kept = (project / "SourceAssets/samples/animals" / f"{name}.glb").exists()
    mesh = bring(f"Animals/{name}", f"animals/{name}" if kept else f"../../Saved/Incoming/animals/{name}", u.SkeletalMesh)
    wanted = f"/Game/LightBlade/Trial/Animals/{name}/{name}/SkeletalMeshes/{name}"
    if not mesh.get_path_name().startswith(wanted):
        raise RuntimeError(f"{name} landed at {mesh.get_path_name()}, the game looks in {wanted}")
    if len(listed(mesh)) == 1 and not levels.regenerate_lod(mesh, 3, False, False):
        raise RuntimeError(f"Reduction failed for {name}")
    for index, size in ((1, .30), (2, .12)):
        levels.set_lod_properties(mesh, index, {"ScreenSize": f"(Default={size:.6f})", "LODHysteresis": "0.025000"})
    lib.save_loaded_asset(mesh, False)
    u.log(f"Animals {name} " + " / ".join(str(l.num_triangles) for l in listed(mesh)))
