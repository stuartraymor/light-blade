"""Run after finish_art.py with rendering enabled."""
import unreal as u
from pathlib import Path
lib=u.EditorAssetLibrary
root='/Game/LightBlade/ArtExpansion'
tools=u.AssetToolsHelpers.get_asset_tools()
edit=u.MaterialEditingLibrary
def texture(k,mode):
 name='T_SF_Blade_'+k+'_1K'
 dest=root+'/Textures'
 if not lib.does_asset_exist(dest+'/'+name):
  t=u.AssetImportTask()
  t.filename=str(Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'SourceAssets/ArtExpansion/Textures/Sunfield/1K'/(name+'.png'))
  t.destination_path=dest;t.automated=t.save=True
  tools.import_asset_tasks([t])
 a=u.load_asset(dest+'/'+name)
 a.set_editor_property('srgb',False)
 a.set_editor_property('compression_settings',mode)
 for key in ('address_x','address_y'):a.set_editor_property(key,u.TextureAddress.TA_CLAMP)
 lib.save_loaded_asset(a)
 return a
mask=texture('Masks',u.TextureCompressionSettings.TC_MASKS)
normal=texture('N',u.TextureCompressionSettings.TC_NORMALMAP)
d=root+'/Materials/'
m=u.load_asset(d+'M_Blade') if lib.does_asset_exist(d+'M_Blade') else lib.duplicate_asset(d+'M_Sunfield',d+'M_Blade')
def node(kind,x,y,**kwargs):
 n=edit.create_material_expression(m,getattr(u,'MaterialExpression'+kind),x,y)
 for k,v in kwargs.items():n.set_editor_property(k,v)
 return n
if not lib.does_asset_exist(d+'MI_Blade'):
 sample=node('TextureSample',-1360,-620,texture=mask,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
 nm=node('TextureSample',-460,-740,texture=normal,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
 color=node('VertexColor',-1340,-830)
 mod=node('Multiply',-1010,-580)
 trans=node('Multiply',-760,-390)
 for a,b,pin,outpin in [(sample,mod,'A','R'),(color,mod,'B',''),(sample,trans,'A','B'),(mod,trans,'B','')]:
  assert edit.connect_material_expressions(a,outpin,b,pin)
 for a,p,o in [(mod,'BASE_COLOR',''),(trans,'SUBSURFACE_COLOR',''),(sample,'ROUGHNESS','G'),(nm,'NORMAL','RGB')]:
  assert edit.connect_material_property(a,o,getattr(u.MaterialProperty,'MP_'+p))
 # Keep the original inexpensive parent for all other plants.
 blade=m
 assert blade
 edit.recompile_material(blade);lib.save_loaded_asset(blade)
 inst=tools.create_asset('MI_Blade',d[:-1],u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew())
 edit.set_material_instance_parent(inst,blade);edit.update_material_instance(inst);lib.save_loaded_asset(inst)
mi=u.load_asset(d+'MI_Blade')
for path in lib.list_assets(root+'/Grasslands'):
 if '/StaticMeshes/' in path and path.endswith(('_Near','_Far')):
  mesh=u.load_asset(path);mesh.set_material(0,mi);lib.save_loaded_asset(mesh)
