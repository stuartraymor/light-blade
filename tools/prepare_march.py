"""Import the night march (eight light creatures and the pictures that hold their walk). Run through build-march.bat with Unreal closed.

Source: SourceAssets/NightMarch. Writes only /Game/LightBlade/World/NightMarch. Pass -FreshMarch to import all again.
UV 0 is no texture place: it holds the column and the first of sixteen rows in the two pictures. T_march_move has the
way each point moves from its rest, +-1.5 m in Unreal's axes, and T_march_face the normal. UV 1 and UV 2 carry the colour
and mark the eyes. Instance values: 0 turn of the walk, 1 how solid, 2 and 3 cosine and sine of the heading times size,
4 the pale edge of moonlight.
"""
from pathlib import Path
import sys
import unreal as u

PROJECT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
sys.path.insert(0, str(PROJECT / "tools"))
from deepwood_graph import Graph, lib, texture

ROOT = "/Game/LightBlade/World/NightMarch"
SOURCE = PROJECT / "SourceAssets/NightMarch"
FRESH = "-freshmarch" in u.SystemLibrary.get_command_line().lower()
PLACE = ROOT + "/NightMarch/StaticMeshes/"                                  # where World/DBNightMarch.cpp looks
NAMES = tuple(f"march_{who}{level}" for who in ("wolf", "spider", "boar", "bull", "ghoul", "skulker", "axeman", "wendigo") for level in ("", "_lod1", "_lod2"))
meshes = u.get_default_object(u.StaticMeshEditorSubsystem)


def table(name, kind):
    path = f"{ROOT}/Textures/{name}"
    if lib.does_asset_exist(path) and not FRESH:
        return texture(path)
    task = u.AssetImportTask()
    task.filename = str(SOURCE / (name + ".png"))
    task.destination_path = ROOT + "/Textures"
    task.automated = task.replace_existing = True
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    found = texture(path)
    # Numbers, not a picture: no smaller copies, no blending, never at half size.
    for key, value in (("srgb", False), ("compression_settings", kind), ("mip_gen_settings", u.TextureMipGenSettings.TMGS_NO_MIPMAPS),
                       ("filter", u.TextureFilter.TF_NEAREST), ("never_stream", True), ("lod_group", u.TextureGroup.TEXTUREGROUP_PIXELS2D)):
        found.set_editor_property(key, value)
    wide, high = found.blueprint_get_size_x(), found.blueprint_get_size_y()
    if (wide, high) != SIZE:
        raise RuntimeError(f"{name} came in as {wide} x {high}, not {SIZE}")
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


def walker(move, face):
    g = Graph("M_march", masked=.5, root=ROOT)
    g.mat.set_editor_property("tangent_space_normal", False)
    place = g.node("TextureCoordinate", coordinate_index=0)
    told = [g.node("PerInstanceCustomData", data_index=k, const_default_value=v) for k, v in enumerate((0., 1., 1., 0., 1.))]
    s = u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR
    between = ("int2 At = int2(round(T)); float K = frac(Turn) * 16.; int F = int(K); float U = K - F;"
               "float3 D = lerp(Tex.Load(int3(At.x, At.y + F % 16, 0)).rgb, Tex.Load(int3(At.x, At.y + (F + 1) % 16, 0)).rgb, U) * 2. - 1.;")
    # The mesh is turned and sized by its own place in the ranks. What the pictures add must be turned the same way.
    step = code(g, "Step", between + "D *= 150.; return float3(D.x * C - D.y * S, D.x * S + D.y * C, D.z * sqrt(C * C + S * S));", 3,
                {"T": place, "Turn": told[0], "C": told[2], "S": told[3], "Tex": g.node("TextureObject", texture=move, sampler_type=s)})
    g.out(step, "WORLD_POSITION_OFFSET")
    lean = code(g, "Face", between + "return float3(D.x * C - D.y * S, D.x * S + D.y * C, D.z * sqrt(C * C + S * S));", 3,
                {"T": place, "Turn": told[0], "C": told[2], "S": told[3], "Tex": g.node("TextureObject", texture=face, sampler_type=s)})
    g.out(g.node("Normalize", {"": g.node("VertexInterpolator", {"": lean})}), "NORMAL")
    first, second = g.node("TextureCoordinate", coordinate_index=1), g.node("TextureCoordinate", coordinate_index=2)
    g.out(code(g, "Hide", "return float3(A.x, A.y, B.x);", 3, {"A": first, "B": second}), "BASE_COLOR")
    g.out(code(g, "Eyes", "return float3(.95, .80, .20) * step(.5, B.y) * Solid * .55 + float3(.30, .43, .55) * E * saturate(N.z * .6 + .5) * Rim * .03;", 3,
               {"B": second, "Solid": told[1], "Rim": told[4], "N": g.node("PixelNormalWS"), "E": g.node("Fresnel", exponent=3., base_reflect_fraction=.02)}), "EMISSIVE_COLOR")
    g.out(.55, "ROUGHNESS")
    g.out(.35, "SPECULAR")
    g.out(code(g, "Mist", "float2 P = Parameters.SvPosition.xy + 5.588238 * float(View.StateFrameIndexMod8);"
               "return Solid - frac(52.9829189 * frac(dot(P, float2(.06711056, .00583715)))) * .98 + .49;", 1, {"Solid": told[1]}), "OPACITY_MASK")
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
    task.filename = str(SOURCE / "NightMarch.glb")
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


SIZE = (1024, 1056)
t = u.TextureCompressionSettings
dress = walker(table("T_march_move", t.TC_HDR), table("T_march_face", t.TC_VECTOR_DISPLACEMENTMAP))
fresh = 0
if FRESH or not all(lib.does_asset_exist(PLACE + name) for name in NAMES):
    kit = bring()
    lost = [name for name in NAMES if name not in kit]
    if lost:
        raise RuntimeError(f"The import lost {lost}, got {sorted(kit)}")
    for name in NAMES:
        mesh = kit[name]
        for index in range(len(mesh.get_editor_property("static_materials"))):
            mesh.set_material(index, dress)
        build = meshes.get_lod_build_settings(mesh, 0)
        build.set_editor_property("generate_lightmap_u_vs", False)
        build.set_editor_property("use_full_precision_u_vs", True)
        meshes.set_lod_build_settings(mesh, 0, build)
        if meshes.get_num_uv_channels(mesh, 0) < 3:
            raise RuntimeError(f"{name} lost its weights")
        nanite = mesh.get_editor_property("nanite_settings")
        nanite.set_editor_property("enabled", False)
        meshes.set_nanite_settings(mesh, nanite, True)
        # Legs reach beyond the resting shape.
        mesh.set_editor_property("positive_bounds_extension", u.Vector(150., 150., 150.))
        mesh.set_editor_property("negative_bounds_extension", u.Vector(150., 150., 150.))
        if mesh.get_path_name().split(".")[0] != PLACE + name:
            raise RuntimeError("Imported to an unexpected place: " + mesh.get_path_name())
        if not lib.save_loaded_asset(mesh, False):
            raise RuntimeError("Cannot save " + name)
        fresh += 1
u.log("Night march ready: %d meshes, %d imported now" % (len(NAMES), fresh))
