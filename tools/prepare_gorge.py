"""Import the rock faces, falls, ice and bridges and make their materials. Run through build-gorge.bat with Unreal closed.

Sources: SourceAssets/Gorge (models/*.glb, textures/*). Writes only /Game/LightBlade/World/Gorge. Bridges use the towns'
materials, so the town buildings must be imported first. Finished pieces are kept; pass -FreshGorge to import all again.
Cliffs and falls carry their weights in UV 1 and UV 2 (importers change vertex colours).
"""
from pathlib import Path
import sys
import unreal as u

PROJECT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
sys.path.insert(0, str(PROJECT / "tools"))
from deepwood_graph import Graph, lib, texture

ROOT = "/Game/LightBlade/World/Gorge"
TOWN = "/Game/LightBlade/Towns/Buildings/Materials/M_"
SOURCE = PROJECT / "SourceAssets/Gorge"
FRESH = "-freshgorge" in u.SystemLibrary.get_command_line().lower()
meshes = u.get_default_object(u.StaticMeshEditorSubsystem)
S = u.MaterialSamplerType


def picture(name):
    stem = Path(name).stem
    path = f"{ROOT}/Textures/{stem}"
    if lib.does_asset_exist(path) and not FRESH:
        return texture(path)
    task = u.AssetImportTask()
    task.filename = str(SOURCE / "textures" / name)
    task.destination_path = ROOT + "/Textures"
    task.automated = task.replace_existing = True
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    found, t = texture(path), u.TextureCompressionSettings
    if stem.endswith("_nor_gl"):
        found.set_editor_property("srgb", False)
        found.set_editor_property("compression_settings", t.TC_NORMALMAP)
        found.set_editor_property("flip_green_channel", True)
    elif stem == "T_GorgeWater":
        found.set_editor_property("srgb", False)
        found.set_editor_property("compression_settings", t.TC_MASKS)
    if not lib.save_loaded_asset(found, False):
        raise RuntimeError("Cannot save " + path)
    return found


def code(g, title, text, width, given):
    pins = []
    for pin in given:
        one = u.CustomInput()
        one.set_editor_property("input_name", pin)
        pins.append(one)
    k = u.CustomMaterialOutputType
    return g.node("Custom", given, code=text, description=title, inputs=pins, output_type={1: k.CMOT_FLOAT1, 2: k.CMOT_FLOAT2, 3: k.CMOT_FLOAT3}[width])


def ground(g):
    """Where a point is in the world, as plain numbers. World positions are double-width and custom shader text
    cannot take them. The difference of two of them comes out as an ordinary one, so take the place from twice itself."""
    place = g.node("WorldPosition")
    return g.node("Subtract", {"A": g.node("Multiply", {"A": place}, const_b=2.), "B": place})


def sides(g, name, metres, kind):
    """One picture laid from the east, from the south and from above."""
    where = ground(g)
    out = []
    for take in ("return float2(P.y, -P.z) / M;", "return float2(P.x, -P.z) / M;", "return P.xy / M;"):
        uv = code(g, "Side", take, 2, {"P": where, "M": g.node("Constant", r=metres * 100.)})
        out.append((g.node("TextureSample", {"UVs": uv}, texture=texture(f"{ROOT}/Textures/{name}"), sampler_type=kind,
                           sampler_source=u.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS), "RGB"))
    return out


def cliff():
    g = Graph("M_gorge_cliff", root=ROOT + "/Materials")
    g.mat.set_editor_property("tangent_space_normal", False)
    up = g.node("VertexNormalWS")
    foot, broad = g.node("TextureCoordinate", coordinate_index=1), g.node("TextureCoordinate", coordinate_index=2)
    near, far, dents = sides(g, "rock_face_03_diff", 5.7, S.SAMPLERTYPE_COLOR), sides(g, "marble_cliff_03_diff", 24., S.SAMPLERTYPE_COLOR), sides(g, "rock_face_03_nor_gl", 5.7, S.SAMPLERTYPE_NORMAL)
    close, grit = sides(g, "marble_cliff_03_diff", 1.45, S.SAMPLERTYPE_COLOR), sides(g, "rock_face_03_nor_gl", 1.15, S.SAMPLERTYPE_NORMAL)
    drift, flurry = sides(g, "T_GorgeWater", 8.3, S.SAMPLERTYPE_MASKS), sides(g, "T_GorgeWater", 2.3, S.SAMPLERTYPE_MASKS)
    blend = "float3 W = pow(abs(N), 4.); W /= W.x + W.y + W.z;"
    patch = code(g, "Patches", blend + "return dot(A * W.x + B * W.y + C * W.z, float3(.3, .5, .2)) * 4.604;", 1, {"N": up, "A": far[0], "B": far[1], "C": far[2]})
    stone = code(g, "Stone", blend + "return A * W.x + B * W.y + C * W.z;", 3, {"N": up, "A": near[0], "B": near[1], "C": near[2]})
    grain = code(g, "Grain", blend + "return dot(A * W.x + B * W.y + C * W.z, float3(.3, .5, .2)) * 4.604;", 1, {"N": up, "A": close[0], "B": close[1], "C": close[2]})
    slow = code(g, "Drift", blend + "return dot(float3(A.g, B.g, C.g), W) - .5;", 1, {"N": up, "A": drift[0], "B": drift[1], "C": drift[2]})
    fine = code(g, "Flurry", blend + "return dot(float3(A.g, B.g, C.g), W) - .5;", 1, {"N": up, "A": flurry[0], "B": flurry[1], "C": flurry[2]})
    # Same sums as cliffmat() in tools/shot.py. Decided for every pixel, never for a whole face: snow lies on the shelves with
    # a ragged edge, a thin dusting catches on slopes, and none of it stays where the river splashes.
    snow = code(g, "Snow", "float Lies = F.y * .85 + Slow + Fine * .55 + (.072 - dot(Stone, float3(.2126, .7152, .0722))) * 1.6;"
                "float Dust = clamp((N.z + Fine * 1.1 + Slow * .8 - .56) * 1.9, 0., .40);"
                "return max(saturate((Lies - .42) * 4.), Dust) * saturate((N.z - .22) * 4.5) * (1. - F.x);", 1,
                {"F": foot, "N": up, "Slow": slow, "Fine": fine, "Stone": stone})
    g.out(code(g, "Rock", "float3 C0 = Stone * float3(4.452, 6.902, 11.32) * float3(.125, .135, .152);"
               "C0 *= (Patch * .6 + .4) * (Big.x + .5) * lerp(1., clamp(Grain, .35, 1.9), .45); C0 = lerp(C0, C0 * float3(.42, .45, .45), F.x);"
               "return lerp(C0, lerp(float3(.44, .51, .61), float3(.68, .70, .73), saturate(Patch * .7 + Slow)), Snow);", 3,
               {"Stone": stone, "Patch": patch, "F": foot, "Big": broad, "Snow": snow, "Grain": grain, "Slow": slow}), "BASE_COLOR")
    turn = lambda name, pics: code(g, name, blend + "return float3(0., A.x, -A.y) * W.x + float3(B.x, 0., -B.y) * W.y + float3(C.x, C.y, 0.) * W.z;", 3, {"N": up, "A": pics[0], "B": pics[1], "C": pics[2]})
    g.out(code(g, "Relief", "return normalize(N + X * lerp(1.25, .2, Snow) + Y * lerp(.75, .12, Snow));", 3, {"N": up, "X": turn("Dents", dents), "Y": turn("Grit", grit), "Snow": snow}), "NORMAL")
    g.out(code(g, "Gloss", "return lerp(lerp(.84, .27, F.x), .70, Snow);", 1, {"F": foot, "Snow": snow}), "ROUGHNESS")
    g.out(code(g, "Shine", "return lerp(.22, .5, F.x);", 1, {"F": foot}), "SPECULAR")
    return g.finish()


def noise(g, uv):
    return g.node("TextureSample", {"UVs": uv}, texture=texture(ROOT + "/Textures/T_GorgeWater"), sampler_type=S.SAMPLERTYPE_MASKS)


def clear(name):
    g = Graph(name, True, root=ROOT + "/Materials")
    g.mat.set_editor_property("blend_mode", u.BlendMode.BLEND_TRANSLUCENT)
    g.out(1., "ROUGHNESS")
    g.out(0., "SPECULAR")
    return g


def fall():
    # UV: metres across / 4, and seconds since the lip. One second of clock moves the picture one second of falling.
    # Slow clouds push the streaks aside and eat holes in them, more and more towards the foot (K.y), so the water
    # leaves the lip whole and arrives in ropes and tatters. K.x is the thickness and falls to nothing at the edges.
    g = clear("M_gorge_fall")
    uv, thick, t = g.node("TextureCoordinate"), g.node("TextureCoordinate", coordinate_index=1), g.node("Time")
    c = noise(g, code(g, "Gusts", "return float2(UV.x * .22 + .11, UV.y * .28 - frac(T * .28));", 2, {"UV": uv, "T": t}))
    layers = []
    for across, down, shift in ((.55, .42, 0.), (1.45, .80, .37), (3.1, 1.6, .71)):
        layers.append((noise(g, code(g, "Fall", f"return float2(UV.x * {across} + {shift} + (C.g - .5) * .5 * K.y, UV.y * {down} - frac(T * {down}));", 2,
                                     {"UV": uv, "T": t, "C": (c, "RGB"), "K": thick})), "RGB"))
    body = code(g, "Body", "return A.r * .45 + B.r * .33 + D.r * .22;", 1, dict(zip("ABD", layers)))
    g.out(code(g, "Curtain", "return saturate((S + K.x * .40 + (C.g - .5) * (.25 + K.y * .75) - .60 - K.y * .13) * 4.) * .92;", 1,
               {"S": body, "C": (c, "RGB"), "K": thick}), "OPACITY")
    g.out(code(g, "White", "return lerp(float3(.30, .42, .48), float3(.84, .89, .93), saturate((S - .36) * 3.6));", 3, {"S": body}), "BASE_COLOR")
    return g.finish()


def spray():
    # Cards of drifting mist. They thin out where they meet the rock, so no edge shows.
    g = clear("M_gorge_spray")
    uv, chance, t = g.node("TextureCoordinate"), g.node("TextureCoordinate", coordinate_index=1), g.node("Time")
    a = noise(g, code(g, "Drift", "return UV * float2(.45, .40) + R * 7. + float2(0., frac(T * .07));", 2, {"UV": uv, "R": chance, "T": t}))
    b = noise(g, code(g, "Drift", "return UV * float2(.8, .75) + R.yx * 5. + float2(frac(T * .021), frac(T * .13));", 2, {"UV": uv, "R": chance, "T": t}))
    g.out(code(g, "Mist", "float2 Q = float2(frac(UV.x), UV.y) - .5; float Soft = saturate(1. - length(Q) * 2.1);"
               "return Soft * saturate((A.g * .6 + B.g * .4 - .26) * 1.9) * R.x * saturate((Behind - Here) / 260.) * saturate(Here / 500.);", 1,
               {"UV": uv, "A": (a, "RGB"), "B": (b, "RGB"), "R": chance, "Behind": g.node("SceneDepth"), "Here": g.node("PixelDepth")}), "OPACITY")
    g.out(g.rgb(.80, .86, .92), "BASE_COLOR")
    return g.finish()


def foam():
    g = clear("M_gorge_foam")
    uv, k, t = g.node("TextureCoordinate"), g.node("TextureCoordinate", coordinate_index=1), g.node("Time")
    a = noise(g, code(g, "Boil", "return UV * .8 + float2(frac(T * .05), frac(T * .03));", 2, {"UV": uv, "T": t}))
    b = noise(g, code(g, "Boil", "return UV * 1.3 - float2(frac(T * .04), frac(T * .07));", 2, {"UV": uv, "T": t}))
    g.out(code(g, "Foam", "return saturate((max(A.b, B.b) * .7 + A.g * .4 + K.x * 1.1 - .85) * 2.2) * .9;", 1, {"A": (a, "RGB"), "B": (b, "RGB"), "K": k}), "OPACITY")
    g.out(g.rgb(.78, .84, .86), "BASE_COLOR")
    return g.finish()


def ice():
    g = Graph("M_gorge_ice", root=ROOT + "/Materials")
    where, up = ground(g), g.node("VertexNormalWS")
    a = noise(g, code(g, "Ribs", "return float2((P.x + P.y) / 260., -P.z / 900.);", 2, {"P": where}))
    g.out(code(g, "Ice", "return lerp(lerp(float3(.16, .30, .38), float3(.62, .74, .80), smoothstep(.3, .75, A.r)), float3(.78, .83, .89), saturate((N.z - .45) * 4.));", 3, {"A": (a, "RGB"), "N": up}), "BASE_COLOR")
    g.out(code(g, "Gloss", "return lerp(.10, .45, smoothstep(.35, .8, A.r));", 1, {"A": (a, "RGB")}), "ROUGHNESS")
    g.out(.5, "SPECULAR")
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
    task.save = False
    task.options = stack
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    found = {}
    for path in task.get_editor_property("imported_object_paths"):
        asset = u.load_asset(path)
        if isinstance(asset, u.StaticMesh):
            found[asset.get_name()] = asset
    return found


def surface(slot):
    if slot not in materials:
        path = TOWN + slot
        if not lib.does_asset_exist(path):
            raise RuntimeError(f"{path} is missing: import the town buildings first")
        materials[slot] = u.load_asset(path)
    return materials[slot]


def finish(name):
    final = f"{ROOT}/{name}/StaticMeshes/{name}"                           # where World/DBGorge.cpp looks
    if lib.does_asset_exist(final) and not FRESH:
        return False
    kit = bring(name)
    parts = [kit.get(name + s) for s in ("", "_lod1", "_lod2")]
    if None in parts:
        raise RuntimeError(f"Import lost part of {name}: {sorted(kit)}")
    bridge = name.startswith("bridge_")
    for mesh in parts:
        for index, slot in enumerate(mesh.get_editor_property("static_materials")):
            mesh.set_material(index, surface(str(slot.material_slot_name).split(".")[0]))
        build = meshes.get_lod_build_settings(mesh, 0)
        if build.get_editor_property("generate_lightmap_u_vs"):
            build.set_editor_property("generate_lightmap_u_vs", False)
            meshes.set_lod_build_settings(mesh, 0, build)
        if meshes.get_num_uv_channels(mesh, 0) < (2 if bridge else 3):
            raise RuntimeError(f"{mesh.get_name()} lost its weights")
        nanite = mesh.get_editor_property("nanite_settings")
        nanite.set_editor_property("enabled", False)
        meshes.set_nanite_settings(mesh, nanite, True)
    mesh = parts[0]
    for level in (1, 2):
        if meshes.set_lod_from_static_mesh(mesh, level, parts[level], 0, True) != level:
            raise RuntimeError(f"Could not add level {level} to {name}")
    reach = mesh.get_bounds().sphere_radius / 100.
    steps = (30. + reach, 80. + reach * 2.2) if bridge else (85. + reach, 300. + reach)
    if not meshes.set_lod_screen_sizes(mesh, [2.] + [1.78 * reach / d for d in steps]):
        raise RuntimeError("Could not set detail distances for " + name)
    if mesh.get_path_name().split(".")[0] != final:
        raise RuntimeError("Imported to an unexpected place: " + mesh.get_path_name())
    if not lib.save_loaded_asset(mesh, False):
        raise RuntimeError("Cannot save " + name)
    return True


for name in sorted(p.name for p in (SOURCE / "textures").iterdir() if p.suffix in (".jpg", ".png")):
    picture(name)
materials = {"gorge_cliff": cliff(), "gorge_fall": fall(), "gorge_spray": spray(), "gorge_foam": foam(), "gorge_ice": ice()}
names = sorted(p.stem for p in (SOURCE / "models").glob("*.glb"))
fresh = 0
for name in names:
    if finish(name):
        fresh += 1
        if fresh % 8 == 0:
            u.SystemLibrary.collect_garbage()                              # the PC has little memory to spare
            u.log(f"Gorge import {fresh}")
u.log("Gorge ready: %d pieces, %d imported now" % (len(names), fresh))
