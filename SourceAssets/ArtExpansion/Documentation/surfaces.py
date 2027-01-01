"""Local, editable detail material for Light Blade foreground creatures. UE Python."""
import unreal as u,os,json
from pathlib import Path
lib=u.EditorAssetLibrary
edit=u.MaterialEditingLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
root='/Game/LightBlade/ArtExpansion'
base=root+'/Materials/Creatures'
folder=root+'/Textures/CreatureDetail'
src=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'SourceAssets/ArtExpansion'
def get(name,cls,factory):
 p=base+'/'+name
 return u.load_asset(p) if lib.does_asset_exist(p) else tools.create_asset(name,base,cls,factory())
def read(p,mode):
 tex=u.load_asset(p)
 assert tex,p
 setting=getattr(u.TextureCompressionSettings,'TC_'+mode)
 if tex.get_editor_property('compression_settings')!=setting or tex.get_editor_property('srgb')!=(mode=='DEFAULT'):
  tex.set_editor_property('compression_settings',setting)
  tex.set_editor_property('srgb',mode=='DEFAULT')
  lib.save_loaded_asset(tex,False)
 return tex
def tile(label,kind):
 name='T_'+label+'_'+kind
 path=folder+'/'+name
 if not lib.does_asset_exist(path):
  task=u.AssetImportTask()
  task.filename=str(src/'Textures/CreatureDetail'/(name+'.png'))
  task.automated=task.save=True
  task.destination_path=folder
  tools.import_asset_tasks([task])
 return read(path,'MASKS' if kind=='CRD' else 'NORMALMAP')
maps={k:(tile(k,'N'),tile(k,'CRD')) for k in ('Hide','Bone','Carapace','Bark')}
def node(kind,x,y,**kw):
 a=edit.create_material_expression(m,getattr(u,'MaterialExpression'+kind),x,y)
 for k,v in kw.items():a.set_editor_property(k,v)
 return a
def link(x,y,pin,out=''):
 assert edit.connect_material_expressions(x,out,y,pin),(pin,out)
def op(kind,x,y,a,b,first='',second=''):
 obj=node(kind,x,y)
 link(a,obj,'A',first)
 if isinstance(b,float):obj.set_editor_property('const_b',b)
 else:link(b,obj,'B',second)
 return obj
def mul(*args):return op('Multiply',*args)
def prop(a,p,out=''):assert edit.connect_material_property(a,out,getattr(u.MaterialProperty,'MP_'+p)),p
def tex(x,y,key,t,mode):
 return node('TextureSampleParameter2D',x,y,parameter_name=key,texture=t,sampler_type=getattr(u.MaterialSamplerType,'SAMPLERTYPE_'+mode))
def scalar(x,y,key,val):
 return node('ScalarParameter',x,y,parameter_name=key,default_value=val)
def build(original,normal):
 global m
 m=get('M_BestiaryDetail',u.Material,u.MaterialFactoryNew)
 edit.delete_all_material_expressions(m)
 m.set_editor_property('two_sided',True)
 uv=node('TextureCoordinate',-2170,257)
 tiled=mul(-1890,265,uv,scalar(-2200,474,'Frequency',3.5))
 masks=tex(-1620,153,'Porosity',maps['Hide'][1],'MASKS')
 bumps=tex(-1620,858,'Grain',maps['Hide'][0],'NORMAL')
 for n in [masks,bumps]:link(tiled,n,'UVs')
 body=tex(-1590,-537,'Pigment',original,'COLOR')
 large=tex(-1600,1328,'Form',normal,'NORMAL')
 v=node('VertexColor',-1560,-798)
 pig=mul(-1170,-589,body,v,'RGB')
 cavity=op('Add',-1010,63,mul(-1289,74,masks,.48,'R'),.52)
 grain=op('Add',-1010,-184,mul(-1292,-154,masks,.81,'B'),.52)
 prop(mul(-302,-396,mul(-800,-543,pig,grain),cavity),'BASE_COLOR')
 prop(mul(-439,54,masks,scalar(-810,173,'Reflection',.4),'R'),'SPECULAR')
 prop(mul(-456,379,masks,scalar(-865,481,'Dryness',1.),'G'),'ROUGHNESS')
 prop(masks,'AMBIENT_OCCLUSION','R')
 flat=node('Constant3Vector',-1630,1177,constant=u.LinearColor(0,0,1,0))
 delta=op('Subtract',-1210,934,bumps,flat,'RGB')
 scaled=mul(-936,950,delta,scalar(-1186,750,'Relief',.53))
 combined=op('Add',-579,1008,large,scaled,'RGB')
 norm=node('Normalize',-299,951)
 link(combined,norm,'')
 prop(norm,'NORMAL')
 edit.set_material_usage(m,u.MaterialUsage.MATUSAGE_SKELETAL_MESH)
 edit.recompile_material(m)
 lib.save_loaded_asset(m,False)
 return m
master=u.load_asset(base+'/M_BestiaryDetail') if os.getenv('ART_SET','').startswith('Fourth') and lib.does_asset_exist(base+'/M_BestiaryDetail') else None
for f in sorted((src/'Creatures').glob('*/*.glb')):
 if f.stem not in os.environ['ART_NAMES'].split(','):continue
 bundle=root+'/Creatures/'+f.parent.name+'/'+f.stem+'/'+f.stem
 prefix=bundle+'/Textures/T_'+f.stem[3:]+'_'
 def lookup(group,expected,ending):
  if lib.does_asset_exist(expected):return expected
  return next((x.split('.')[0] for x in lib.list_assets(bundle+'/'+group) if x.split('.')[0].endswith(ending)),expected)
 if not lib.does_asset_exist(lookup('Textures',prefix+'Hide','_Hide')):
  u.log_warning('SURFACE_NO_MAP '+prefix);continue
 original=read(lookup('Textures',prefix+'Hide','_Hide'),'DEFAULT');normal=read(lookup('Textures',prefix+'Normal','_Normal'),'NORMALMAP')
 if master is None:master=build(original,normal)
 for role in ['hide','bone']:
  path=bundle+'/Materials/M_'+f.stem[3:]+'_'+role
  path=lookup('Materials',path,'_'+role)
  if not lib.does_asset_exist(path):continue
  local=u.load_asset(path)
  cat='Bone' if role=='bone' else 'Hide'
  if cat=='Hide' and f.parent.name=='Colony':cat='Bark' if ('Spriggan' in f.name or 'Golem' in f.name) else 'Carapace'
  if cat=='Hide' and f.parent.name=='Wyrms' and not any(x in f.name for x in ['Demon','Chimera']):cat='Carapace'
  settings={'Hide':(3.7,.41,.94,.58),'Bone':(3.15,.37,.95,.66),'Bark':(2.13,.32,1.01,.79),'Carapace':(3.22,.46,.92,.47)}[cat]
  edit.set_material_instance_parent(local,master)
  for key,texture in zip(['Pigment','Form','Grain','Porosity'],[original,normal,*maps[cat]]):
   edit.set_material_instance_texture_parameter_value(local,key,texture)
  for key,value in zip(['Frequency','Reflection','Dryness','Relief'],settings):
   edit.set_material_instance_scalar_parameter_value(local,key,value)
  edit.update_material_instance(local)
  assert lib.save_loaded_asset(local,False)
  assert local.get_editor_property('parent')==master
  u.log('CREATURE_DETAIL '+f.stem+' '+role+' '+cat)

