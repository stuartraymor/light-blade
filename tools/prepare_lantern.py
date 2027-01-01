"""Import the Lanternwood gates, the Ironridge viaducts and the towns as seen from afar. Run through build-lantern.bat with Unreal closed.

Sources: SourceAssets/Lantern/models/*.glb (three detail levels) and SourceAssets/Lantern/far/*.glb (one).
Writes only /Game/LightBlade/World/Lantern and /Game/LightBlade/World/FarTowns.
Needs the towns' materials and colour table (build-towns.bat) and the gallows fort's bark and rock (build-gallows.bat).
Finished pieces are kept, so a stopped run can be started again; pass -FreshLantern to import everything again.
"""
from pathlib import Path
import unreal as u
import sys

PROJECT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
sys.path.insert(0, str(PROJECT / "tools"))
from deepwood_graph import Graph, lib, texture

WORLD = "/Game/LightBlade/World"
KIT, FAR = WORLD + "/Lantern", WORLD + "/FarTowns"
SOURCE = PROJECT / "SourceAssets/Lantern"
TOWNS = "/Game/LightBlade/Towns/Buildings"
FRESH = "-freshlantern" in u.SystemLibrary.get_command_line().lower()
meshes = u.get_default_object(u.StaticMeshEditorSubsystem)


def far_wall():
    """Each wall and roof in its own colour from the towns' table, nothing else: these are never nearer than 150 m."""
    g = Graph("M_far_wall", root=FAR + "/Materials")
    table = g.node("TextureSample", {"UVs": g.node("TextureCoordinate", coordinate_index=1)}, texture=texture(TOWNS + "/Textures/T_TownTint"),
                   sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR)
    g.out((table, "RGB"), "BASE_COLOR")
    g.out(.9, "ROUGHNESS")
    g.out(.2, "SPECULAR")
    return g.finish()


def far_window():
    """A lit window or torch. It keeps about a pixel and a half of size however far away, and burns through the night fog."""
    g = Graph("M_far_window", True, .5, root=FAR + "/Materials")
    g.mat.set_editor_property("shading_model", u.MaterialShadingModel.MSM_UNLIT)
    away = g.node("Distance", {"A": g.node("WorldPosition"), "B": g.node("CameraPositionWS")})      # centimetres
    near = g.node("Saturate", {"": g.times(away, 1. / 150000.)})
    power = g.node("LinearInterpolate", {"Alpha": near}, const_a=7., const_b=42.)
    flicker = g.node("LinearInterpolate", {"Alpha": g.node("PerInstanceRandom")}, const_a=.65, const_b=1.25)
    g.out(g.times(g.rgb(1., .43, .115), g.times(power, flicker)), "EMISSIVE_COLOR")
    # A batch of torches covers a whole town, so those beside the hero must vanish one by one: the real lamp is there.
    g.out(g.node("Saturate", {"": g.times(g.node("Subtract", {"A": away}, const_b=13000.), .001)}), "OPACITY_MASK")
    # UV 0 is the corner's distance from the middle of its window in metres, across and up. glTF turns v over.
    uv = g.node("TextureCoordinate")
    across = g.node("ComponentMask", {"": uv}, r=True, g=False, b=False, a=False)
    above = g.node("OneMinus", {"": g.node("ComponentMask", {"": uv}, r=False, g=True, b=False, a=False)})
    side = g.node("CrossProduct", {"A": g.node("VertexNormalWS"), "B": g.rgb(0., 0., 1.)})
    corner = g.node("Add", {"A": g.times(side, across), "B": g.times(g.rgb(0., 0., 1.), above)})
    grow = g.node("Saturate", {"": g.times(g.node("Subtract", {"A": g.times(away, .01 * .0011 / .6)}, const_b=1.), .1)})      # 0 at 545 m, 1 at 6 km
    g.out(g.times(corner, g.times(grow, 1000.)), "WORLD_POSITION_OFFSET")
    return g.finish()


def bring(name, folder, root):
    pipeline = u.load_asset("/Interchange/Pipelines/DefaultGLTFAssetsPipeline")
    options = pipeline.get_editor_property("mesh_pipeline")
    options.set_editor_property("combine_static_meshes_behavior", u.InterchangeCombineStaticMeshesBehavior.DO_NOT_COMBINE)
    pipeline.get_editor_property("material_pipeline").set_editor_property("import_materials", False)
    stack = u.InterchangePipelineStackOverride()
    stack.add_pipeline(pipeline)
    stack.add_pipeline(u.load_asset("/Interchange/Pipelines/DefaultGLTFPipeline"))
    task = u.AssetImportTask()
    task.filename = str(SOURCE / folder / (name + ".glb"))
    task.destination_path = root
    task.automated = task.replace_existing = True
    task.save = False                                                      # the separate detail levels never reach disk
    task.options = stack
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    found = {}
    for path in task.get_editor_property("imported_object_paths"):
        asset = u.load_asset(path)
        if isinstance(asset, u.StaticMesh):
            found[asset.get_name()] = asset
    return found


def finish(name, folder, root):
    final = f"{root}/{name}/StaticMeshes/{name}"                           # where World/DBLanternGate.cpp and DBFarTowns.cpp look
    levels = folder == "models"
    if lib.does_asset_exist(final) and not FRESH:
        return False
    kit = bring(name, folder, root)
    parts = [kit.get(name + s) for s in (("", "_lod1", "_lod2") if levels else ("",))]
    if None in parts:
        raise RuntimeError(f"Import lost part of {name}: {sorted(kit)}")
    for mesh in parts:
        for index, slot in enumerate(mesh.get_editor_property("static_materials")):
            mesh.set_material(index, materials[str(slot.material_slot_name).split(".")[0]])
        build = meshes.get_lod_build_settings(mesh, 0)
        if build.get_editor_property("generate_lightmap_u_vs"):            # would overwrite the colour channel
            build.set_editor_property("generate_lightmap_u_vs", False)
            meshes.set_lod_build_settings(mesh, 0, build)
        if meshes.get_num_uv_channels(mesh, 0) < 2:
            raise RuntimeError(f"{mesh.get_name()} lost its colour channel")
        nanite = mesh.get_editor_property("nanite_settings")
        nanite.set_editor_property("enabled", False)
        meshes.set_nanite_settings(mesh, nanite, True)
    mesh = parts[0]
    reach = mesh.get_bounds().sphere_radius / 100.
    if levels:
        for level in (1, 2):
            if meshes.set_lod_from_static_mesh(mesh, level, parts[level], 0, True) != level:
                raise RuntimeError(f"Could not add level {level} to {name}")
        steps = (26. + reach * 1.6, 70. + reach * (3. if reach < 15. else 6.))                          # metres to the middle and far versions
        if not meshes.set_lod_screen_sizes(mesh, [2.] + [1.78 * reach / d for d in steps]):
            raise RuntimeError("Could not set detail distances for " + name)
    if mesh.get_path_name().split(".")[0] != final:
        raise RuntimeError("Imported to an unexpected place: " + mesh.get_path_name())
    if not lib.save_loaded_asset(mesh, False):
        raise RuntimeError("Cannot save " + name)
    u.log("Lantern piece %s: triangles %s, slots %s, reach %.1f m" % (name, [mesh.get_num_triangles(i) for i in range(meshes.get_lod_count(mesh))],
          [str(s.material_slot_name) for s in mesh.get_editor_property("static_materials")], reach))
    return True


def shared(name, path, bat):
    found = u.load_asset(path)
    if not found:
        raise RuntimeError(f"Missing {path}. Run {bat} first")
    if not found.get_editor_property("used_with_instanced_static_meshes"):
        raise RuntimeError(f"{path} cannot be drawn in batches. Run {bat} again")
    materials[name] = found


materials = {}
for name in ("ashlar", "block", "cloth", "flame", "glass", "iron", "pane", "rubble", "shade", "snow", "stone", "wood"):
    shared("town_" + name, f"{TOWNS}/Materials/M_town_{name}", "build-towns.bat")
for name in ("fort_bark", "fort_rock"):
    shared(name, f"{WORLD}/Gallows/Materials/M_{name}", "build-gallows.bat")
materials["far_wall"], materials["far_window"] = far_wall(), far_window()
fresh, seen = 0, 0
for folder, root, expected in (("models", KIT, 15), ("far", FAR, 66)):
    names = sorted(p.stem for p in (SOURCE / folder).glob("*.glb"))
    if len(names) != expected:
        raise RuntimeError(f"Expected {expected} models in SourceAssets/Lantern/{folder}, found {len(names)}")
    for name in names:
        seen += 1
        if finish(name, folder, root):
            fresh += 1
            if fresh % 6 == 0:
                u.SystemLibrary.collect_garbage()                          # the PC has little memory to spare
u.log("Lanternwood gates ready: %d pieces, %d imported now" % (seen, fresh))
