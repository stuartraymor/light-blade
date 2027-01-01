"""Build the populated architectural test separately from the sparse trial."""
import math
import random
import sys
from pathlib import Path

import unreal
sys.path.insert(0, str(Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())) / "tools"))
from import_trial import bring, hall, lib, root, source, u

levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
dest = root + "/TrainingSquare"
if lib.does_asset_exist(dest):
    raise RuntimeError("TrainingSquare already exists. Preserve manual edits.")

models = {p.stem: bring("Town/" + p.stem, "hearthhaven/" + p.stem, u.StaticMesh)
          for p in sorted((Path(source) / "SourceAssets/samples/hearthhaven").glob("*.glb"))}
for name in ("fir0", "fir1"):
    models[name] = bring("Town/" + name, "meadow/pieces/" + name, u.StaticMesh)

assert levels.load_level(root + "/Hearthhaven")
rng = random.Random(512)
# Blender's forward yard axis becomes Unreal X. Keep the camera south of the yard.
def point(x, y, z):
    return u.Vector(225474 + 100*(y-9), 23718 + 100*x, 6866 + 100*z)

def place(name, x, y, yaw=0, z=0, scale=1):
    a = actors.spawn_actor_from_class(u.StaticMeshActor, point(x,y,z), u.Rotator(yaw=90-yaw))
    a.static_mesh_component.set_static_mesh(models[name])
    a.set_actor_scale3d(u.Vector(scale,scale,scale))
    a.set_actor_label(name)
    a.set_folder_path("Hearthhaven/" + name)
    return a

for a in actors.get_all_level_actors():
    if isinstance(a, u.StaticMeshActor) and a.static_mesh_component.static_mesh == hall:
        a.set_actor_location_and_rotation(point(7,25.5,1.62), u.Rotator(yaw=134), False, True)
    if isinstance(a, u.SkeletalMeshActor):
        a.set_actor_location_and_rotation(point(-6,-7,0), u.Rotator(yaw=10), False, True)
    if isinstance(a, u.DirectionalLight):
        a.set_actor_rotation(u.Rotator(pitch=-34,yaw=55), False)
        light = a.get_component_by_class(u.DirectionalLightComponent)
        light.set_intensity(3.8)
        light.set_light_color(u.LinearColor(1,.86,.69,1))

models["paving"] = u.load_asset("/Engine/BasicShapes/Cube")
stone = u.load_asset("/Game/LightBlade/Materials/M_cobblestone")
def pave(x,y,w,d,h,angle=0):
    a = place("paving",x,y,angle,h/2-.03)
    a.set_actor_scale3d(u.Vector(w,d,h))
    a.static_mesh_component.set_material(0,stone)

pave(15.8,22.3,36,27,1.64,-8)
for x in range(-16,0,4):
    for y in range(-12,32,4):
        pave(x,y,4,4,.09)

place("smithy",-11.5,11,-7)
place("anvil",-4.9,5.6,25)
for i,(x,y,yaw) in enumerate([(-25,-3,0),(-26,8,-4),(-23,19,-10),(-14,28,-25),
                              (-25,31,-15),(24,16.5,62),(27,31,40)]):
    place("house_a" if i%2==0 else "house_b",x,y,yaw,1.62 if x>20 else 0)
for x in range(-50,51,10):
    place("rampart_10m",x,50)
for x in (-34,-8,20,40):
    place("tower",x,47,scale=1.15)
for i in range(7):
    place("terrace_wall_4m",5.2+i*4,9.6-i*.55,-8)
place("steps",2.6,7.5,-8)
place("terrace_wall_4m",-3,10.9)
for i in range(17):
    if i in (8,9):
        continue
    t = math.tau*i/17+.2
    c,s = math.cos(t),math.sin(t)
    place("picket_fence",7.2+c*7.4,-1.2+s*5.7,180+math.degrees(math.atan2(c*5.7,-s*7.4)))
for x,y,yaw in [(3.8,.6,20),(8.6,2,-20),(6.4,-4,5),(11.4,-1.4,60)]:
    place("training_dummy",x,y,yaw)
place("weapon_rack",1.3,-5.2,-38)
place("weapon_rack",9.4,3.4,190)
place("cart",13.5,-8.2,205)
place("cart",14,13.5,160,1.62)
place("notice_board",14.4,16.4,20,1.62)
for i,(x,y,yaw) in enumerate([(-17,-4.5,78),(-16.5,2.4,85),(-15.2,8.6,60),
                              (17.5,-3.6,-70),(-14,17,60),(-13,22,65)]):
    place("stall_red" if i in (1,4) else "stall_canvas",x,y,yaw)
place("cook_fire",-11.6,-3.4,30)
place("brazier",-1.2,8.2)
place("lamp_post",-2.4,-4,200)
place("lamp_post",1.2,11,0,1.62)
for x,y in [(-15,-8),(-3.2,8.4),(-14,5.6),(16,-7),(15.5,.6),(-12,9),(18,14)]:
    for k in range(5):
        place(rng.choice(["barrel","crate","sack","tub"]), x+k%3*.85,y+k//3*.85,
              rng.uniform(0,360),1.62 if y==14 else .02)
for i in range(48):
    x = rng.uniform(-60,60)
    y = rng.uniform(55,78)
    place("fir"+str(i%2),x,y,rng.uniform(0,360),-.35,rng.uniform(.8,1.55))
for x,y,z in [(-4.2,9.2,1.7),(-11.6,-3.4,.9),(-1.2,8.2,1.7)]:
    lamp = actors.spawn_actor_from_class(u.PointLight,point(x,y,z))
    bulb = lamp.get_component_by_class(u.PointLightComponent)
    bulb.set_mobility(u.ComponentMobility.MOVABLE)
    bulb.set_light_color(u.LinearColor(1,.28,.055,1))
    bulb.set_intensity(2600)
    bulb.set_attenuation_radius(360)
    bulb.set_cast_shadows(False)
world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
assert u.EditorLoadingAndSavingUtils.save_map(world,dest)
u.log("Square saved")
