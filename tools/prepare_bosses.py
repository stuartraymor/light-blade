"""Import the three bosses and the pieces of their arenas, and make the arenas' materials. Run through build-bosses.bat with Unreal closed.

Sources: SourceAssets/samples/monsters2/{cathedral_dragon,winged_demon,horned_demon}.glb and SourceAssets/Bosses/models/*.glb.
Writes only /Game/LightBlade/Trial/Monsters2/<boss> and /Game/LightBlade/World/Arenas.
Needs the towns' materials and scans (build-towns.bat), the giant trees' bark and the gorge's rock and water, all in the game already.
Finished pieces are kept, so a stopped run can be started again; pass -FreshBosses to import everything again,
or -Again=temple_floor,temple_rocks for just those pieces.
UV 0 lays the scan in metres. UV 1 points into the towns' colour table.
"""
from pathlib import Path
import unreal as u
import sys

PROJECT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
sys.path.insert(0, str(PROJECT / "tools"))
from deepwood_graph import Graph, lib, texture

ROOT = "/Game/LightBlade/World/Arenas"
SOURCE = PROJECT / "SourceAssets/Bosses"
TOWNS = "/Game/LightBlade/Towns/Buildings"
SCAN = TOWNS + "/Textures/"
BARK = "/Game/LightBlade/World/Deepwood/GiantTrees/Textures/forest_bark"
ROCK = "/Game/LightBlade/World/Gorge/Textures/rock_face_03"
WATER = "/Game/LightBlade/World/Gorge/Textures/T_GorgeWater"
BOSSES = ("cathedral_dragon", "winged_demon", "horned_demon")
PIECES = 38
NORMAL = u.MaterialSamplerType.SAMPLERTYPE_NORMAL
FRESH = "-freshbosses" in u.SystemLibrary.get_command_line().lower()
AGAIN = next((a[7:].split(",") for a in u.SystemLibrary.get_command_line().replace('"', "").split() if a.lower().startswith("-again=")), [])
meshes = u.get_default_object(u.StaticMeshEditorSubsystem)


def scan(g, path, uv=None):
    found = texture(path)
    normal = found.get_editor_property("compression_settings") == u.TextureCompressionSettings.TC_NORMALMAP
    return g.node("TextureSample", {"UVs": uv} if uv else None, texture=found, sampler_type=NORMAL if normal else g.kind(path))


def tint(g):
    """Each stone and pane has its own colour in the towns' table."""
    path = SCAN + "T_TownTint"
    return (g.node("TextureSample", {"UVs": g.node("TextureCoordinate", coordinate_index=1)}, texture=texture(path), sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR), "RGB")


def stains(g, across, down):
    """Slow clouds of damp over the whole place. Stretched downwards they become the runs of water on a wall."""
    path, place = SCAN + "T_TownWear", g.node("WorldPosition")
    where = g.node("AppendVector", {"A": g.times(g.node("DotProduct", {"A": place, "B": g.rgb(.01, -.0087, 0.)}), 1. / across),
                                    "B": g.times(g.node("DotProduct", {"A": place, "B": g.rgb(.004, .003, -.01)}), 1. / down)})
    return (g.node("TextureSample", {"UVs": where}, texture=texture(path), sampler_type=g.kind(path)), "R")


def up(g):
    return g.node("ComponentMask", {"": g.node("VertexNormalWS")}, r=False, g=False, b=True, a=False)


def moss(g, colour, height, patches, much):
    """Grows on what faces the sky, in patches, highest on the raised stone first."""
    lie = g.node("Saturate", {"": g.times(g.node("Subtract", {"A": up(g)}, const_b=.30), 2.)})
    cover = g.node("Saturate", {"": g.times(g.node("Subtract", {"A": g.node("Add", {"A": patches, "B": height})}, const_b=.78), 3.)})
    return g.node("LinearInterpolate", {"A": colour, "B": g.rgb(.050, .066, .020), "Alpha": g.times(g.times(lie, cover), much)})


def stone(name, path, gain, repeats, wet, green, runs, suffix="_nor_gl", arm=True, pools=False):
    """Old, wet masonry: the scan, the stone's own colour, runs of damp that darken and shine, and moss on top.
    With pools, rain stands in the low places of a floor: dark, flat and as smooth as glass."""
    g = Graph("M_" + name, root=ROOT + "/Materials")
    uv = g.node("TextureCoordinate", u_tiling=repeats, v_tiling=repeats)
    base = scan(g, path + "_diff", uv)
    patches, run = stains(g, 4.7, 4.7), stains(g, 3.1, runs)
    damp = g.node("Saturate", {"": g.times(g.node("Subtract", {"A": run}, const_b=.34), 2.6)})
    colour = g.times(g.times((base, "RGB"), tint(g)), g.rgb(*gain))
    colour = g.times(colour, g.node("LinearInterpolate", {"Alpha": damp}, const_a=1.08, const_b=.48))
    colour = moss(g, colour, g.times((base, "G"), 1.3), patches, green)
    relief = (scan(g, path + suffix, uv), "RGB")
    if pools:
        low = g.node("Subtract", {"A": g.node("Add", {"A": g.times(run, .72), "B": g.times(patches, .28)}), "B": g.times((base, "G"), .16)})
        pool = g.times(g.node("Saturate", {"": g.times(g.node("Subtract", {"A": low}, const_b=.57), 9.)}),
                       g.node("Saturate", {"": g.times(g.node("Subtract", {"A": up(g)}, const_b=.90), 14.)}))
        colour = g.times(colour, g.node("LinearInterpolate", {"Alpha": pool}, const_a=.80, const_b=.42))
        relief = g.node("LinearInterpolate", {"A": relief, "B": g.rgb(0., 0., 1.), "Alpha": g.times(pool, .95)})
    g.out(colour, "BASE_COLOR")
    g.out(relief, "NORMAL")
    gloss = g.node("LinearInterpolate", {"Alpha": damp}, const_a=.95, const_b=1. - wet)
    if arm:
        packed = scan(g, path + "_arm", uv)
        rough = g.times((packed, "G"), gloss)
        if pools:
            rough = g.node("LinearInterpolate", {"A": g.times(rough, .72), "Alpha": pool}, const_b=.05)
        g.out(rough, "ROUGHNESS")
        g.out((packed, "R"), "AMBIENT_OCCLUSION")
    else:
        g.out(g.times(gloss, .90), "ROUGHNESS")
    g.out(.34, "SPECULAR")
    return g.finish()


def glowing(name, rough, strength):
    g = Graph("M_" + name, True, root=ROOT + "/Materials")
    colour = tint(g)
    g.out(colour, "BASE_COLOR")
    g.out(float(rough), "ROUGHNESS")
    g.out(g.times(colour, float(strength)), "EMISSIVE_COLOR")
    return g.finish()


def falling():
    """A thin curtain of water, torn into threads. It slides down by the clock and fades where it meets something."""
    g = Graph("M_boss_fall", True, root=ROOT + "/Materials")
    g.mat.set_editor_property("blend_mode", u.BlendMode.BLEND_TRANSLUCENT)
    place, clock = g.node("WorldPosition"), g.node("Time")
    across = g.node("DotProduct", {"A": place, "B": g.rgb(.0083, .0091, 0.)})
    down = g.node("DotProduct", {"A": place, "B": g.rgb(0., 0., .01)})
    def threads(wide, tall, speed):
        there = g.node("AppendVector", {"A": g.times(across, wide), "B": g.node("Add", {"A": g.times(down, -tall), "B": g.times(clock, -speed)})})
        return (g.node("TextureSample", {"UVs": there}, texture=texture(WATER), sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS), "R")
    sheet = g.node("Add", {"A": g.times(threads(.36, .055, .42), .55), "B": g.times(threads(.93, .11, .83), .45)})
    thick = g.node("Saturate", {"": g.times(g.node("Subtract", {"A": sheet}, const_b=.40), 2.5)})
    gap = g.node("Subtract", {"A": g.node("SceneDepth"), "B": g.node("PixelDepth")})
    g.out(g.times(g.times(thick, .74), g.node("Saturate", {"": g.times(gap, 1. / 70.)})), "OPACITY")
    g.out(g.node("LinearInterpolate", {"A": g.rgb(.34, .45, .52), "B": g.rgb(.80, .88, .94), "Alpha": thick}), "BASE_COLOR")
    g.out(.34, "ROUGHNESS")
    g.out(.25, "SPECULAR")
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
    pipeline.get_editor_property("material_pipeline").set_editor_property("import_materials", True)   # the bosses bring their own
    return found


def finish(name):
    final = f"{ROOT}/{name}/StaticMeshes/{name}"                           # where World/DBTitanArenas.cpp looks
    if lib.does_asset_exist(final) and not FRESH and name not in AGAIN:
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
    steps = (34. + reach * 1.6, 80. + reach * 3.)                          # metres to the middle and far versions
    if not meshes.set_lod_screen_sizes(mesh, [2.] + [1.78 * reach / d for d in steps]):
        raise RuntimeError("Could not set detail distances for " + name)
    if mesh.get_path_name().split(".")[0] != final:
        raise RuntimeError("Imported to an unexpected place: " + mesh.get_path_name())
    if not lib.save_loaded_asset(mesh, False):
        raise RuntimeError("Cannot save " + name)
    u.log("Arena piece %s: triangles %s, slots %s, reach %.1f m" % (name, [mesh.get_num_triangles(i) for i in range(meshes.get_lod_count(mesh))],
          [str(s.material_slot_name) for s in mesh.get_editor_property("static_materials")], reach))
    return True


def sculpt(name):
    """As tools/import_monsters2.py does for the other monsters, but only for this one."""
    final = f"/Game/LightBlade/Trial/Monsters2/{name}/{name}/SkeletalMeshes/{name}"
    if lib.does_asset_exist(final) and not FRESH:
        return False
    from import_trial import bring as bring_creature
    levels = u.get_editor_subsystem(u.SkeletalMeshEditorSubsystem)
    listed = getattr(levels, "list_lo_ds", None) or levels.list_lods
    mesh = bring_creature(f"Monsters2/{name}", f"monsters2/{name}", u.SkeletalMesh)
    if not mesh.get_path_name().startswith(final):
        raise RuntimeError(f"{name} landed at {mesh.get_path_name()}, the game looks in {final}")
    if len(listed(mesh)) == 1 and not levels.regenerate_lod(mesh, 3, False, False):
        raise RuntimeError(f"Reduction failed for {name}")
    for index, size in ((1, .16), (2, .06)):
        levels.set_lod_properties(mesh, index, {"ScreenSize": f"(Default={size:.6f})", "LODHysteresis": "0.025000"})
    lib.save_loaded_asset(mesh, False)
    for path in lib.list_assets(f"/Game/LightBlade/Trial/Monsters2/{name}", recursive=True):
        found = lib.load_asset(path)
        if isinstance(found, u.Texture2D):
            found.set_editor_property("max_texture_size", 2048)
            lib.save_loaded_asset(found, False)
    u.log(f"Boss {name} " + " / ".join(str(l.num_triangles) for l in listed(mesh)))
    return True


names = sorted(p.stem for p in (SOURCE / "models").glob("*.glb"))
if len(names) != PIECES:
    raise RuntimeError("Expected %d models in SourceAssets/Bosses/models, found %d" % (PIECES, len(names)))
for boss in BOSSES:
    if not (PROJECT / "SourceAssets/samples/monsters2" / (boss + ".glb")).exists():
        raise RuntimeError("Missing SourceAssets/samples/monsters2/" + boss + ".glb")
# The bosses first: they use the importer's own materials, which the arena pieces switch off.
for boss in BOSSES:
    sculpt(boss)
    u.SystemLibrary.collect_garbage()

materials = {
    "boss_wall": stone("boss_wall", SCAN + "medieval_blocks_03", (5.54, 6.82, 9.44), 2., .55, .80, 11.),
    "boss_stone": stone("boss_stone", SCAN + "medieval_wall_01", (1.72, 2.26, 3.36), 1., .60, .70, 9.),
    "boss_flag": stone("boss_flag", SCAN + "medieval_wall_01", (1.72, 2.26, 3.36), 1., .78, .35, 3.1, pools=True),
    "boss_rock": stone("boss_rock", ROCK, (4.65, 6.85, 10.34), 1., .62, .55, 12., arm=False),
    "boss_bark": stone("boss_bark", BARK, (4.36, 5.25, 6.30), 1., .45, .80, 3.7, suffix="_nor"),
    "boss_glass": glowing("boss_glass", .15, 1.7), "boss_ember": glowing("boss_ember", .7, 8.), "boss_warm": glowing("boss_warm", .6, 2.6), "boss_fall": falling()}
for shared in ("town_slate", "town_wood", "town_iron", "town_flame", "town_shade", "town_snow"):
    materials[shared] = u.load_asset(f"{TOWNS}/Materials/M_{shared}")
    if not materials[shared]:
        raise RuntimeError("Missing M_" + shared + ". Run build-towns.bat first")
    if not materials[shared].get_editor_property("used_with_instanced_static_meshes"):
        raise RuntimeError("M_" + shared + " cannot be drawn in batches. Run build-towns.bat again")
fresh = 0
for number, name in enumerate(names):
    if finish(name):
        fresh += 1
        if number % 6 == 5:
            u.SystemLibrary.collect_garbage()                              # the PC has little memory to spare
u.log("Bosses ready: 3 bosses, %d arena pieces, %d imported now" % (len(names), fresh))
