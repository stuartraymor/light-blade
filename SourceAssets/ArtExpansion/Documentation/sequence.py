"""Move a transient review sequence to a precise sample, without creating a level asset."""
import unreal as u
def sample_actor(world,a,anim,seconds):
 seq=u.AssetToolsHelpers.get_asset_tools().create_asset('Review_'+a.get_name(),'/Game/LightBlade/ArtExpansion/Animations/Transient',u.LevelSequence,u.LevelSequenceFactoryNew())
 seq.set_display_rate(u.FrameRate(100,1))
 seq.set_playback_start(0)
 seq.set_playback_end(round(anim.get_play_length()*100)+1)
 binding=seq.add_possessable(a)
 track=binding.add_track(u.MovieSceneSkeletalAnimationTrack)
 section=track.add_section()
 params=section.get_editor_property('params')
 params.set_editor_property('animation',anim)
 import os
 if os.getenv('ART_SET') in ('Hunt','Dread','Fangs'):
  params.set_editor_property('start_frame_offset',u.FrameNumber(value=int(24000*seconds)))
  seconds=.001
 section.set_editor_property('params',params)
 section.set_range(0,round(anim.get_play_length()*100))
 player,actor=u.LevelSequencePlayer.create_level_sequence_player(world,seq,u.MovieSceneSequencePlaybackSettings())
 pp=u.MovieSceneSequencePlaybackParams()
 pp.set_editor_property('position_type',u.MovieScenePositionType.TIME)
 pp.set_editor_property('time',seconds)
 player.set_playback_position(pp)
 return player,actor,seq
def verify_pose(anim,seconds):
 ext=u.AnimPoseExtensions
 opt=u.AnimPoseEvaluationOptions()
 p=ext.get_anim_pose_at_time(anim,seconds,opt)
 names=ext.get_bone_names(p)
 assert names
 first=ext.get_anim_pose_at_time(anim,0,opt)
 changed=0
 for name in names:
  b=ext.get_bone_pose(p,name)
  q=ext.get_bone_pose(first,name)
  if b.rotation.angular_distance(q.rotation)>.001:changed+=1
 u.log('ART_EVALUATE '+anim.get_name()+' '+str(len(names))+' animated '+str(changed))

