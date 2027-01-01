"""Import the spider lair (cave, webs, eggs, cocoons, caps) and make its materials. Run through build-lair.bat with Unreal closed.

Source: SourceAssets/SpiderLair. Writes only /Game/LightBlade/World/SpiderLair. Reads the rock of the gorges, and the bark
and moss of the giant trees, so build-gorge.bat and the forest import must have been run. Finished pieces are kept; pass
-FreshLair to import all again. Weights travel in UV 1 and UV 2, because importers change vertex colours.
"""
from pathlib import Path
import sys
import unreal as u

PROJECT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
sys.path.insert(0, str(PROJECT / "tools"))
from deepwood_graph import Graph, lib, texture

ROOT = "/Game/LightBlade/World/SpiderLair"
ROCK = "/Game/LightBlade/World/Gorge/Textures/rock_face_03_"
WOODS = "/Game/LightBlade/World/Deepwood/GiantTrees"
SOURCE = PROJECT / "SourceAssets/SpiderLair"
FRESH = "-freshlair" in u.SystemLibrary.get_command_line().lower()
PLACE = ROOT + "/SpiderLair/StaticMeshes/"                                  # where World/DBSpiderLair.cpp looks
LEVELS = {"lair_rock": (45., 110.)}
meshes = u.get_default_object(u.StaticMeshEditorSubsystem)
S = u.MaterialSamplerType


def silk_picture():
    path = ROOT + "/Textures/T_lair_silk"
    if lib.does_asset_exist(path) and not FRESH:
        return texture(path)
    task = u.AssetImportTask()
    task.filename = str(SOURCE / "T_lair_silk.png")
    task.destination_path = ROOT + "/Textures"
    task.automated = task.replace_existing = True
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    found = texture(path)
    found.set_editor_property("srgb", False)
    found.set_editor_property("compression_settings", u.TextureCompressionSettings.TC_MASKS)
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
    """World position as plain numbers: custom shader text cannot take the double-width one. See prepare_gorge.py."""
    place = g.node("WorldPosition")
    return g.node("Subtract", {"A": g.node("Multiply", {"A": place}, const_b=2.), "B": place})


def sides(g, path, metres, kind):
    where, out = ground(g), []
    for take in ("return float2(P.y, -P.z) / M;", "return float2(P.x, -P.z) / M;", "return P.xy / M;"):
        uv = code(g, "Side", take, 2, {"P": where, "M": g.node("Constant", r=metres * 100.)})
        out.append((g.node("TextureSample", {"UVs": uv}, texture=texture(path), sampler_type=kind,
                           sampler_source=u.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS), "RGB"))
    return out


def weights(g):
    return g.node("TextureCoordinate", coordinate_index=1), g.node("TextureCoordinate", coordinate_index=2)


def burn(g):
    """How bright things glow. World/DBSpiderLair.cpp sets it with the hour, because the eye is set for the sun by day."""
    return g.node("PerInstanceCustomData", data_index=0, const_default_value=1.)


def rock():
    g = Graph("M_lair_rock", root=ROOT + "/Materials")
    g.mat.set_editor_property("tangent_space_normal", False)
    up, (lit, form) = g.node("VertexNormalWS"), weights(g)
    face, dents = sides(g, ROCK + "diff", 5.7, S.SAMPLERTYPE_COLOR), sides(g, ROCK + "nor_gl", 5.7, S.SAMPLERTYPE_NORMAL)
    near = sides(g, ROCK + "nor_gl", 1.3, S.SAMPLERTYPE_NORMAL)
    moss = sides(g, WOODS + "/Textures/deepforest_moss_diff", 1.5, S.SAMPLERTYPE_COLOR)
    blend = "float3 W = pow(abs(N), 4.); W /= W.x + W.y + W.z;"
    bare = code(g, "Rock", blend + "return (A * W.x + B * W.y + C * W.z) * float3(.445, .745, 1.34);", 3, {"N": up, "A": face[0], "B": face[1], "C": face[2]})
    green = code(g, "Moss", blend + "return (A * W.x + B * W.y + C * W.z) * float3(.92, .92, .50);", 3, {"N": up, "A": moss[0], "B": moss[1], "C": moss[2]})
    # L.x open to the sky, L.y moss; F.x bulge, F.y wet.
    grown = code(g, "Grown", "return saturate((L.y + dot(Bare, float3(1., 1.2, 1.2)) * .9 + .12 - .68) * 2.6) * step(.02, L.y);", 1, {"L": lit, "Bare": bare})
    g.out(code(g, "Colour", "float Shade = saturate(.18 + 1.15 * L.x) * (.45 + 1.1 * F.x);"
               "float3 C = lerp(Bare * lerp(1., float3(.45, .50, .50), F.y * .8), Green, Grown); return C * min(Shade, 1.5);", 3,
               {"L": lit, "F": form, "Bare": bare, "Green": green, "Grown": grown}), "BASE_COLOR")
    g.out(code(g, "Relief", blend + "float3 X = float3(0., A.x, -A.y) * W.x + float3(B.x, 0., -B.y) * W.y + float3(C.x, C.y, 0.) * W.z;"
               "float3 Y = float3(0., D.x, -D.y) * W.x + float3(E.x, 0., -E.y) * W.y + float3(G.x, G.y, 0.) * W.z;"
               "return normalize(N + (X * 1.2 + Y * .55) * lerp(1., .5, Grown));", 3,
               {"N": up, "A": dents[0], "B": dents[1], "C": dents[2], "D": near[0], "E": near[1], "G": near[2], "Grown": grown}), "NORMAL")
    g.out(code(g, "Gloss", "return lerp(.84 - .52 * F.y, .92, Grown);", 1, {"F": form, "Grown": grown}), "ROUGHNESS")
    g.out(code(g, "Shine", "return lerp(.26 + .24 * F.y, .14, Grown);", 1, {"F": form, "Grown": grown}), "SPECULAR")
    g.out(code(g, "Shelter", "return saturate(.15 + L.x);", 1, {"L": lit}), "AMBIENT_OCCLUSION")
    return g.finish()


def silk(picture):
    """Threads thinner than a pixel. Each pixel is there or not from frame to frame, and the picture's smoothing over
    time turns that into half-clear silk which also lies correctly in front of and behind other silk."""
    g = Graph("M_lair_silk", True, .5, root=ROOT + "/Materials")
    held, line = weights(g)
    woven = g.node("TextureSample", texture=picture, sampler_type=S.SAMPLERTYPE_MASKS)
    thick = code(g, "Silk", "float A = max((T.r + T.g) * H.x * 1.05, Line.x * .8);"
                 "float2 P = Parameters.SvPosition.xy + 5.588238 * float(View.StateFrameIndexMod8);"
                 "return saturate(A) - frac(52.9829189 * frac(dot(P, float2(.06711056, .00583715)))) + .5;", 1, {"T": (woven, "RGB"), "H": held, "Line": line})
    g.out(thick, "OPACITY_MASK")
    g.out(g.rgb(.50, .53, .51), "BASE_COLOR")
    g.out(.55, "ROUGHNESS")
    g.out(.35, "SPECULAR")
    g.out(g.times(g.rgb(.0028, .0038, .0038), burn(g)), "EMISSIVE_COLOR")
    return g.finish()


def egg():
    g = Graph("M_lair_egg", root=ROOT + "/Materials")
    own, _ = weights(g)
    edge = g.node("Fresnel", exponent=1.6, base_reflect_fraction=.02)
    g.out(code(g, "Skin", "return lerp(float3(.50, .47, .30), float3(.20, .20, .11), E) * lerp(.8, 1.1, R.x);", 3, {"E": edge, "R": own}), "BASE_COLOR")
    g.out(code(g, "Core", "return float3(.62, .62, .30) * pow(saturate(1. - E), 1.8) * (.35 + .9 * R.x) * .030 * Burn;", 3, {"E": edge, "R": own, "Burn": burn(g)}), "EMISSIVE_COLOR")
    g.out(.24, "ROUGHNESS")
    g.out(.55, "SPECULAR")
    return g.finish()


def cap():
    g = Graph("M_lair_cap", True, root=ROOT + "/Materials")
    own, _ = weights(g)
    g.out(g.rgb(.20, .42, .40), "BASE_COLOR")
    g.out(code(g, "Glow", "return float3(.16, .72, .62) * pow(saturate(G.x), 1.5) * .075 * Burn;", 3, {"G": own, "Burn": burn(g)}), "EMISSIVE_COLOR")
    g.out(.5, "ROUGHNESS")
    g.out(.4, "SPECULAR")
    return g.finish()


def cocoon(picture):
    g = Graph("M_lair_cocoon", root=ROOT + "/Materials")
    woven = g.node("TextureSample", texture=picture, sampler_type=S.SAMPLERTYPE_MASKS)
    g.out(code(g, "Wrap", "return lerp(float3(.13, .12, .105), float3(.52, .52, .48), saturate(T.r * .9 + T.g));", 3, {"T": (woven, "RGB")}), "BASE_COLOR")
    g.out(.7, "ROUGHNESS")
    g.out(.2, "SPECULAR")
    return g.finish()


def bone():
    g = Graph("M_lair_bone", root=ROOT + "/Materials")
    g.out(g.rgb(.34, .30, .22), "BASE_COLOR")
    g.out(.6, "ROUGHNESS")
    g.out(.3, "SPECULAR")
    return g.finish()


def bring():
    pipeline = u.load_asset("/Interchange/Pipelines/DefaultGLTFAssetsPipeline")
    options = pipeline.get_editor_property("mesh_pipeline")
    options.set_editor_property("combine_static_meshes_behavior", u.InterchangeCombineStaticMeshesBehavior.DO_NOT_COMBINE)
    pipeline.get_editor_property("material_pipeline").set_editor_property("import_materials", False)
    stack = u.InterchangePipelineStackOverride()
    stack.add_pipeline(pipeline)
    stack.add_pipeline(u.load_asset("/Interchange/Pipelines/DefaultGLTFPipeline"))
    task = u.AssetImportTask()
    task.filename = str(SOURCE / "SpiderLair.glb")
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


def finish(name, kit, materials):
    mesh = kit[name]
    levels = [kit[f"{name}_lod{k}"] for k in (1, 2)] if name in LEVELS else []
    for one in [mesh] + levels:
        for index, slot in enumerate(one.get_editor_property("static_materials")):
            key = str(slot.material_slot_name).split(".")[0]
            if key not in materials:
                raise RuntimeError(f"{name}: no material for {key}")
            one.set_material(index, materials[key])
        build = meshes.get_lod_build_settings(one, 0)
        if build.get_editor_property("generate_lightmap_u_vs"):
            build.set_editor_property("generate_lightmap_u_vs", False)
            meshes.set_lod_build_settings(one, 0, build)
        if meshes.get_num_uv_channels(one, 0) < 3:
            raise RuntimeError(f"{one.get_name()} lost its weights")
        nanite = one.get_editor_property("nanite_settings")
        nanite.set_editor_property("enabled", False)
        meshes.set_nanite_settings(one, nanite, True)
    for level, lighter in enumerate(levels, 1):
        if meshes.set_lod_from_static_mesh(mesh, level, lighter, 0, True) != level:
            raise RuntimeError(f"Could not add level {level} to {name}")
    if levels:
        reach = mesh.get_bounds().sphere_radius / 100.
        if not meshes.set_lod_screen_sizes(mesh, [2.] + [1.78 * reach / d for d in LEVELS[name]]):
            raise RuntimeError("Could not set detail distances for " + name)
        # Sight, blows and the camera meet the rock itself.
        try:
            mesh.get_editor_property("body_setup").set_editor_property("collision_trace_flag", u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
            mesh.set_editor_property("lod_for_collision", 1)
        except Exception as problem:
            u.log_warning(f"Lair: the rock keeps its default collision ({problem})")
    if mesh.get_path_name().split(".")[0] != PLACE + name:
        raise RuntimeError("Imported to an unexpected place: " + mesh.get_path_name())
    if not lib.save_loaded_asset(mesh, False):
        raise RuntimeError("Cannot save " + name)


NAMES = ("lair_rock", "lair_silk_mouth", "lair_silk_inner", "lair_silk_skirts", "lair_eggs", "lair_nest", "lair_cocoons", "lair_caps0",
         "lair_caps1", "lair_caps2", "lair_arch", "lair_stone0", "lair_stone1", "lair_stone2", "lair_bones")
woven = silk_picture()
bark = u.load_asset(WOODS + "/M_GiantBark")
if not bark:
    raise RuntimeError("M_GiantBark is missing: import the giant trees first")
made = {"lair_rock": rock(), "lair_silk": silk(woven), "lair_egg": egg(), "lair_cap": cap(), "lair_cocoon": cocoon(woven), "lair_bone": bone(), "DF_Bark": bark}
fresh = 0
if FRESH or not all(lib.does_asset_exist(PLACE + name) for name in NAMES):
    kit = bring()
    lost = [name for name in NAMES + ("lair_rock_lod1", "lair_rock_lod2") if name not in kit]
    if lost:
        raise RuntimeError(f"The import lost {lost}, got {sorted(kit)}")
    for name in NAMES:
        finish(name, kit, made)
        fresh += 1
u.log("Spider lair ready: %d pieces, %d imported now" % (len(NAMES), fresh))
