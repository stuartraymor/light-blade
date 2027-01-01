"""UE review only. Run as an isolated rendering commandlet on /Engine/Maps/Entry."""
import unreal as u,random,math
from pathlib import Path
root='/Game/LightBlade/ArtExpansion'
lib=u.EditorAssetLibrary
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
out=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'SourceAssets/ArtExpansion/Documentation/Captures'
out.mkdir(exist_ok=True)
paths={p.split('.')[-1]:p for p in lib.list_assets(root) if '/Distance/' not in p and ('/StaticMeshes/' in p or '/SkeletalMeshes/' in p)}
V=u.Vector
R=u.Rotator
def spawn(cls,p,yaw=0,pitch=0):
 return actors.spawn_actor_from_class(cls,V(*p),R(yaw=yaw,pitch=pitch),True)
def model(n,x,y,z=0,yaw=0,s=1):
 mesh=u.load_asset(paths[n])
 if isinstance(mesh,u.StaticMesh):
  a=spawn(u.StaticMeshActor,(x,y,z),yaw)
  a.static_mesh_component.set_static_mesh(mesh)
 else:
  a=spawn(u.SkeletalMeshActor,(x,y,z),yaw)
  a.skeletal_mesh_component.set_skeletal_mesh_asset(mesh)
 a.set_actor_scale3d(V(s,s,s))
 return a
for yaw,pitch,energy,col in [(-105,-42,9.2,(255,230,189)),(-12,-28,4.4,(167,202,255)),(68,-16,4.9,(255,241,215))]:
 a=spawn(u.DirectionalLight,(0,0,700),yaw,pitch)
 c=a.get_editor_property('light_component')
 c.set_editor_property('intensity',energy)
 c.set_editor_property('light_color',u.Color(*col,255))
 c.set_editor_property('cast_shadows',energy>7)
sky=spawn(u.SkyLight,(0,0,900))
light=sky.get_editor_property('light_component')
light.set_editor_property('source_type',u.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP)
light.set_editor_property('cubemap',u.load_asset('/Game/LightBlade/World/kloofendal_48d_partly_cloudy_puresky_2k'))
light.set_editor_property('intensity',1.6)
if hasattr(light,'recapture_sky'):light.recapture_sky()
spawn(u.SkyAtmosphere,(0,0,0))
spawn(u.ExponentialHeightFog,(0,0,-260))
random.seed(999)
U=random.uniform
for j in range(3):
 for i in range(-3,4):model('SF_Cartway',i*320,670-j*800,-3)
for i in range(478):
 x=U(117,671)*random.choice([-1,1]);y=U(-810,391)
 n=random.choice(['Oat','Sedge','Fescue','Bent'])
 model('SF_'+n+('_Near' if abs(x)<385 and y>-370 else '_Far'),x,y,-4,U(-24,37),U(.79,1.55))
for i in range(44):
 model('SF_'+random.choice(['RoseHeather','Heather','Blackthorn','Yarrow','Bilberry']),U(132,465)*(-1)**i,U(-540,345),-5,U(-180,180),U(.84,1.63))
for i in range(8):
 model('SF_'+random.choice(['Scree','Windfall']),U(-105,105),U(-550,420),0,U(-180,180))
for x,y in [(254,58),(-321,-127),(390,-444),(-440,118)]:
 model('SF_Erratic',x,y,-5,34,1.53)
for i in range(14):
 model(random.choice(['WindPine','BlackFir','WhiteFir','RidgePine']),U(-1900,1900),U(-3100,-1500),-60,U(0,360),U(.48,.94))
model('ArchOak',-704,-510,-15,43,.57)
model('StormOak',792,-680,-15,-71,.63)
wolf=model('SK_DiremawRime' if 'SK_DiremawRime' in paths else 'SK_DiremawAlpha',0,-182)
hero=model('Kaelen',-42,268,0,180)
for a in [wolf,hero]:u.log('ART_ACTOR '+str(a.get_actor_bounds(False)))
camera=spawn(u.SceneCapture2D,(0,0,180))
c=camera.get_editor_property('capture_component2d')
r=u.RenderingLibrary
target=r.create_render_target2d(world,1440,900,u.TextureRenderTargetFormat.RTF_RGBA8)
try:target.set_editor_property('target_gamma',2.2)
except Exception as err:u.log(str(err))
for k,v in dict(texture_target=target,capture_every_frame=False,capture_on_movement=False,capture_source=u.SceneCaptureSource.SCS_FINAL_COLOR_LDR).items():c.set_editor_property(k,v)
if hasattr(u.SystemLibrary,'execute_console_command'):u.SystemLibrary.execute_console_command(world,'r.Streaming.FullyLoadUsedTextures 1')
if hasattr(u,'AssetCompilingManager'):u.log(str(dir(u.AssetCompilingManager)))
if hasattr(u.AutomationLibrary,'finish_loading_before_screenshot'):u.AutomationLibrary.finish_loading_before_screenshot()
def take(name,eye,aim,fov):
 camera.set_actor_location_and_rotation(V(*eye),u.MathLibrary.find_look_at_rotation(V(*eye),V(*aim)),False,True)
 c.set_editor_property('fov_angle',float(fov))
 c.capture_scene()
 r.export_render_target(world,target,str(out),name+'.png')
 u.log('ART_CAPTURE '+name)
take('Crossing',(52,604,161),(0,-95,126),65)
take('Diremaw',(190,172,146),(0,-161,165),79)
take('Kaelen',(-145,538,131),(-42,265,89),65)
take('Sunfield',(151,488,145),(332,172,46),64)
take('Canopy',(-204,123,202),(-621,-560,702),95)


def hide(actor):
 actor.set_actor_hidden_in_game(True)
 actor.set_actor_location(V(0,0,-5000),False,True)
hide(hero);hide(wolf)
for title,names,gap,dist,z in [
 ('Forge',['Smith','Hunter','Guard'],118,438,95),
 ('Market',['Farmer','Merchant','Healer','Elder'],108,490,94),
 ('Travellers',['Wayfarer','Innkeeper','Stablehand'],122,452,95),
 ('Revenants',['SK_Hart','SK_Griever','SK_Shroud'],320,826,153),
 ('NightWatch',['SK_Vesper','SK_Blackthorn'],351,690,161),
 ('Pack',['SK_Whelp','SK_Carrion','SK_Brood'],235,564,74)]:
 group=[]
 for i,n in enumerate(names):
  if n not in paths:continue
  off=i-(len(names)-1)/2
  group.append(model(n,off*gap,-158-abs(off)*21,0,off*9))
 if group and hasattr(u.AutomationLibrary,'finish_loading_before_screenshot'):u.AutomationLibrary.finish_loading_before_screenshot()
 if group:take(title,(0,dist-158,z+41),(0,-158,z),72)
 for a in group:hide(a)
