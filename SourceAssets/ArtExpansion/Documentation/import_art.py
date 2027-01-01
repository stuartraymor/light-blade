import unreal as u
from pathlib import Path
import os
root='/Game/LightBlade/ArtExpansion'
src=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'SourceAssets/ArtExpansion'
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
for f in sorted(src.rglob('*.glb')):
 if f.name in ('SK_WolfDemonBeast.glb','SK_WolfDemonBeastII.glb'):continue
 if any(x in f.parts for x in ('Extras','Work','Portraits','Actions','Tailored')):continue
 if os.getenv('ART_ONLY') and f.stem not in os.environ['ART_ONLY'].split(','):continue
 folder=root+'/'+f.relative_to(src).with_suffix('').as_posix()
 if lib.does_directory_exist(folder) and lib.list_assets(folder):continue
 pipeline=u.load_asset('/Interchange/Pipelines/DefaultGLTFAssetsPipeline')
 settings=pipeline.get_editor_property('mesh_pipeline')
 settings.set_editor_property('combine_static_meshes_behavior',u.InterchangeCombineStaticMeshesBehavior.DO_NOT_COMBINE)
 settings.set_editor_property('combine_skeletal_meshes_behavior',u.InterchangeCombineSkeletalMeshesBehavior.BY_SKELETON)
 stack=u.InterchangePipelineStackOverride()
 stack.add_pipeline(pipeline)
 stack.add_pipeline(u.load_asset('/Interchange/Pipelines/DefaultGLTFPipeline'))
 t=u.AssetImportTask()
 t.filename=str(f)
 t.destination_path=folder
 t.automated=t.save=True
 t.options=stack
 tools.import_asset_tasks([t])
 u.log('ART_RESULT '+f.name+' '+str(len(lib.list_assets(folder))))
for path in (lib.list_assets(root) if not os.getenv('ART_FAST') else []):
 a=u.load_asset(path)
 if isinstance(a,(u.StaticMesh,u.SkeletalMesh)):
  u.log('ART_MESH '+path+' '+str(a.get_bounds() if isinstance(a,u.StaticMesh) else a.get_editor_property('skeleton').get_name()))
 if isinstance(a,u.MaterialInstanceConstant):
  u.log('ART_MI '+path+' '+str(a.get_editor_property('parent').get_name())+' '+str([str(p) for p in u.MaterialEditingLibrary.get_texture_parameter_names(a)]))



