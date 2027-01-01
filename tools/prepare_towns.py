"""Import every town's buildings and make their materials. Run through build-towns.bat with Unreal closed.

Sources: SourceAssets/TownBuildings (models/*.glb, textures/*). Writes only /Game/LightBlade/Towns/Buildings.
Finished pieces are kept, so a stopped run can be started again; pass -FreshTowns to import everything again.
UV 0 lays the scan in metres. UV 1 points into one small colour table that gives each brick, slate and board its colour.
"""
from pathlib import Path
import unreal as u
import sys

PROJECT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
sys.path.insert(0, str(PROJECT / "tools"))
from deepwood_graph import Graph, lib, texture

ROOT = "/Game/LightBlade/Towns/Buildings"
SOURCE = PROJECT / "SourceAssets/TownBuildings"
TEX = "/Game/LightBlade/Tex/"
HOUSE = "/Game/LightBlade/Trial/Town/house_a/house_a/Textures/"
FRESH = "-freshtowns" in u.SystemLibrary.get_command_line().lower()
# -ReopenTowns imports only the houses named in models/open.txt again: the same houses, with an open doorway for the rooms inside.
OPENED = set((SOURCE / "models/open.txt").read_text().split()) if (SOURCE / "models/open.txt").exists() else set()
REOPEN = "-reopentowns" in u.SystemLibrary.get_command_line().lower()
AGAIN = set((SOURCE / "models/again.txt").read_text().split()) if (SOURCE / "models/again.txt").exists() else set()   # -ReopenTowns imports these again too
meshes = u.get_default_object(u.StaticMeshEditorSubsystem)
# Scan, and what brings its average colour to white so that the table decides the colour (tools/townlook.py).
OWN = ROOT + "/Textures/"
SCANS = {
    "town_rubble": (OWN + "castle_wall_slates", (3.892, 4.478, 5.904)),
    "town_block": (TEX + "medieval_blocks_05", (2.878, 4.1, 6.235)),
    "town_ashlar": (OWN + "medieval_blocks_03", (5.501, 6.818, 9.563)),
    "town_stone": (OWN + "medieval_wall_01", (1.698, 2.26, 3.446)),
    "town_paving": (OWN + "medieval_wall_01", (1.698, 2.26, 3.446)),       # Frostmere's flagstones, always with some snow on them
    "town_brick": (OWN + "medieval_red_brick", (4.659, 7.442, 10.407)),
    "town_plaster": (OWN + "plastered_wall", (2.296, 2.552, 2.988)),
    "town_wood": (OWN + "rough_wood", (7.143, 7.978, 9.153)),
    "town_slate": (HOUSE + "lb_slate", (6.354, 6.258, 5.978)),
    "town_shingle": (OWN + "roof_slates_02", (3.522, 4.072, 5.19)),
    "town_thatch": (OWN + "reed_roof_03", (4.851, 6.388, 9.522))}
COURSES = {"town_ashlar": 2., "town_brick": 1.}                            # repeats of the scan per texture unit
PLAIN = {"town_glass": (.10, .3), "town_pane": (.10, .3), "town_iron": (.5, .85), "town_metal": (.34, .9), "town_copper": (.52, .25), "town_shade": (.95, 0.),
         "town_cloth": (.92, 0.), "town_ice": (.12, 0.), "town_flame": (.6, 0.), "town_water": (.05, 0.), "town_dome_glow": (.12, .1)}


def picture(name, kind):
    path = ROOT + "/Textures/" + Path(name).stem
    if lib.does_asset_exist(path) and not FRESH:
        return texture(path)
    task = u.AssetImportTask()
    task.filename = str(SOURCE / "textures" / name)
    task.destination_path = ROOT + "/Textures"
    task.automated = task.replace_existing = True
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    found, t = texture(path), u.TextureCompressionSettings
    if kind == "normal":
        found.set_editor_property("srgb", False)
        found.set_editor_property("compression_settings", t.TC_NORMALMAP)
        found.set_editor_property("flip_green_channel", True)              # drawn the OpenGL way
    elif kind == "data":
        found.set_editor_property("srgb", False)
        found.set_editor_property("compression_settings", t.TC_MASKS)
    elif kind == "table":                                                  # exact colours: no blending, no smaller copies
        found.set_editor_property("srgb", True)
        found.set_editor_property("compression_settings", t.TC_EDITOR_ICON)
        found.set_editor_property("mip_gen_settings", u.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        found.set_editor_property("filter", u.TextureFilter.TF_NEAREST)
        found.set_editor_property("never_stream", True)
        for side in ("address_x", "address_y"):
            found.set_editor_property(side, u.TextureAddress.TA_CLAMP)
    if not lib.save_loaded_asset(found, False):
        raise RuntimeError("Cannot save " + path)
    return found


def tint(g):
    return (g.node("TextureSample", {"UVs": g.node("TextureCoordinate", coordinate_index=1)}, texture=table,
                   sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR), "RGB")


# Damp foot, rain, moss, lichen, fallen plaster. Same numbers and sums as wear() in tools/townlook.py.
WEAR = {
    "town_rubble": (.60, .20, .8, .35, 0.), "town_block": (.60, .24, .8, .35, 0.), "town_ashlar": (.65, .36, .8, .30, 0.),
    "town_stone": (.50, .30, .9, .40, 0.), "town_brick": (.55, .26, .5, .20, 0.), "town_plaster": (.70, .24, 0., 0., 1.),
    "town_wood": (.40, .20, .35, 0., 0.), "town_slate": (0., .20, .38, .55, 0.), "town_shingle": (0., .20, .38, .55, 0.),
    "town_thatch": (0., .30, .55, 0., 0.), "town_paving": (0., 0., .12, .25, 0.)}
# Tuned in the game: walls in shade came out almost black, and the plaster too white.
LIFT = {"town_rubble": (1.50, 1.48, 1.44), "town_block": (1.42, 1.40, 1.38), "town_wood": (1.62, 1.56, 1.50), "town_ashlar": (1.10, 1.10, 1.10),
        "town_stone": (1.10, 1.10, 1.10), "town_plaster": (1., .95, .85)}
AGEING = """
float3 C = Colour;
float cloud = Wide.r * .6 + Near.r * .4;
float bare = saturate((Near.r * .94 + Near.b * .06 - .87) * 16.) * saturate(Wide.r * 4. - 1.2) * How.x;
C = lerp(C, Brick * float3(1.05, 1., .92), bare);
C = lerp(C, C * float3(.80, .66, .46), saturate((cloud - .30) * 1.7) * How.z);
float run = Run.g * .7 + Near.g * .3;
C = lerp(C, C * float3(.56, .50, .43), saturate((run * (Wide.r + .55) - .50) * 1.6) * saturate(Near.r * 1.9 - .25) * Wet.y);
C = lerp(C, C * float3(.56, .56, .45), saturate(cloud + .75 - Height * .0085) * Wet.x);
C = lerp(C, float3(.30, .29, .21), saturate((Near.b - .86) * 12.) * saturate((Wide.r - .35) * 2.5) * How.y);
C = lerp(C, float3(.052, .066, .020), saturate((cloud * .75 + Near.b * .3 - .56) * 4.) * saturate((Up - .12) * 3.) * Wet.z);
return C;
"""
# Soft lying snow over slates and shingles: nearly full, thinner where the wind takes it, with the gaps between slates showing.
WINTER = """
float lies = Wide.r * .5 + Near.r * .35 + Near.b * .15 + .21 - (1. - Cavity) * .35;
float snow = smoothstep(.30, .66, lies) * saturate((Up - .30) * 4.);
return lerp(C, float3(.68, .72, .78) * (.93 + .12 * Near.b), snow * .95);
"""
# Small panes, each tilted a little differently, that show some sky or the dim street. In the base colour, so they go dark at night.
PANES = """
float2 cell = floor(UV / .16);
float2 tilt = frac(sin(float2(dot(cell, float2(12.9898, 78.233)), dot(cell, float2(39.346, 11.135)))) * 43758.5453) - .5;
float3 seen = normalize(Mirror + float3(tilt.x, tilt.y, tilt.x + tilt.y) * .38);
float sky = smoothstep(-.05, .60, seen.z);
return lerp(Colour + float3(.022, .019, .015), float3(.17, .22, .27) * (.75 + tilt.x * .6), sky * .8);
"""


def custom(g, title, code, width, given):
    """A few lines of shader code with named inputs."""
    pins = []
    for pin in given:
        one = u.CustomInput()
        one.set_editor_property("input_name", pin)
        pins.append(one)
    kinds = u.CustomMaterialOutputType
    return g.node("Custom", given, code=code, description=title, inputs=pins, output_type={1: kinds.CMOT_FLOAT1, 2: kinds.CMOT_FLOAT2, 3: kinds.CMOT_FLOAT3}[width])


def wear(g, colour, how, cavity=None):
    """Rain streaks, damp feet, moss, lichen and fallen plaster, laid over the whole street so no two walls match."""
    place = g.node("WorldPosition")
    across = g.node("DotProduct", {"A": place, "B": g.rgb(.01, -.0087, 0.)})
    down = g.node("DotProduct", {"A": place, "B": g.rgb(0., 0., -.01)})
    where = g.node("AppendVector", {"A": across, "B": down})
    look = lambda metres: (g.node("TextureSample", {"UVs": g.times(where, 1. / metres)}, texture=ageing, sampler_type=g.kind(ROOT + "/Textures/T_TownWear")), "RGB")
    local = g.node("TransformPosition", {"": place}, transform_source_type=u.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD,
                   transform_type=u.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
    height = g.node("ComponentMask", {"": local}, r=False, g=False, b=True, a=False)
    up = g.node("ComponentMask", {"": g.node("VertexNormalWS")}, r=False, g=False, b=True, a=False)
    brick = colour
    if how[4]:                                                             # shows where the plaster has fallen
        path = OWN + "medieval_red_brick_diff"
        brick = (g.node("TextureSample", {"UVs": g.times(where, .5)}, texture=texture(path), sampler_type=g.kind(path)), "RGB")
    given = {"Brick": brick, "Colour": colour, "Wide": look(13.), "Near": look(5.2), "Run": (g.node("TextureSample", {"UVs": g.node("AppendVector", {"A": g.times(across, 1. / 11.), "B": g.times(down, 1. / 7.3)})},
             texture=ageing, sampler_type=g.kind(ROOT + "/Textures/T_TownWear")), "RGB"), "Height": height, "Up": up, "Wet": g.rgb(*how[:3]), "How": g.rgb(how[4], how[3], how[4])}
    if cavity is None:
        return custom(g, "Ageing", AGEING, 3, given)
    return custom(g, "Winter", AGEING.replace("return C;", "") + (WINTER.replace("+ .21", "- .10") if how == WEAR["town_paving"] else WINTER), 3, given | {"Cavity": cavity})


def smoke():
    g = Graph("M_town_smoke", True, root=ROOT + "/Materials")
    g.mat.set_editor_property("blend_mode", u.BlendMode.BLEND_TRANSLUCENT)
    uv = g.node("TextureCoordinate")
    def drift(wide, tall, speed):
        moved = g.node("AppendVector", {"A": g.times(g.node("ComponentMask", {"": uv}, r=True, g=False, b=False, a=False), wide),
                                        "B": g.node("Add", {"A": g.times(g.node("ComponentMask", {"": uv}, r=False, g=True, b=False, a=False), tall), "B": g.times(g.node("Time"), speed)})})
        chance = g.node("PerInstanceRandom")                               # no two chimneys puff together
        shift = g.node("AppendVector", {"A": g.times(chance, 7.3), "B": g.times(chance, 3.1)})
        return (g.node("TextureSample", {"UVs": g.node("Add", {"A": moved, "B": shift})},
                       texture=ageing, sampler_type=g.kind(ROOT + "/Textures/T_TownWear")), "R")
    thick = custom(g, "Plume", "float t = 1. - UV.y; float side = saturate(1. - abs(frac(UV.x) * 2. - 1.)); return saturate(A * .6 + B * .6 - .32 - t * .22) * smoothstep(0., .75, side) * saturate(t * 9.) * saturate((1. - t) * 1.6) * .62;",
                   1, {"UV": uv, "A": drift(.33, .62, .045), "B": drift(.61, 1.15, .083)})
    g.out(g.rgb(.42, .42, .43), "BASE_COLOR")
    g.out(1., "ROUGHNESS")
    g.out(0., "SPECULAR")
    g.out(thick, "OPACITY")
    return g.finish()


def scanned(name, scan, gain, winter=None):
    g = Graph("M_" + name + ("_snow" if winter else ""), root=ROOT + "/Materials")
    uv = g.node("TextureCoordinate")
    if name in COURSES:                                                    # slide every repeat sideways so no wall shows a pattern
        uv = custom(g, "Courses", "float2 P = UV * %.1f; P.x += floor(P.y) * .382; return P;" % COURSES[name], 2, {"UV": uv})
    if name == "town_thatch":                                              # stay on the reed below the scan's ridge rolls
        u_, v_ = g.node("ComponentMask", {"": uv}, r=True, g=False, b=False, a=False), g.node("ComponentMask", {"": uv}, r=False, g=True, b=False, a=False)
        there = g.node("Frac", {"": g.node("Divide", {"A": v_}, const_b=1.44)})
        back = g.node("Abs", {"": g.node("Subtract", {"A": g.times(there, 1.44)}, const_b=.72)})
        uv = g.node("AppendVector", {"A": u_, "B": g.node("Add", {"A": back}, const_b=.27)})
    def look(suffix, kind=None):
        path = scan + suffix
        return g.node("TextureSample", {"UVs": uv}, texture=texture(path), sampler_type=kind or g.kind(path))
    colour = g.times(g.times((look("_diff"), "RGB"), tint(g)), g.rgb(*(a * b for a, b in zip(gain, LIFT.get(name, (1., 1., 1.))))))
    arm = look("_arm")
    if name in WEAR:
        colour = wear(g, colour, WEAR[name], (arm, "R") if winter or name == "town_paving" else None)
    g.out(colour, "BASE_COLOR")
    g.out((arm, "G"), "ROUGHNESS")
    g.out((arm, "R"), "AMBIENT_OCCLUSION")
    g.out((look("_nor_gl", u.MaterialSamplerType.SAMPLERTYPE_NORMAL), "RGB"), "NORMAL")
    g.out(.28, "SPECULAR")
    return g.finish()


def plain(name, rough, metal):
    g = Graph("M_" + name, name == "town_cloth", root=ROOT + "/Materials")
    colour = tint(g)
    panes = name in ("town_glass", "town_pane")
    g.out(custom(g, "Panes", PANES, 3, {"UV": g.node("TextureCoordinate"), "Colour": colour, "Mirror": g.node("ReflectionVectorWS")}) if panes else colour, "BASE_COLOR")
    g.out(float(rough), "ROUGHNESS")
    g.out(0. if panes else float(metal), "METALLIC")
    if name == "town_flame":
        g.out(g.times(colour, 9.), "EMISSIVE_COLOR")
    elif name == "town_dome_glow":                                         # stained glass, faintly lit from inside
        g.out(g.times(colour, .55), "EMISSIVE_COLOR")
    elif name == "town_cloth":
        phase = g.node("DotProduct", {"A": g.node("WorldPosition"), "B": g.rgb(.013, .011, .009)})
        wave = g.node("Sine", {"": g.node("Add", {"A": phase, "B": g.times(g.node("Time"), 1.7)})}, period=6.283)
        g.out(g.times(wave, g.rgb(1.6, 1.6, .3)), "WORLD_POSITION_OFFSET")
    return g.finish()


def snow():
    g = Graph("M_town_snow", root=ROOT + "/Materials")
    path = OWN + "snow_02"
    colour = g.node("TextureSample", texture=texture(path + "_diff"), sampler_type=g.kind(path + "_diff"))
    g.out(g.times(g.times((colour, "RGB"), tint(g)), g.rgb(2.62, 2.62, 2.62)), "BASE_COLOR")
    g.out((g.node("TextureSample", texture=texture(path + "_nor_gl"), sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL), "RGB"), "NORMAL")
    g.out(.66, "ROUGHNESS")
    return g.finish()


def leaves(card):
    g = Graph("M_town_leaf", True, .33, root=ROOT + "/Materials")
    leaf = g.node("TextureSample", texture=card)
    g.out(g.times(g.times((leaf, "RGB"), tint(g)), g.rgb(7., 5., 11.)), "BASE_COLOR")
    g.out((leaf, "A"), "OPACITY_MASK")
    g.out(.7, "ROUGHNESS")
    g.out(.15, "SPECULAR")
    return g.finish()


def dress(name, mesh):
    """Puts the materials on. The mountain towns get the snowy roofs."""
    for index, slot in enumerate(mesh.get_editor_property("static_materials")):
        key = str(slot.material_slot_name).split(".")[0]
        mesh.set_material(index, materials[key + "_snow" if name.startswith(("ridge_", "frost_")) and key + "_snow" in materials else key])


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
    final = f"{ROOT}/{name}/StaticMeshes/{name}"                           # where DBTownBuildings.cpp looks
    if lib.does_asset_exist(final) and not FRESH and not (REOPEN and name in OPENED | AGAIN):
        if name.startswith(("ridge_", "frost_")):                          # brought in before the snowy roofs existed
            mesh = u.load_asset(final)
            if any(str(s.material_slot_name).split(".")[0] + "_snow" in materials and not (s.material_interface and s.material_interface.get_name().endswith("_snow")) for s in mesh.get_editor_property("static_materials")):
                dress(name, mesh)
                if not lib.save_loaded_asset(mesh, False):
                    raise RuntimeError("Cannot save " + name)
                u.log("Snow on the roofs of " + name)
        return False
    kit = bring(name)
    parts = [kit.get(name + s) for s in ("", "_lod1", "_lod2")]
    if None in parts:
        raise RuntimeError(f"Import lost part of {name}: {sorted(kit)}")
    for mesh in parts:
        dress(name, mesh)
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
    steps = (30. + reach, 78. + reach * 2.2)                               # metres to the middle and far versions
    if not meshes.set_lod_screen_sizes(mesh, [2.] + [1.78 * reach / d for d in steps]):
        raise RuntimeError("Could not set detail distances for " + name)
    if name in OPENED:                                                     # daylight falls through the windows into the rooms
        slots = [str(s.material_slot_name).split(".")[0] for s in mesh.get_editor_property("static_materials")]
        for section in range(mesh.get_num_sections(0)):
            if slots[meshes.get_lod_material_slot(mesh, 0, section)] in ("town_pane", "town_glass"):
                meshes.enable_section_cast_shadow(mesh, False, 0, section)
    if mesh.get_path_name().split(".")[0] != final:
        raise RuntimeError("Imported to an unexpected place: " + mesh.get_path_name())
    if not lib.save_loaded_asset(mesh, False):
        raise RuntimeError("Cannot save " + name)
    u.log("Town piece %s: triangles %s, slots %s, reach %.1f m" % (name, [mesh.get_num_triangles(i) for i in range(meshes.get_lod_count(mesh))],
          [str(s.material_slot_name) for s in mesh.get_editor_property("static_materials")], reach))
    return True


table = picture("T_TownTint.png", "table")
kinds = {"_diff": "colour", "_nor_gl": "normal", "_arm": "data"}
for scan in sorted((SOURCE / "textures").glob("*.jpg")):                   # Poly Haven scans, see SOURCES.md there
    picture(scan.name, next(kind for end, kind in kinds.items() if scan.stem.endswith(end)))
ageing = picture("T_TownWear.png", "data")
materials = {name: scanned(name, *how) for name, how in SCANS.items()}
materials.update({name + "_snow": scanned(name, *SCANS[name], winter=True) for name in ("town_slate", "town_shingle", "town_wood")})
materials.update({name: plain(name, *how) for name, how in PLAIN.items()})
materials["town_smoke"], materials["town_snow"] = smoke(), snow()
materials["town_leaf"] = leaves(picture("card_leaf.png", "colour"))
names = sorted(p.stem for p in (SOURCE / "models").glob("*.glb"))
fresh = 0
for number, name in enumerate(names):
    if finish(name):
        fresh += 1
        if number % 6 == 5:
            u.SystemLibrary.collect_garbage()                              # the PC has little memory to spare
u.log("Town buildings ready: %d pieces, %d imported now" % (len(names), fresh))
