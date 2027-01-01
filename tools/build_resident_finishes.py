"""Run in UE 5.9 PythonScript with -AllowCommandletRendering and no -nullrhi.

Keep imported character, texture and material packages untouched. Both the
skin and brow sections have nonzero deltas on the Close expression rig.
"""
import unreal as ue


LIB = ue.EditorAssetLibrary
EDIT = ue.MaterialEditingLibrary
SOURCE = "/Game/LightBlade/ArtExpansion/Materials/Close"
OUTPUT = "/Game/LightBlade/World/ResidentFinishes"
ROLES = ("Smith", "Guard", "Healer", "Stablehand", "Merchant", "Wayfarer",
         "Farmer", "Innkeeper", "Elder", "Hunter")
FLAGS = (ue.MaterialUsage.MATUSAGE_SKELETAL_MESH, ue.MaterialUsage.MATUSAGE_MORPH_TARGETS)


def copy_finish(name, cls):
    source = f"{SOURCE}/{name}"
    destination = f"{OUTPUT}/{name}"
    if LIB.does_asset_exist(destination):
        output = ue.load_asset(destination)
    else:
        output = LIB.duplicate_asset(source, destination)
    if not isinstance(output, cls) or output.get_path_name().split(".")[0] != destination:
        raise RuntimeError(f"Expected an independent copy at {destination}")
    return output


def master(name):
    material = copy_finish(name, ue.Material)
    for usage in FLAGS:
        EDIT.set_base_material_usage(material, usage, True)
    EDIT.recompile_material(material)
    return material


def skin(role, parent):
    name = f"MI_Close_{role}_skin"
    instance = copy_finish(name, ue.MaterialInstanceConstant)
    EDIT.set_material_instance_parent(instance, parent)
    for usage in FLAGS:
        # Inherit the duplicate's flags even if the imported MI had overrides.
        EDIT.set_material_usage_override(instance, usage, False)
    EDIT.update_material_instance(instance)
    source = ue.load_asset(f"{SOURCE}/{name}")
    for key in ("Pattern", "Pores"):
        texture = EDIT.get_material_instance_texture_parameter_value(source, key)
        if not texture or EDIT.get_material_instance_texture_parameter_value(instance, key) != texture:
            raise RuntimeError(f"{role} lost its {key} texture")
    return instance


complexion = master("M_Complexion")
finishes = [complexion, master("M_Locks")] + [skin(role, complexion) for role in ROLES]
for asset in finishes:
    if not all(EDIT.has_material_usage(asset, usage) for usage in FLAGS):
        raise RuntimeError(f"Missing usage flags on {asset.get_path_name()}")
    if not LIB.save_loaded_asset(asset, False):
        raise RuntimeError(f"Could not save {asset.get_path_name()}")
ue.log(f"ResidentFinishes saved {len(finishes)} independent skeletal and morph materials")
