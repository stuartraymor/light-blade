"""Reload every imported package and evaluate the animation tracks at multiple times."""
import unreal as u, csv,math
from pathlib import Path
root='/Game/LightBlade/ArtExpansion'
output=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'SourceAssets/ArtExpansion/Documentation'
ext=u.AnimPoseExtensions
opts=u.AnimPoseEvaluationOptions()
total=0
with (output/'Unreal.csv').open('w',newline='',encoding='utf-8-sig') as f:
 w=csv.writer(f)
 w.writerow(['Package','Class','Skeleton','Slots','Length seconds','Bones sampled','Bones rotating','Missing materials'])
 for p in sorted(u.EditorAssetLibrary.list_assets(root)):
  if '/Animations/Transient/' in p:continue
  if total%100==0:u.SystemLibrary.collect_garbage()
  a=u.load_asset(p)
  assert a,p
  sk='';slots=[];duration='';bones='';active=''
  if isinstance(a,u.StaticMesh):slots=a.get_editor_property('static_materials')
  if isinstance(a,u.SkeletalMesh):
   slots=a.get_editor_property('materials')
   sk=a.get_editor_property('skeleton').get_path_name()
  if isinstance(a,u.AnimSequence):
   sk=a.get_editor_property('skeleton').get_path_name()
   duration=a.get_play_length()
   assert duration>0
   poses=[ext.get_anim_pose_at_time(a,duration*t,opts) for t in (0,.23,.59,.91)]
   names=ext.get_bone_names(poses[0])
   bones=len(names);active=0
   assert bones>0,p
   for n in names:
    q=[ext.get_bone_pose(pose,n).rotation for pose in poses]
    rotation=max(q[0].angular_distance(x) for x in q[1:])
    assert math.isfinite(rotation)
    if rotation>.001:active+=1
  empty=sum(1 for slot in slots if not slot.material_interface)
  w.writerow([p,a.get_class().get_name(),sk,len(slots) or '',duration,bones,active,empty])
  total+=1
u.log('ART_CHECKED '+str(total))

