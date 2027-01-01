"""Import the redesigned monsters with their own textures, then add two lighter levels of detail.
Run via UnrealEditor-Cmd -run=pythonscript -script=tools/import_monsters2.py -AllowCommandletRendering.
Models live in SourceAssets/samples/monsters2. The older bodies are left alone; start the game with -OldMonsters to compare."""
import sys
from pathlib import Path
import unreal as u
project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
sys.path.insert(0, str(project / "tools"))
from import_trial import bring, lib

levels = u.get_editor_subsystem(u.SkeletalMeshEditorSubsystem)
listed = getattr(levels, "list_lo_ds", None) or levels.list_lods
# No species uses these yet, so they stay out to save disk and memory.
unused = {"bark_constrictor", "nightscale_serpent", "venom_viper", "mire_hydra"}
# The game runs with about 1 GB of memory to spare on the small PC it was made on and at
# 1280 x 720. The files hold 4096 px textures; raise this on a stronger one.
texture_size = 2048
for model in sorted((project / "SourceAssets/samples/monsters2").glob("*.glb")):
    name = model.stem
    if name in unused:
        continue
    mesh = bring(f"Monsters2/{name}", f"monsters2/{name}", u.SkeletalMesh)
    wanted = f"/Game/LightBlade/Trial/Monsters2/{name}/{name}/SkeletalMeshes/{name}"
    if not mesh.get_path_name().startswith(wanted):
        raise RuntimeError(f"{name} landed at {mesh.get_path_name()}, the game looks in {wanted}")
    if len(listed(mesh)) == 1 and not levels.regenerate_lod(mesh, 3, False, False):
        raise RuntimeError(f"Reduction failed for {name}")
    for index, size in ((1, .20), (2, .08)):
        levels.set_lod_properties(mesh, index, {"ScreenSize": f"(Default={size:.6f})", "LODHysteresis": "0.025000"})
    lib.save_loaded_asset(mesh, False)
    for path in lib.list_assets(f"/Game/LightBlade/Trial/Monsters2/{name}", recursive=True):
        texture = lib.load_asset(path)
        if isinstance(texture, u.Texture2D):
            texture.set_editor_property("max_texture_size", texture_size)
            lib.save_loaded_asset(texture, False)
    u.log(f"Monsters2 {name} " + " / ".join(str(l.num_triangles) for l in listed(mesh)))
