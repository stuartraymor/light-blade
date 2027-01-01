"""Run after import in the separate art project. Generate shared foliage materials and wind instances."""
import unreal as u
root='/Game/LightBlade/ArtExpansion'
lib=u.EditorAssetLibrary
edit=u.MaterialEditingLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
def create(n,cls,factory):
 d=root+'/Materials'
 return u.load_asset(d+'/'+n) if lib.does_asset_exist(d+'/'+n) else tools.create_asset(n,d,cls,factory())
def foliage(name,texture=None):
 m=create('M_'+name,u.Material,u.MaterialFactoryNew)
 edit.delete_all_material_expressions(m)
 def node(t,x,y,**kw):
  a=edit.create_material_expression(m,getattr(u,'MaterialExpression'+t),x,y)
  for k,v in kw.items():a.set_editor_property(k,v)
  return a
 def wire(a,b,pin='',output=''):
  assert edit.connect_material_expressions(a,output,b,pin),pin
 def prop(a,p,out=''):
  assert edit.connect_material_property(a,out,getattr(u.MaterialProperty,'MP_'+p)),p
 m.set_editor_property('two_sided',True)
 m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
 c=node('VertexColor',-1300,0);base=c
 if texture:
  m.set_editor_property('blend_mode',u.BlendMode.BLEND_MASKED)
  m.set_editor_property('opacity_mask_clip_value',.32)
  tex=node('TextureSample',-1300,-420,texture=u.load_asset(texture))
  base=node('Multiply',-920,-220)
  wire(tex,base,'A','RGB');wire(c,base,'B');prop(tex,'OPACITY_MASK','A')
 prop(base,'BASE_COLOR')
 sub=node('Multiply',-550,120,const_b=.48);wire(base,sub,'A');prop(sub,'SUBSURFACE_COLOR')
 prop(node('Constant',-390,-110,r=.76),'ROUGHNESS')
 pos=node('WorldPosition',-1850,540)
 dot=node('DotProduct',-1460,530)
 wire(pos,dot,'A');wire(node('Constant3Vector',-1800,760,constant=u.LinearColor(.002,.0013,.0004,1)),dot,'B')
 t=node('Multiply',-1450,980,const_b=.34);wire(node('Time',-1770,1010),t,'A')
 phase=node('Add',-1230,690);wire(dot,phase,'A');wire(t,phase,'B')
 wave=node('Sine',-1030,690);wire(phase,wave)
 bend=node('Multiply',-830,640);wire(wave,bend,'A');wire(c,bend,'B','A')
 amount=node('Multiply',-610,560);wire(bend,amount,'A')
 wire(node('ScalarParameter',-880,930,parameter_name='Gust_cm',default_value=3.4),amount,'B')
 delta=node('Multiply',-345,510);wire(amount,delta,'A')
 wire(node('Constant3Vector',-620,850,constant=u.LinearColor(1,.27,-.07,1)),delta,'B')
 prop(delta,'WORLD_POSITION_OFFSET')
 edit.set_material_usage(m,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
 edit.recompile_material(m);lib.save_loaded_asset(m)
 for preset,strength in [('High',4.2 if not texture else 9.0),('Low',0.0)]:
  mi=create('MI_'+name+'_'+preset,u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew)
  edit.set_material_instance_parent(mi,m);edit.set_material_instance_scalar_parameter_value(mi,'Gust_cm',strength)
  edit.update_material_instance(mi);lib.save_loaded_asset(mi)
 return u.load_asset(root+'/Materials/MI_'+name+'_High')
materials={'Sunfield_Botanical':foliage('Sunfield')}
for n in ('WF_Sessile','WF_Needles'):
 materials[n]=foliage(n,root+'/Forest/Whisperfang/Whisperfang/Textures/'+n)
for path in lib.list_assets(root):
 if '/StaticMeshes/' not in path:continue
 a=u.load_asset(path)
 if not isinstance(a,u.StaticMesh):continue
 for i,s in enumerate(a.get_editor_property('static_materials')):
  key=str(s.material_slot_name)
  if key in materials:
   a.set_material(i,materials[key]);lib.save_loaded_asset(a);u.log('ART_WIND '+a.get_name())
