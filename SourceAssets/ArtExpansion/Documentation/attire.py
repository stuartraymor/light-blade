"""Create UE close-view skin, hair and cloth masters plus individual dyes."""
import unreal as u,json,struct
from pathlib import Path
root='/Game/LightBlade/ArtExpansion'
src=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'SourceAssets/ArtExpansion'
lib=u.EditorAssetLibrary
edit=u.MaterialEditingLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
dest=root+'/Materials/Close'
def get(name,cls,factory):
 p=dest+'/'+name
 return u.load_asset(p) if lib.does_asset_exist(p) else tools.create_asset(name,dest,cls,factory())
def tile(name,is_normal):
 folder=root+'/Textures/Attire'
 if not lib.does_asset_exist(folder+'/'+name):
  t=u.AssetImportTask()
  t.filename=str(src/'Textures/Attire'/(name+'.png'))
  t.destination_path=folder
  t.automated=t.save=True
  tools.import_asset_tasks([t])
 tex=u.load_asset(folder+'/'+name)
 tex.set_editor_property('srgb',False)
 tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_NORMALMAP if is_normal else u.TextureCompressionSettings.TC_MASKS)
 lib.save_loaded_asset(tex)
 return tex
def node(kind,x,y,**kw):
 a=edit.create_material_expression(m,getattr(u,'MaterialExpression'+kind),x,y)
 for k,v in kw.items():a.set_editor_property(k,v)
 return a
def line(a,b,pin,out=''):
 assert edit.connect_material_expressions(a,out,b,pin),pin
def product(a,b,x,y,out='',second=''):
 n=node('Multiply',x,y)
 line(a,n,'A',out)
 if isinstance(b,float):n.set_editor_property('const_b',b)
 else:line(b,n,'B',second)
 return n
def prop(n,p,out=''):assert edit.connect_material_property(n,out,getattr(u.MaterialProperty,'MP_'+p))
def sample(key,texture,y,kind='COLOR'):
 return node('TextureSampleParameter2D',-1440,y,parameter_name=key,texture=texture,sampler_type=getattr(u.MaterialSamplerType,'SAMPLERTYPE_'+kind))
def master(label,diffuse=None,normal=None):
 global m
 m=get('M_'+label,u.Material,u.MaterialFactoryNew)
 edit.delete_all_material_expressions(m)
 m.set_editor_property('two_sided',True)
 v=node('VertexColor',-980,-360)
 if label=='Locks':
  prop(v,'BASE_COLOR')
  prop(node('Constant',-310,90,r=.71),'ROUGHNESS')
  prop(node('Constant',-310,230,r=.21),'SPECULAR')
 else:
  color=sample('Pattern',diffuse,-140)
  dye=node('VectorParameter',-1030,-600,parameter_name='Dye',default_value=u.LinearColor(1,1,1,1))
  base=product(product(color,dye,-870,-110,'RGB'),v,-645,-122)
  if label=='Complexion':
   m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_PREINTEGRATED_SKIN)
   prop(base,'BASE_COLOR')
   sub=node('Constant3Vector',-760,460,constant=u.LinearColor(.46,.142,.074,1))
   prop(product(base,sub,-436,489),'SUBSURFACE_COLOR')
   prop(node('Constant',-394,351,r=.51),'OPACITY')
   prop(node('Constant',-400,90,r=.57),'ROUGHNESS')
   prop(node('Constant',-380,201,r=.32),'SPECULAR')
   prop(sample('Pores',normal,810,'NORMAL'),'NORMAL','RGB')
  else:
   leather=label=='TackLeather'
   uv=node('TextureCoordinate',-1950,583,u_tiling=5.55 if leather else 4.08,v_tiling=5.55 if leather else 4.08)
   masks=node('TextureSample',-1330,490,texture=tile(label+'_1K_RTW',False),sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
   n=node('TextureSample',-1370,896,texture=tile(label+'_1K_N_DX',True),sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
   for item in (n,masks):line(uv,item,'UVs')
   linebase=product(masks,1.6,-936,320,'G')
   offset=node('Add',-683,242,const_b=.22)
   line(linebase,offset,'A')
   prop(product(base,offset,-405,-27),'BASE_COLOR')
   prop(masks,'ROUGHNESS','R')
   prop(n,'NORMAL','RGB')
   prop(node('Constant',-352,167,r=.29 if leather else .18),'SPECULAR')
 edit.set_material_usage(m,u.MaterialUsage.MATUSAGE_SKELETAL_MESH)
 edit.recompile_material(m)
 lib.save_loaded_asset(m)
 return m
def texture(folder,name):
 p=folder+'/Textures/'+name
 assert lib.does_asset_exist(p),p
 tex=u.load_asset(p)
 is_normal=name.endswith('_Dermis')
 tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_NORMALMAP if is_normal else u.TextureCompressionSettings.TC_DEFAULT)
 tex.set_editor_property('srgb',not is_normal)
 lib.save_loaded_asset(tex)
 return tex
def build():
 hair=master('Locks')
 masters={}
 for f in sorted((src/'Characters/Cast').glob('*.glb'))+sorted((src/'Characters/Close').glob('*.glb')):
  with f.open('rb') as fh:
   hdr=fh.read(20)
   g=json.loads(fh.read(int.from_bytes(hdr[12:16],'little')))
  role=f.stem.replace('MasterClose','').replace('TrailClose','').replace('MasterTailored','').replace('TrailTailored','')
  folder=root+'/Characters/'+f.parent.name+'/'+f.stem+'/'+f.stem
  materials={x['name']:x['pbrMetallicRoughness'] for x in g['materials']}
  a=u.load_asset(folder+'/SkeletalMeshes/'+f.stem)
  slots=a.get_editor_property('materials')
  for slot in slots:
   key=str(slot.material_slot_name)
   if key=='brows':
    slot.set_editor_property('material_interface',hair)
    continue
   if key not in materials:continue
   info=materials[key]
   if 'baseColorTexture' not in info:continue
   idx=info['baseColorTexture']['index']
   name=g['images'][g['textures'][idx]['source']]['name']
   label={'fabric_leather_02_diff':'TackLeather','rough_linen_diff':'StormCanvas'}.get(name)
   if key=='skin':label='Complexion'
   if not label:continue
   tex=texture(folder,name)
   pore=texture(folder,role+'_Dermis') if label=='Complexion' else None
   if label not in masters:masters[label]=master(label,tex,pore)
   inst=get('MI_'+('Close_' if f.parent.name=='Close' else '')+role+'_'+key,u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew)
   edit.set_material_instance_parent(inst,masters[label])
   edit.set_material_instance_texture_parameter_value(inst,'Pattern',tex)
   if pore:edit.set_material_instance_texture_parameter_value(inst,'Pores',pore)
   edit.set_material_instance_vector_parameter_value(inst,'Dye',u.LinearColor(*info.get('baseColorFactor',[1,1,1,1])))
   edit.update_material_instance(inst)
   lib.save_loaded_asset(inst)
   slot.set_editor_property('material_interface',inst)
  a.set_editor_property('materials',slots)
  lib.save_loaded_asset(a)
  u.log('DETAIL_BOUND '+role)
build()
