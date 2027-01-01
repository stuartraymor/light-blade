"""Refine terrace scale and enclose the open edges of the square."""
import math
import random
import unreal as u
root = "/Game/LightBlade/Trial"
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
assert levels.load_level(root+"/TrainingSquare")
rng = random.Random(54)

def put(mesh,x,y,z,yaw,scale,material=None):
    loc = u.Vector(225474+100*(y-9),23718+100*x,6866+100*z)
    rot = u.Rotator(yaw=90-yaw)
    a = actors.spawn_actor_from_class(u.StaticMeshActor,loc,rot)
    a.static_mesh_component.set_static_mesh(mesh)
    a.set_actor_location_and_rotation(loc,rot,False,True)
    a.set_actor_scale3d(u.Vector(*scale))
    a.set_folder_path("Hearthhaven/Edges")
    a.set_actor_label("Edge_"+mesh.get_name())
    if material:
        a.static_mesh_component.set_material(0,material)
    return a

for a in actors.get_all_level_actors():
    if not isinstance(a,u.StaticMeshActor):
        continue
    n = a.static_mesh_component.static_mesh.get_name()
    if a.get_actor_label().startswith("Edge_") or (n=="Cube" and a.get_actor_scale3d().x>30):
        actors.destroy_actor(a)
    elif n.startswith("fir"):
        a.static_mesh_component.set_cast_shadow(False)

cube = u.load_asset("/Engine/BasicShapes/Cube")
stone = u.load_asset("/Game/LightBlade/Materials/M_cobblestone")
c,s = math.cos(math.radians(-8)),math.sin(math.radians(-8))
for i in range(9):
    for j in range(7):
        x,y=(i-4)*4,(j-3)*27/7
        put(cube,15.8+x*c-y*s,22.3+x*s+y*c,.79,-8,(4,27/7,1.64),stone)

def model(n):
    return u.load_asset(root+"/Town/"+n+"/"+n+"/StaticMeshes/"+n)

for n,x,y,yaw in [("house_a",25,-7,-78),("house_b",26,1,-85),("house_b",-25,-13,12)]:
    put(model(n),x,y,0,yaw,(1,1,1))
leaves = u.load_asset(root+"/M_MeadowPaint")
for i in range(36):
    x = (1 if i%2 else -1)*rng.uniform(33,47)
    y = rng.uniform(-6,49)
    size = rng.uniform(.45,.85)
    tree = put(model("fir"+str(i%2)),x,y,-.45,rng.uniform(0,360),(size*1.9,size*1.9,size),leaves)
    if y > 16:
        tree.static_mesh_component.set_cast_shadow(False)
assert levels.save_current_level()
