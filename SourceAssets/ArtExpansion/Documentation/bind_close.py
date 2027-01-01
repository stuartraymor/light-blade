"""Persist material assignments on imported local instances across editor restarts."""
from pathlib import Path
import unreal as u
lib=u.EditorAssetLibrary
edit=u.MaterialEditingLibrary
base='/Game/LightBlade/ArtExpansion'
source=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'SourceAssets/ArtExpansion/Characters'
for group,suffix in [('Cast','Tailored'),('Close','Close')]:
 for f in sorted((source/group).glob('*.glb')):
  role=f.stem.replace('Master'+suffix,'').replace('Trail'+suffix,'')
  folder=base+'/Characters/'+group+'/'+f.stem+'/'+f.stem+'/Materials'
  count=0
  for path in lib.list_assets(folder):
   key=path.split('.')[-1]
   label='M_Locks' if key=='brows' else 'MI_'+('Close_' if group=='Close' else '')+role+'_'+key
   target=base+'/Materials/Close/'+label
   if not lib.does_asset_exist(target):continue
   local=u.load_asset(path)
   assert isinstance(local,u.MaterialInstanceConstant),path
   parent=u.load_asset(target)
   edit.set_material_instance_parent(local,parent)
   edit.update_material_instance(local)
   assert lib.save_loaded_asset(local,False),path
   assert local.get_editor_property('parent')==parent
   count+=1
  u.log('BOUND_LOCAL '+f.stem+' '+str(count))
  assert count>=3,f.stem
