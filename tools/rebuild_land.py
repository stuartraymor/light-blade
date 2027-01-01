"""Put the new height.png under the playable level. Run through build-land.bat with Unreal closed.
Two steps, chosen by LIGHTBLADE_LAND: 'masks' brings the ground masks in again; 'level' swaps the landscape in Frontier.
The level is copied to Saved/Backup/land first. Everything else in the level stays as it is."""
from pathlib import Path
import os
import shutil
import unreal as u

PROJECT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
WORLD = PROJECT / "SourceAssets/world"
MASKS = "/Game/LightBlade/Trial/Masks"                                      # build_frontier.py reads them there
LEVEL = "/Game/LightBlade/World/Frontier"
lib = u.EditorAssetLibrary


def masks():
    for name in ("DryGrass", "ForestFloor", "Farmland", "Rock", "Snow", "RiverBed", "Sand", "Road"):
        path = f"{MASKS}/mask_{name}"
        if not lib.does_asset_exist(path):
            raise RuntimeError("Missing " + path)
        task = u.AssetImportTask()
        task.filename = str(WORLD / f"mask_{name}.png")
        task.destination_path = MASKS
        task.automated = task.replace_existing = True
        u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        found = u.load_asset(path)
        found.set_editor_property("srgb", False)
        found.set_editor_property("compression_settings", u.TextureCompressionSettings.TC_MASKS)
        if not lib.save_loaded_asset(found, False):
            raise RuntimeError("Cannot save " + path)
    u.log("Land masks ready")


def level():
    source = PROJECT / "Content/LightBlade/World"
    keep = PROJECT / "Saved/Backup/land"
    keep.mkdir(parents=True, exist_ok=True)
    for file in source.glob("Frontier*.u*"):
        if not (keep / file.name).exists():
            shutil.copy2(file, keep / file.name)
    levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
    actors = u.get_editor_subsystem(u.EditorActorSubsystem)
    if not levels.load_level(LEVEL):
        raise RuntimeError("Cannot open " + LEVEL)
    world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
    lands = lambda: [a for a in actors.get_all_level_actors() if isinstance(a, u.Landscape)]
    old = lands()
    if len(old) != 1:
        raise RuntimeError(f"Expected one landscape, found {len(old)}")
    old = old[0]
    ground = u.load_asset("/Game/LightBlade/World/M_Wilds")
    if not u.DBTrialMode.build_terrain(world, ground):
        raise RuntimeError("The landscape could not be built from height.png")
    new = [a for a in lands() if a != old]
    if len(new) != 1:
        raise RuntimeError("The new landscape did not appear")
    new = new[0]
    for p in ("lod_distribution_setting", "lod0_distribution_setting", "lod0_screen_size", "component_screen_size_to_use_sub_sections", "max_lod_level", "cast_shadow",
              "cast_far_shadow", "cast_dynamic_shadow", "affect_distance_field_lighting", "affect_dynamic_indirect_lighting", "lighting_channels", "static_lighting_resolution",
              "enable_nanite", "tags", "landscape_hole_material", "receives_decals", "shadow_cache_invalidation_behavior", "world_position_offset_disable_distance"):
        try:
            value = old.get_editor_property(p)
            if new.get_editor_property(p) != value:
                new.set_editor_property(p, value)
                u.log(f"Land setting kept: {p}")
        except Exception as why:                                          # not every engine version has every setting
            u.log(f"Land setting skipped: {p} ({why})")
    label, folder = old.get_actor_label(), old.get_folder_path()
    if (old.get_actor_location() - new.get_actor_location()).length() > 1. or (old.get_actor_scale3d() - new.get_actor_scale3d()).length() > .01:
        raise RuntimeError("The old landscape stands somewhere else: " + str(old.get_actor_transform()))
    if not actors.destroy_actor(old):
        raise RuntimeError("The old landscape could not be removed")
    new.set_actor_label(label)
    new.set_folder_path(folder)
    if len(lands()) != 1 or not levels.save_current_level():
        raise RuntimeError("Cannot save the level")
    u.log("Land ready: one landscape in Frontier")


{"masks": masks, "level": level}[os.environ.get("LIGHTBLADE_LAND", "")]()
