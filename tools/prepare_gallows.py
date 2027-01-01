"""Import the gallows fort's models and make its four materials. Run through build-gallows.bat with Unreal closed.

Sources: SourceAssets/Gallows/models/*.glb. Writes only /Game/LightBlade/World/Gallows.
Needs the towns' materials and colour table (build-towns.bat), the giant trees' bark and the gorge's rock, all in the game already.
Finished pieces of this EDITION are kept, so a stopped run can be started again; pass -FreshGallows to import everything again.
UV 0 lays the scan in metres. UV 1 points into the towns' colour table.
"""
from pathlib import Path
import unreal as u
import sys

PROJECT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
sys.path.insert(0, str(PROJECT / "tools"))
from deepwood_graph import Graph, lib, texture

ROOT = "/Game/LightBlade/World/Gallows"
SOURCE = PROJECT / "SourceAssets/Gallows"
TOWNS = "/Game/LightBlade/Towns/Buildings"
BARK = "/Game/LightBlade/World/Deepwood/GiantTrees/Textures/forest_bark"
ROCK = "/Game/LightBlade/World/Gorge/Textures/rock_face_03"
MUD = "/Game/LightBlade/Tex/mud_forest"
LINEN = "/Game/LightBlade/Trial/Town/stall_canvas/stall_canvas/Textures/lb_linen"
NORMAL = u.MaterialSamplerType.SAMPLERTYPE_NORMAL
EDITION = "2"                                                              # raise it when the models change
FRESH = "-freshgallows" in u.SystemLibrary.get_command_line().lower()
meshes = u.get_default_object(u.StaticMeshEditorSubsystem)


def scan(g, path, uv=None):
    found = texture(path)
    normal = found.get_editor_property("compression_settings") == u.TextureCompressionSettings.TC_NORMALMAP
    return g.node("TextureSample", {"UVs": uv} if uv else None, texture=found, sampler_type=NORMAL if normal else g.kind(path))


def tint(g):
    """Each stone, limb and panel has its own colour in the towns' table."""
    path = TOWNS + "/Textures/T_TownTint"
    return (g.node("TextureSample", {"UVs": g.node("TextureCoordinate", coordinate_index=1)}, texture=texture(path), sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR), "RGB")


def stains(g, metres):
    """Slow clouds of damp and dirt laid over the whole place, so no two posts match."""
    path, place = TOWNS + "/Textures/T_TownWear", g.node("WorldPosition")
    where = g.node("AppendVector", {"A": g.node("DotProduct", {"A": place, "B": g.rgb(.01, -.0087, 0.)}), "B": g.node("DotProduct", {"A": place, "B": g.rgb(.004, .003, -.01)})})
    return (g.node("TextureSample", {"UVs": g.times(where, 1. / metres)}, texture=texture(path), sampler_type=g.kind(path)), "R")


def up(g):
    return g.node("ComponentMask", {"": g.node("VertexNormalWS")}, r=False, g=False, b=True, a=False)


def moss(g, colour, colour_of, height, patches):
    """Grows on what faces the sky, in patches, highest on the raised bark or stone first."""
    lie = g.node("Saturate", {"": g.times(g.node("Subtract", {"A": up(g)}, const_b=.35), 2.2)})
    cover = g.node("Saturate", {"": g.times(g.node("Subtract", {"A": g.node("Add", {"A": patches, "B": height})}, const_b=.72), 3.)})
    return g.node("LinearInterpolate", {"A": colour, "B": g.rgb(*colour_of), "Alpha": g.times(lie, cover)})


def bark():
    """Dead, wet wood for the trees, roots and thorns."""
    g = Graph("M_fort_bark", root=ROOT + "/Materials")
    base, arm = scan(g, BARK + "_diff"), scan(g, BARK + "_arm")
    colour = g.times(g.times((base, "RGB"), tint(g)), g.rgb(4.36, 5.25, 6.30))
    patches = stains(g, 4.1)
    wet = g.node("LinearInterpolate", {"Alpha": patches}, const_a=1.12, const_b=.66)
    g.out(moss(g, g.times(colour, wet), (.055, .062, .026), g.times((base, "G"), 1.2), patches), "BASE_COLOR")
    g.out((scan(g, BARK + "_nor"), "RGB"), "NORMAL")
    g.out(g.times((arm, "G"), g.node("LinearInterpolate", {"Alpha": patches}, const_a=.95, const_b=.62)), "ROUGHNESS")
    g.out((arm, "R"), "AMBIENT_OCCLUSION")
    g.out(.32, "SPECULAR")
    return g.finish()


def rock():
    g = Graph("M_fort_rock", root=ROOT + "/Materials")
    base = scan(g, ROCK + "_diff")
    colour = g.times(g.times((base, "RGB"), tint(g)), g.rgb(4.73, 6.45, 8.60))
    patches = stains(g, 6.3)
    wet = g.node("LinearInterpolate", {"Alpha": patches}, const_a=1.10, const_b=.64)
    g.out(moss(g, g.times(colour, wet), (.070, .076, .030), g.times((base, "G"), 1.1), patches), "BASE_COLOR")
    g.out((scan(g, ROCK + "_nor_gl"), "RGB"), "NORMAL")
    g.out(g.node("LinearInterpolate", {"Alpha": patches}, const_a=.92, const_b=.60), "ROUGHNESS")
    g.out(.30, "SPECULAR")
    return g.finish()


def canvas():
    """Heavy sailcloth: the weave shows close by, water stains from afar. Two sided."""
    g = Graph("M_fort_canvas", True, root=ROOT + "/Materials")
    weave = g.node("LinearInterpolate", {"A": g.rgb(1., 1., 1.), "B": g.times((scan(g, LINEN + "_diff"), "RGB"), g.rgb(2.75, 3.25, 4.40))}, const_alpha=.45)
    grime = g.node("LinearInterpolate", {"Alpha": stains(g, 3.3)}, const_a=.95, const_b=.50)
    g.out(g.times(g.times(weave, tint(g)), grime), "BASE_COLOR")
    g.out((scan(g, LINEN + "_nor_gl"), "RGB"), "NORMAL")
    g.out(.93, "ROUGHNESS")
    g.out(.15, "SPECULAR")
    return g.finish()


def mud():
    """Churned wet soil and puddles for the yards. Painted by World/DBOutlawCamp.cpp: red shade, green damp, blue water, alpha cover."""
    g = Graph("M_fort_mud", False, .34, root=ROOT + "/Materials")
    paint = g.node("VertexColor")
    place = g.node("ComponentMask", {"": g.node("WorldPosition")}, r=True, g=True, b=False, a=False)
    near, wide = g.node("Divide", {"A": place}, const_b=290.), g.node("Divide", {"A": place}, const_b=1310.)
    base, broad = scan(g, MUD + "_diff", near), scan(g, MUD + "_diff", wide)
    arm, bump = scan(g, MUD + "_arm", near), scan(g, MUD + "_nor_gl", near)
    # The scan is nearly black and red: lifted to the grey-brown of the picture.
    # Water fills the low parts of the scan first, so puddles get ragged shores.
    water = g.node("Saturate", {"": g.node("Subtract", {"A": g.times((paint, "B"), 2.9), "B": g.times((base, "R"), 11.)})})
    macro = g.node("Add", {"A": g.times((broad, "R"), 7.)}, const_b=.68)
    soil = g.times(g.times(g.times((base, "RGB"), g.rgb(2.4, 3.4, 5.6)), macro), (paint, "R"))
    soil = g.times(soil, g.node("LinearInterpolate", {"Alpha": (paint, "G")}, const_a=1.05, const_b=.50))
    g.out(g.times(soil, g.node("LinearInterpolate", {"Alpha": water}, const_a=1., const_b=.32)), "BASE_COLOR")
    g.out(g.times((paint, "A"), g.node("Add", {"A": g.times((base, "R"), 7.)}, const_b=.38)), "OPACITY_MASK")
    g.out(g.node("LinearInterpolate", {"A": (bump, "RGB"), "B": g.rgb(0., 0., 1.), "Alpha": water}), "NORMAL")
    rough = g.times((arm, "G"), g.node("LinearInterpolate", {"Alpha": (paint, "G")}, const_a=1., const_b=.52))
    g.out(g.node("LinearInterpolate", {"A": rough, "Alpha": water}, const_b=.09), "ROUGHNESS")
    g.out(g.node("LinearInterpolate", {"Alpha": water}, const_a=.34, const_b=.50), "SPECULAR")
    return g.finish()


def bring(name):
    pipeline = u.load_asset("/Interchange/Pipelines/DefaultGLTFAssetsPipeline")
    options = pipeline.get_editor_property("mesh_pipeline")
    options.set_editor_property("combine_static_meshes_behavior", u.InterchangeCombineStaticMeshesBehavior.DO_NOT_COMBINE)
    pipeline.get_editor_property("material_pipeline").set_editor_property("import_materials", False)
    stack = u.InterchangePipelineStackOverride()
    stack.add_pipeline(pipeline)
    stack.add_pipeline(u.load_asset("/Interchange/Pipelines/DefaultGLTFPipeline"))
    task = u.AssetImportTask()
    task.filename = str(SOURCE / "models" / (name + ".glb"))
    task.destination_path = ROOT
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


def finish(name):
    final = f"{ROOT}/{name}/StaticMeshes/{name}"                           # where World/DBGallowsFort.cpp looks
    if lib.does_asset_exist(final) and not FRESH and lib.get_metadata_tag(u.load_asset(final), "GallowsEdition") == EDITION:
        return False
    kit = bring(name)
    parts = [kit.get(name + s) for s in ("", "_lod1", "_lod2")]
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
    for level in (1, 2):
        if meshes.set_lod_from_static_mesh(mesh, level, parts[level], 0, True) != level:
            raise RuntimeError(f"Could not add level {level} to {name}")
    reach = mesh.get_bounds().sphere_radius / 100.
    steps = (26. + reach * 1.6, 70. + reach * 3.)                          # metres to the middle and far versions
    if not meshes.set_lod_screen_sizes(mesh, [2.] + [1.78 * reach / d for d in steps]):
        raise RuntimeError("Could not set detail distances for " + name)
    if mesh.get_path_name().split(".")[0] != final:
        raise RuntimeError("Imported to an unexpected place: " + mesh.get_path_name())
    lib.set_metadata_tag(mesh, "GallowsEdition", EDITION)
    if not lib.save_loaded_asset(mesh, False):
        raise RuntimeError("Cannot save " + name)
    u.log("Gallows piece %s: triangles %s, slots %s, reach %.1f m" % (name, [mesh.get_num_triangles(i) for i in range(meshes.get_lod_count(mesh))],
          [str(s.material_slot_name) for s in mesh.get_editor_property("static_materials")], reach))
    return True


mud()
materials = {"fort_bark": bark(), "fort_rock": rock(), "fort_canvas": canvas()}
for shared in ("town_wood", "town_iron", "town_cloth", "town_flame", "town_shade", "town_rubble", "town_stone"):
    materials[shared] = u.load_asset(f"{TOWNS}/Materials/M_{shared}")
    if not materials[shared]:
        raise RuntimeError("Missing M_" + shared + ". Run build-towns.bat first")
    if not materials[shared].get_editor_property("used_with_instanced_static_meshes"):
        raise RuntimeError("M_" + shared + " cannot be drawn in batches. Run build-towns.bat again")
names = sorted(p.stem for p in (SOURCE / "models").glob("*.glb"))
if len(names) != 37:
    raise RuntimeError("Expected 37 models in SourceAssets/Gallows/models, found %d" % len(names))
fresh = 0
for number, name in enumerate(names):
    if finish(name):
        fresh += 1
        if number % 6 == 5:
            u.SystemLibrary.collect_garbage()                              # the PC has little memory to spare
u.log("Gallows fort ready: %d pieces, %d imported now" % (len(names), fresh))
