"""Run via UnrealEditor-Cmd -run=pythonscript -script=tools/import_trial.py -AllowCommandletRendering."""
import os
import unreal as u

root = "/Game/LightBlade/Trial"
source = os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
lib = u.EditorAssetLibrary

def bring(folder, file, kind):
    dest = root + "/" + folder
    def meshes():
        return [a for a in map(u.load_asset, lib.list_assets(dest)) if isinstance(a, kind)]
    if not meshes():
        pipeline = u.load_asset("/Interchange/Pipelines/DefaultGLTFAssetsPipeline")
        settings = pipeline.get_editor_property("mesh_pipeline")
        settings.set_editor_property("combine_static_meshes_behavior", u.InterchangeCombineStaticMeshesBehavior.ALL)
        settings.set_editor_property("combine_skeletal_meshes_behavior", u.InterchangeCombineSkeletalMeshesBehavior.BY_SKELETON)
        stack = u.InterchangePipelineStackOverride()
        stack.add_pipeline(pipeline)
        stack.add_pipeline(u.load_asset("/Interchange/Pipelines/DefaultGLTFPipeline"))
        task = u.AssetImportTask()
        task.filename = os.path.join(source, "SourceAssets/samples", file + ".glb")
        task.destination_path = dest
        task.automated = task.save = True
        task.options = stack
        u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    mesh, = meshes()
    u.log("Trial mesh " + mesh.get_path_name())
    return mesh

hall = bring("Hall", "guild-hall/guild_hall", u.StaticMesh)
boar = bring("Boar", "monsters/forest/ironhide_boar", u.SkeletalMesh)

def ground_material():
    path = root + "/M_Hearthhaven"
    if lib.does_asset_exist(path):
        return u.load_asset(path)
    tools = u.AssetToolsHelpers.get_asset_tools()
    mat = tools.create_asset("M_Hearthhaven", root, u.Material, u.MaterialFactoryNew())
    edit = u.MaterialEditingLibrary

    def node(kind, x, y, **props):
        expr = edit.create_material_expression(mat, getattr(u, "MaterialExpression" + kind), x, y)
        for k, v in props.items():
            expr.set_editor_property(k, v)
        return expr

    def link(a, b, pin, out=""):
        if not edit.connect_material_expressions(a, out, b, pin):
            raise RuntimeError(pin)

    pos = node("WorldPosition", -2200, 0)
    xy = node("ComponentMask", -2020, 0, r=True, g=True, b=False, a=False)
    link(pos, xy, "")
    tile = node("Divide", -1800, 0, const_b=400.0)
    link(xy, tile, "A")
    norm = node("Divide", -1800, 400, const_b=806600.0)
    link(xy, norm, "A")
    uv = node("Add", -1600, 400, const_b=0.5)
    link(norm, uv, "A")

    def diffuse(name, y):
        sample = node("TextureSample", -1320, y, texture=u.load_asset("/Game/LightBlade/Tex/" + name + "_diff"))
        link(tile, sample, "UVs")
        return sample

    base = diffuse("leafy_grass", -400)
    for i, (mask, tex) in enumerate([("DryGrass", "withered_grass"), ("ForestFloor", "forrest_ground_01"),
                                     ("Farmland", "farm_soil"), ("Road", "stony_dirt_path")]):
        name = "mask_" + mask
        dest = root + "/Masks"
        if not lib.does_asset_exist(dest + "/" + name):
            task = u.AssetImportTask()
            task.filename = os.path.join(source, "SourceAssets/world", name + ".png")
            task.destination_path = dest
            task.automated = task.save = True
            tools.import_asset_tasks([task])
        texture = u.load_asset(dest + "/" + name)
        texture.set_editor_property("srgb", False)
        texture.set_editor_property("compression_settings", u.TextureCompressionSettings.TC_MASKS)
        lib.save_loaded_asset(texture)
        weight = node("TextureSample", -1320, i*650+300, texture=texture,
                      sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
        link(uv, weight, "UVs")
        blend = node("LinearInterpolate", -950+i*210, i*350)
        link(base, blend, "A")
        link(diffuse(tex, i*650), blend, "B")
        link(weight, blend, "Alpha", "R")
        base = blend
    assert edit.connect_material_property(base, "", u.MaterialProperty.MP_BASE_COLOR)
    edit.recompile_material(mat)
    lib.save_loaded_asset(mat)
    return mat

def finish_scene(actors):
    edit = u.MaterialEditingLibrary
    for actor in actors.get_all_level_actors():
        if isinstance(actor, u.StaticMeshActor) and actor.static_mesh_component.static_mesh == hall:
            actor.set_actor_location_and_rotation(u.Vector(227174, 24218, 6866), u.Rotator(yaw=180), False, True)
        if isinstance(actor, u.SkeletalMeshActor) and actor.skeletal_mesh_component.get_skeletal_mesh_asset() == boar:
            comp = actor.skeletal_mesh_component
            for i, slot in enumerate(boar.get_editor_property("materials")):
                part = str(slot.material_slot_name).split("_")[-1]
                name = "M_Painted_" + part
                if lib.does_asset_exist(root + "/" + name):
                    mat = u.load_asset(root + "/" + name)
                else:
                    mat = u.AssetToolsHelpers.get_asset_tools().create_asset(name, root, u.Material, u.MaterialFactoryNew())
                    color = edit.create_material_expression(mat, u.MaterialExpressionVertexColor, -400, 0)
                    rough = edit.create_material_expression(mat, u.MaterialExpressionConstant, -400, 250)
                    rough.set_editor_property("r", {"wet": .16, "chitin": .34, "bone": .51, "hair": .89}.get(part, .68))
                    edit.connect_material_property(color, "", u.MaterialProperty.MP_BASE_COLOR)
                    edit.connect_material_property(rough, "", u.MaterialProperty.MP_ROUGHNESS)
                    if part == "glow":
                        edit.connect_material_property(color, "", u.MaterialProperty.MP_EMISSIVE_COLOR)
                    mat.set_editor_property("two_sided", part == "hair")
                    edit.set_material_usage(mat, u.MaterialUsage.MATUSAGE_SKELETAL_MESH)
                    edit.recompile_material(mat)
                    lib.save_loaded_asset(mat)
                comp.set_material(i, mat)
            actor.modify()

def make_level():
    ground = ground_material()
    levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
    actors = u.get_editor_subsystem(u.EditorActorSubsystem)
    path = root + "/Hearthhaven"
    if lib.does_asset_exist(path):
        assert levels.load_level(path)
        if any(isinstance(a, u.Landscape) for a in actors.get_all_level_actors()):
            u.log("Keeping existing trial scene and placement")
            return
    else:
        assert levels.new_level(path)
    world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
    world.get_world_settings().set_editor_property("default_game_mode", u.DBTrialMode.static_class())
    assert u.DBTrialMode.build_terrain(world, ground)
    def spawn(asset, x=0, y=0, z=0, pitch=0, yaw=0):
        return actors.spawn_actor_from_class(asset, u.Vector(225474+x, 23718+y, 6866+z),
                                              u.Rotator(roll=0, pitch=pitch, yaw=yaw))
    building = spawn(u.StaticMeshActor)
    building.static_mesh_component.set_static_mesh(hall)
    beast = spawn(u.SkeletalMeshActor, -2350, 80)
    beast.skeletal_mesh_component.set_skeletal_mesh_asset(boar)
    for actor in (building, beast):
        u.log("Trial bounds " + str(actor.get_actor_bounds(False)))
    sun = spawn(u.DirectionalLight, z=5000, pitch=-38, yaw=32)
    sun.get_component_by_class(u.DirectionalLightComponent).set_mobility(u.ComponentMobility.MOVABLE)
    sun.get_component_by_class(u.DirectionalLightComponent).set_intensity(5.0)
    sun.get_component_by_class(u.DirectionalLightComponent).set_editor_property("atmosphere_sun_light", True)
    spawn(u.SkyAtmosphere)
    sky = spawn(u.SkyLight, z=3000)
    sky.get_component_by_class(u.SkyLightComponent).set_mobility(u.ComponentMobility.MOVABLE)
    spawn(u.ExponentialHeightFog)
    finish_scene(actors)
    spawn(u.PlayerStart, -3300, 0, 150)
    assert levels.save_current_level()
    u.log("Trial saved")

if __name__ == '__main__':
    make_level()
