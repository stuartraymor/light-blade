"""Restore Sunfield wind assignments after a mesh-only refresh. Requires finish_art first."""
import unreal as u
root='/Game/LightBlade/ArtExpansion'
lib=u.EditorAssetLibrary
for path in lib.list_assets(root+'/Grasslands'):
 if '/StaticMeshes/' in path:
  mesh=u.load_asset(path)
  if str(mesh.get_editor_property('static_materials')[0].material_slot_name)=='Sunfield_Botanical':
   mesh.set_material(0,u.load_asset(root+'/Materials/MI_Sunfield_High'))
   lib.save_loaded_asset(mesh)
