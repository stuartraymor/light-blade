"""Migrate the copied project's asset root and verify its map in Unreal Editor."""
import unreal

OLD_ROOT = "/Game/DarkBlade"
NEW_ROOT = "/Game/LightBlade"
assets = unreal.EditorAssetLibrary

if assets.does_directory_exist(OLD_ROOT):
    if assets.does_directory_exist(NEW_ROOT):
        raise RuntimeError("Both old and new asset roots exist; refusing to merge them")
    unreal.log("Light Blade: moving %s to %s" % (OLD_ROOT, NEW_ROOT))
    if not assets.rename_directory(OLD_ROOT, NEW_ROOT):
        raise RuntimeError("Unreal could not rename the asset root")

required = [
    NEW_ROOT + "/Maps/Path",
    NEW_ROOT + "/Models/head",
    NEW_ROOT + "/Models/body",
    NEW_ROOT + "/Models/sword",
]
missing = [path for path in required if not assets.does_asset_exist(path)]
if missing:
    raise RuntimeError("Missing Light Blade assets: %s" % missing)

if not assets.save_directory(NEW_ROOT, only_if_is_dirty=False):
    raise RuntimeError("Unreal could not save the migrated assets")

if not unreal.EditorLoadingAndSavingUtils.load_map(NEW_ROOT + "/Maps/Path"):
    raise RuntimeError("The Light Blade map did not load")

unreal.log("LIGHTBLADE_MIGRATION_OK: map and required assets loaded")
