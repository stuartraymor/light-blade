"""Import the creature action tracks against their matching Revenant skeletons."""
from pathlib import Path
import unreal as u
lib=u.EditorAssetLibrary
base=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'SourceAssets/ArtExpansion/Creatures/Revenants/Actions'
root='/Game/LightBlade/ArtExpansion'
for f in sorted(base.glob('*.glb')):
 n=f.stem.rsplit('_',1)[0]
 dest=root+'/Animations/Actions/'+f.stem
 if lib.does_directory_exist(dest) and lib.list_assets(dest):continue
 sk=u.load_asset(root+'/Creatures/Revenants/'+n+'/'+n+'/SkeletalMeshes/'+n+'_Skeleton')
 assert sk
 pipeline=u.load_asset('/Interchange/Pipelines/DefaultGLTFAssetsPipeline')
 settings=pipeline.get_editor_property('common_skeletal_meshes_and_animations_properties')
 settings.set_editor_property('skeleton',sk)
 settings.set_editor_property('import_only_animations',True)
 stack=u.InterchangePipelineStackOverride()
 stack.add_pipeline(pipeline)
 stack.add_pipeline(u.load_asset('/Interchange/Pipelines/DefaultGLTFPipeline'))
 t=u.AssetImportTask()
 t.filename=str(f)
 t.destination_path=dest
 t.automated=t.save=True
 t.options=stack
 u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
 anims=[u.load_asset(p) for p in lib.list_assets(dest) if isinstance(u.load_asset(p),u.AnimSequence)]
 assert len(anims)==1 and anims[0].get_editor_property('skeleton')==sk,(f.name,anims)
 u.log('ART_JOB '+f.stem+' '+str(anims[0].get_play_length()))


