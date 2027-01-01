"""Import the rooms inside the town houses, their doors and their materials. Run through build-rooms.bat with Unreal closed.

Sources: SourceAssets/TownRooms (rooms/*.glb, doors/*.glb, textures/*). Writes only /Game/LightBlade/Towns/Rooms.
Finished pieces are kept, so a stopped run can be started again. -FreshRooms imports every piece again.
UV 0 lays the scan in metres, UV 1 picks the colour from the town table, UV 2 holds the light of lamps, hearth and windows.
Run prepare_towns.py first: the rooms share its table and its wall scans.
"""
from pathlib import Path
import os
import unreal as u
import sys

PROJECT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
sys.path.insert(0, str(PROJECT / "tools"))
from deepwood_graph import Graph, lib, texture

ROOT = "/Game/LightBlade/Towns/Rooms"
TOWN = "/Game/LightBlade/Towns/Buildings/Textures/"
TEX = "/Game/LightBlade/Tex/"
HOUSE = "/Game/LightBlade/Trial/Town/house_a/house_a/Textures/"
OWN = ROOT + "/Textures/"
SOURCE = PROJECT / "SourceAssets/TownRooms"
FRESH = "-freshrooms" in u.SystemLibrary.get_command_line().lower()
meshes = u.get_default_object(u.StaticMeshEditorSubsystem)

# A scan, and what brings its average to white so that the table decides the colour.
SCANS = {
    "town_rubble": (TOWN + "castle_wall_slates", (3.892, 4.478, 5.904)),
    "town_block": (TEX + "medieval_blocks_05", (2.878, 4.1, 6.235)),
    "town_ashlar": (TOWN + "medieval_blocks_03", (5.501, 6.818, 9.563)),
    "town_stone": (TOWN + "medieval_wall_01", (1.698, 2.26, 3.446)),
    "town_paving": (TOWN + "medieval_wall_01", (1.698, 2.26, 3.446)),
    "town_brick": (TOWN + "medieval_red_brick", (4.659, 7.442, 10.407)),
    "town_plaster": (TOWN + "plastered_wall", (2.296, 2.552, 2.988)),
    "town_wood": (TOWN + "rough_wood", (7.143, 7.978, 9.153)),
    "town_slate": (HOUSE + "lb_slate", (6.354, 6.258, 5.978)),
    "town_shingle": (TOWN + "roof_slates_02", (3.522, 4.072, 5.19)),
    "town_thatch": (TOWN + "reed_roof_03", (4.851, 6.388, 9.522)),
    "room_flags": (OWN + "monastery_stone_floor", (7.880, 10.514, 13.617)),
    "room_boards": (OWN + "old_wood_floor", (11.250, 14.829, 18.484)),
    "room_linen": (OWN + "rough_linen", (3.104, 2.413, 1.759)),
    "room_wool": (OWN + "dirty_carpet", (28.605, 34.138, 46.673)),
    "room_hessian": (OWN + "hessian_230", (3.983, 5.207, 8.020)),
    "room_leather": (OWN + "brown_leather", (14.015, 33.693, 74.100)),
    "room_fur": (OWN + "curly_teddy_natural", (1.290, 1.534, 1.850)),
    "room_rug": (OWN + "dirty_carpet", (28.605, 34.138, 46.673)),
    "room_grain": (OWN + "clay_floor_001", (5.679, 8.551, 15.268)),
    "room_bread": (OWN + "clay_floor_001", (5.679, 8.551, 15.268)),
    "room_soot": (TOWN + "medieval_wall_01", (1.698, 2.26, 3.446)),
    "room_char": (TOWN + "rough_wood", (7.143, 7.978, 9.153)),
    "room_paper": (TOWN + "plastered_wall", (2.296, 2.552, 2.988))}
COURSES = {"town_ashlar": 2., "town_brick": 1.}
AGED = {"town_rubble", "town_block", "town_ashlar", "town_stone", "town_brick", "town_plaster", "town_wood", "room_flags", "room_boards"}
# roughness, metal
PLAIN = {"town_iron": (.5, .85), "town_metal": (.34, .9), "town_copper": (.52, .25), "town_shade": (.95, 0.), "town_cloth": (.92, 0.), "town_leaf_stem": (.8, 0.),
         "town_ice": (.12, 0.), "town_water": (.05, 0.), "town_glass": (.10, 0.), "town_pane": (.10, 0.),
         "room_glaze": (.38, 0.), "room_wax": (.5, 0.), "room_steel": (.36, .92), "room_copper": (.28, .95), "room_brass": (.30, .95), "room_glassware": (.12, 0.)}
GLOW = {"room_flame": 12., "town_flame": 9., "room_ember": 5., "room_potion": .55, "room_lampglass": .55}

# Lamps, hearth and sky were worked out once for every corner of the room and travel in the third UV set.
# Fire and Day come from DBRooms.cpp, for each house, every frame.
LIT = """
float fire = Light.x * Light.x * 4. * Fire;
float day = Light.y * Light.y * 2. * Day;
float relief = clamp(dot(Bump, float3(.36, .40, .84)) / .84, .25, 1.5);
return Colour * (float3(1., .50, .20) * fire + float3(.62, .78, 1.) * day) * relief * lerp(.45, 1., Cavity);
"""
# Smoke and years: uneven, never the same on two walls, and no rain or moss under a roof.
INSIDE = """
float cloud = Wide.r * .6 + Near.r * .4;
return Colour * lerp(float3(.74, .69, .62), float3(1.10, 1.09, 1.07), smoothstep(.22, .72, cloud));
"""
added = set()


mended = set()


def colours(path, found):
    """Unreal takes a pale bluish cloth for a normal map. Say that it is a plain picture."""
    if path.stem.endswith(("_nor_gl", "_arm")) or found.get_editor_property("compression_settings") != u.TextureCompressionSettings.TC_NORMALMAP:
        return
    found.set_editor_property("compression_settings", u.TextureCompressionSettings.TC_DEFAULT)
    found.set_editor_property("srgb", True)
    found.set_editor_property("lod_group", u.TextureGroup.TEXTUREGROUP_WORLD)
    if not lib.save_loaded_asset(found, False):
        raise RuntimeError("Cannot save " + path.stem)
    mended.add(path.stem)
    u.log("Room picture %s was taken for a normal map, mended" % path.stem)


def picture(path):
    name = OWN + path.stem
    if lib.does_asset_exist(name) and not FRESH:
        return colours(path, texture(name))
    task = u.AssetImportTask()
    task.filename, task.destination_path = str(path), ROOT + "/Textures"
    task.automated = task.replace_existing = True
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    found, t = texture(name), u.TextureCompressionSettings
    if path.stem.endswith("_nor_gl"):
        found.set_editor_property("srgb", False)
        found.set_editor_property("compression_settings", t.TC_NORMALMAP)
        found.set_editor_property("flip_green_channel", True)              # drawn the OpenGL way
    elif path.stem.endswith("_arm"):
        found.set_editor_property("srgb", False)
        found.set_editor_property("compression_settings", t.TC_MASKS)
    else:
        colours(path, found)
    if not lib.save_loaded_asset(found, False):
        raise RuntimeError("Cannot save " + name)


def custom(g, title, code, width, given):
    pins = []
    for pin in given:
        one = u.CustomInput()
        one.set_editor_property("input_name", pin)
        pins.append(one)
    kinds = u.CustomMaterialOutputType
    return g.node("Custom", given, code=code, description=title, inputs=pins, output_type={1: kinds.CMOT_FLOAT1, 2: kinds.CMOT_FLOAT2, 3: kinds.CMOT_FLOAT3}[width])


def tint(g):
    path = TOWN + "T_TownTint"
    return (g.node("TextureSample", {"UVs": g.node("TextureCoordinate", coordinate_index=1)}, texture=texture(path),
                   sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR), "RGB")


def setting(g, name, index, value):
    return g.node("ScalarParameter", parameter_name=name, default_value=value, use_custom_primitive_data=True, primitive_data_index=index)


def lit(g, colour, bump=None, cavity=None):
    return custom(g, "Room light", LIT, 3, {"Colour": colour, "Light": g.node("TextureCoordinate", coordinate_index=2), "Fire": setting(g, "Fire", 0, .7), "Day": setting(g, "Day", 1, 1.),
                                            "Bump": bump or g.rgb(0., 0., 1.), "Cavity": cavity or g.node("Constant", r=1.)})


def scanned(name, scan, gain):
    """Walls, floors, cloth: a neutral scan times the table colour. Props: their own colours."""
    door = name.endswith("_door")
    g = Graph("M_in_" + name, root=ROOT + "/Materials")
    base = name[:-5] if door else name
    uv = g.node("TextureCoordinate")
    if base in COURSES:
        uv = custom(g, "Courses", "float2 P = UV * %.1f; P.x += floor(P.y) * .382; return P;" % COURSES[base], 2, {"UV": uv})
    if base == "town_thatch":
        uv = custom(g, "Reed", "float t = frac(UV.y / 1.44) * 1.44; return float2(UV.x, abs(t - .72) + .27);", 2, {"UV": uv})
    def look(suffix, kind=None):
        path = scan + suffix
        return g.node("TextureSample", {"UVs": uv}, texture=texture(path), sampler_type=kind or g.kind(path))
    colour = g.times(g.times((look("_diff"), "RGB"), tint(g)), g.rgb(*gain))
    if base in AGED:
        place = g.node("WorldPosition")
        where = g.node("AppendVector", {"A": g.node("DotProduct", {"A": place, "B": g.rgb(.01, -.0087, 0.)}), "B": g.node("DotProduct", {"A": place, "B": g.rgb(.004, .005, -.01)})})
        path = TOWN + "T_TownWear"
        wide, near = ((g.node("TextureSample", {"UVs": g.times(where, 1. / m)}, texture=texture(path), sampler_type=g.kind(path)), "RGB") for m in (7.3, 2.9))
        colour = custom(g, "Inside", INSIDE, 3, {"Colour": colour, "Wide": wide, "Near": near})
    bump = cavity = None
    if lib.does_asset_exist(scan + "_arm"):
        arm = look("_arm")
        cavity = (arm, "R")
        g.out((arm, "G"), "ROUGHNESS")
        if name.startswith("pr_"):
            g.out((arm, "B"), "METALLIC")
    else:
        g.out(.7, "ROUGHNESS")
    if lib.does_asset_exist(scan + "_nor_gl"):
        bump = (look("_nor_gl", u.MaterialSamplerType.SAMPLERTYPE_NORMAL), "RGB")
        g.out(bump, "NORMAL")
    g.out(colour, "BASE_COLOR")
    g.out(.28, "SPECULAR")
    if not door:                                                           # doors hang in the street's own light
        g.out(lit(g, colour, bump, cavity), "EMISSIVE_COLOR")
        g.out(.12, "AMBIENT_OCCLUSION")                                    # the open sky does not reach in here, the painted light does
    return g.finish()


def plain(name, rough, metal):
    door = name.endswith("_door")
    g = Graph("M_in_" + name, name == "town_cloth", root=ROOT + "/Materials")
    colour = tint(g)
    g.out(colour, "BASE_COLOR")
    g.out(float(rough), "ROUGHNESS")
    g.out(float(metal), "METALLIC")
    if not door:
        g.out(lit(g, colour), "EMISSIVE_COLOR")
        g.out(.12, "AMBIENT_OCCLUSION")
    return g.finish()


def glowing(name, power):
    g = Graph("M_in_" + name, root=ROOT + "/Materials")
    colour = tint(g)
    g.out(colour, "BASE_COLOR")
    g.out(.3, "ROUGHNESS")
    g.out(.12, "AMBIENT_OCCLUSION")
    g.out(g.times(g.times(colour, power / .7), setting(g, "Fire", 0, .7)), "EMISSIVE_COLOR")
    return g.finish()


def window():
    """Clear old glass. The street shows through it, and it catches a little light."""
    g = Graph("M_in_room_glass", root=ROOT + "/Materials")
    g.mat.set_editor_property("blend_mode", u.BlendMode.BLEND_TRANSLUCENT)
    colour = tint(g)
    g.out(colour, "BASE_COLOR")
    g.out(.1, "ROUGHNESS")
    g.out(.16, "OPACITY")
    g.out(lit(g, colour), "EMISSIVE_COLOR")
    return g.finish()


def leaves():
    g = Graph("M_in_town_leaf", True, .33, root=ROOT + "/Materials")
    path = TOWN + "card_leaf"
    leaf = g.node("TextureSample", texture=texture(path), sampler_type=g.kind(path))
    colour = g.times(g.times((leaf, "RGB"), tint(g)), g.rgb(7., 5., 11.))
    g.out(colour, "BASE_COLOR")
    g.out((leaf, "A"), "OPACITY_MASK")
    g.out(.7, "ROUGHNESS")
    g.out(.12, "AMBIENT_OCCLUSION")
    g.out(lit(g, colour), "EMISSIVE_COLOR")
    return g.finish()


def material(slot, door):
    """Made the first time a piece asks for it."""
    key = slot + "_door" if door else slot
    path = f"{ROOT}/Materials/M_in_{key}"
    if key in added or (lib.does_asset_exist(path) and not FRESH):
        added.add(key)
        return u.load_asset(path)
    if slot == "room_glass":
        made = window()
    elif slot == "town_leaf":
        made = leaves()
    elif slot in GLOW:
        made = glowing(slot, GLOW[slot])
    elif slot in PLAIN:
        made = plain(key, *PLAIN[slot])
    elif slot in SCANS:
        made = scanned(key, *SCANS[slot])
    elif slot.startswith("pr_"):
        made = scanned(key, OWN + slot, (1., 1., 1.))
    else:
        raise RuntimeError("No material for " + slot)
    added.add(key)
    return made


def bring(path):
    pipeline = u.load_asset("/Interchange/Pipelines/DefaultGLTFAssetsPipeline")
    options = pipeline.get_editor_property("mesh_pipeline")
    options.set_editor_property("combine_static_meshes_behavior", u.InterchangeCombineStaticMeshesBehavior.DO_NOT_COMBINE)
    pipeline.get_editor_property("material_pipeline").set_editor_property("import_materials", False)
    stack = u.InterchangePipelineStackOverride()
    stack.add_pipeline(pipeline)
    stack.add_pipeline(u.load_asset("/Interchange/Pipelines/DefaultGLTFPipeline"))
    task = u.AssetImportTask()
    task.filename, task.destination_path = str(path), ROOT
    task.automated = task.replace_existing = True
    task.save = False
    task.options = stack
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    for one in task.get_editor_property("imported_object_paths"):
        asset = u.load_asset(one)
        if isinstance(asset, u.StaticMesh):
            return asset
    raise RuntimeError("Nothing came in from " + str(path))


def finish(path, door):
    name = path.stem
    final = f"{ROOT}/{name}/StaticMeshes/{name}"                           # where DBRooms.cpp looks
    if lib.does_asset_exist(final) and not FRESH:
        return False                                                       # not loaded: seventy of them fill the memory
    mesh = bring(path)
    if mesh.get_path_name().split(".")[0] != final:
        raise RuntimeError("Imported to an unexpected place: " + mesh.get_path_name())
    for index, slot in enumerate(list(mesh.get_editor_property("static_materials"))):
        mesh.set_material(index, material(str(slot.material_slot_name).split(".")[0], door))
    build = meshes.get_lod_build_settings(mesh, 0)
    build.set_editor_property("generate_lightmap_u_vs", False)             # would overwrite the light channel
    build.set_editor_property("use_full_precision_u_vs", not door)         # the painted light needs fine steps in the dark
    meshes.set_lod_build_settings(mesh, 0, build)
    if meshes.get_num_uv_channels(mesh, 0) < (2 if door else 3):
        raise RuntimeError(f"{name} lost its light channel")
    nanite = mesh.get_editor_property("nanite_settings")
    nanite.set_editor_property("enabled", False)
    meshes.set_nanite_settings(mesh, nanite, True)
    slots = [str(s.material_slot_name).split(".")[0] for s in mesh.get_editor_property("static_materials")]
    for section in range(mesh.get_num_sections(0)):
        if slots[meshes.get_lod_material_slot(mesh, 0, section)] in ("room_glass", "room_flame"):
            meshes.enable_section_cast_shadow(mesh, False, 0, section)     # sunlight falls in through the panes
    if not lib.save_loaded_asset(mesh, False):
        raise RuntimeError("Cannot save " + name)
    u.log("Room piece %s: %d triangles, %d materials" % (name, mesh.get_num_triangles(0), len(mesh.get_editor_property("static_materials"))))
    return True


for path in sorted((SOURCE / "textures").glob("*.jpg")):                   # Poly Haven scans, CC0, see SOURCES.md there
    picture(path)
rooms, doors = sorted((SOURCE / "rooms").glob("*.glb")), sorted((SOURCE / "doors").glob("*.glb"))
for slot, (scan, _) in SCANS.items():
    if scan.rsplit("/", 1)[-1] + "_diff" in mended and lib.does_asset_exist(f"{ROOT}/Materials/M_in_{slot}"):
        scanned(slot, *SCANS[slot])                                        # its picture changed kind, so make it again
fresh, later = 0, 0
LIMIT = int(os.environ.get("LIGHTBLADE_ROOMS_AT_ONCE", "0"))               # 0 is all. Start again for the next ones
for number, (path, door) in enumerate([(p, True) for p in doors] + [(p, False) for p in rooms]):
    if LIMIT and fresh >= LIMIT:
        later += not lib.does_asset_exist(f"{ROOT}/{path.stem}/StaticMeshes/{path.stem}")
        continue
    fresh += finish(path, door)
    if number % 5 == 4:
        u.SystemLibrary.collect_garbage()                                  # the PC has little memory to spare
if later:
    u.log("Town rooms: %d still to come, run this again" % later)
else:
    u.log("Town rooms ready: %d rooms, %d doors, %d materials, %d pieces imported now" % (len(rooms), len(doors), len(added), fresh))
