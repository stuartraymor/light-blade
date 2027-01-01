"""Apply daylight, vertex-painted trees and batched planting after build_square."""
import math
import random
import sys
from pathlib import Path
import unreal as u

sys.path.insert(0, str(Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / "tools"))
from import_trial import bring, lib, root

rng = random.Random(418)
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
plants = ["grass0","grass1","grass2","grass_dry0","weed0","daisy","buttercup","bellflower"]
meshes = {n:bring("Town/"+n, "meadow/pieces/"+n, u.StaticMesh) for n in plants}
edit = u.MaterialEditingLibrary
name = "M_MeadowPaint"
if lib.does_asset_exist(root+"/"+name):
    mat = u.load_asset(root+"/"+name)
else:
    mat = u.AssetToolsHelpers.get_asset_tools().create_asset(name, root, u.Material, u.MaterialFactoryNew())
    mat.set_editor_property("two_sided",True)
    color = edit.create_material_expression(mat,u.MaterialExpressionVertexColor,-450,0)
    edit.connect_material_property(color,"",u.MaterialProperty.MP_BASE_COLOR)
    rough = edit.create_material_expression(mat,u.MaterialExpressionConstant,-450,210)
    rough.set_editor_property("r",.84)
    edit.connect_material_property(rough,"",u.MaterialProperty.MP_ROUGHNESS)
    edit.set_material_usage(mat,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    edit.recompile_material(mat)
    lib.save_loaded_asset(mat)

assert levels.load_level(root+"/TrainingSquare")
world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
for a in actors.get_all_level_actors():
    if a.get_actor_label().startswith("Planting_"):
        actors.destroy_actor(a)
    elif isinstance(a,u.StaticMeshActor) and a.static_mesh_component.static_mesh.get_name().startswith("fir"):
        a.static_mesh_component.set_material(0,mat)
        size = rng.uniform(.68,1.12)
        a.set_actor_scale3d(u.Vector(size*1.45,size*1.45,size))
    elif isinstance(a,u.PointLight):
        a.get_component_by_class(u.PointLightComponent).set_intensity(22)
    elif isinstance(a,u.SkyLight):
        a.get_component_by_class(u.SkyLightComponent).set_intensity(2.3)
    elif isinstance(a,u.DirectionalLight):
        a.set_actor_rotation(u.Rotator(pitch=-42,yaw=21),False)
        sun = a.get_component_by_class(u.DirectionalLightComponent)
        sun.set_light_color(u.LinearColor(1,.92,.8,1))
        sun.set_intensity(4.4)

groups = {n:[] for n in plants}
def tuft(x,y,size):
    n = rng.choices(plants,weights=[35,20,21,12,7,2,2,1])[0]
    groups[n].append(u.Transform(location=[225474+100*(y-9),23718+100*x,6863],
                                 rotation=[0,0,rng.uniform(-180,180)],scale=[size]*3))

for i in range(1400):
    t = rng.uniform(0,math.tau)
    r = rng.gauss(1.055,.055)
    x,y = 7.2+7.4*math.cos(t)*r,-1.2+5.7*math.sin(t)*r
    if x>.45 or abs(y+1.2)>1.8:
        tuft(x,y,rng.uniform(.45,.95))
for i in range(180):
    x,y = rng.choice([(rng.uniform(1,18),rng.uniform(-20,-10)),(rng.uniform(-18,-2),rng.uniform(-20,-14.2)),
                      (rng.uniform(15,22),rng.uniform(-10,6)),(rng.uniform(-.05,.5),rng.uniform(-13,6))])
    for j in range(rng.randint(7,20)):
        tuft(rng.gauss(x,.36),rng.gauss(y,.34),rng.uniform(.42,1.1))
for n,items in groups.items():
    assert u.DBTrialMode.plant(world,meshes[n],mat,items)
u.log("Planted "+str(sum(map(len,groups.values()))))
assert levels.save_current_level()
