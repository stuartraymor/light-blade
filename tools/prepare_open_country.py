"""Let the Sunfield granite be drawn in batches, for World/DBOpenCountry.cpp. Close the game first."""
import unreal as u

ROOT = "/Game/LightBlade/ArtExpansion/Grasslands/Sunfield/Sunfield/Materials/"
stone = u.load_asset(ROOT + "Sunfield_Granite")
if not stone:
    raise RuntimeError("Sunfield_Granite is missing")
parent = stone.get_base_material()
if not parent.get_editor_property("used_with_instanced_static_meshes"):
    parent.modify()
    parent.set_editor_property("used_with_instanced_static_meshes", True)
    u.MaterialEditingLibrary.recompile_material(parent)
    if not u.EditorAssetLibrary.save_loaded_asset(parent, only_if_is_dirty=False):
        raise RuntimeError("Could not save " + parent.get_path_name())
if not parent.get_editor_property("used_with_instanced_static_meshes"):
    raise RuntimeError("The batch setting did not stay on " + parent.get_path_name())
u.log("Open country: granite ready, parent " + parent.get_path_name())
