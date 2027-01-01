"""The town's glowing panes, lanterns and coals are drawn as instances. A packed game cannot add that setting by itself."""
import unreal as ue

EDIT = ue.MaterialEditingLibrary
for name in ("M_Window", "M_Lantern", "M_Ember"):
    path = "/Game/LightBlade/Trial/Wardrobe/" + name
    material = ue.load_asset(path)
    assert isinstance(material, ue.Material), path + " is " + str(type(material))
    material.modify()
    material.set_editor_property("used_with_instanced_static_meshes", True)
    EDIT.recompile_material(material)
    assert ue.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False), path
    assert material.get_editor_property("used_with_instanced_static_meshes")
    ue.log("LAMP MATERIAL SAVED " + path)
ue.log("LAMP MATERIALS DONE")
