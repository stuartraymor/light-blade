"""Import the Whisperfang deep-forest kit and build its instanced materials.

Run through build-deepwood.bat with no other project editor open. Source is
SourceAssets/DeepForest/DeepForest.glb (see grow.py). Only assets under
/Game/LightBlade/World/Deepwood are written. The delivered ArtExpansion
packages are read for two leaf textures and never saved.
"""
from pathlib import Path
import sys
import unreal as u

sys.path.insert(0, str(Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / "tools"))
from deepwood_graph import ROOT, Graph, edit, lib, texture

TEX = "/Game/LightBlade/Tex/"
CARDS = "/Game/LightBlade/ArtExpansion/Forest/Distance/Whisperfang/Whisperfang/Textures/"
SOURCE = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / "SourceAssets/DeepForest/DeepForest.glb"
meshes = u.get_default_object(u.StaticMeshEditorSubsystem)

TREES = ("CrownOak", "ArchOak", "HollowRoad", "WidowOak", "NeedleSpire", "BlackFir", "WindPine", "Copse", "YoungFir")
# (screen diameter, triangle fraction). Wide crowns cover the screen for a
# long way, so the first step comes at roughly 35 m and the last at 120 m.
LEVELS = {name: ((1., 1.), (.72, .46), (.40, .20), (.21, .085)) for name in TREES}
LEVELS.update(dict.fromkeys(("Copse", "YoungFir", "HazelBrake"), ((1., 1.), (.30, .45), (.12, .18))))


def bark(name, scan, gain):
    g = Graph(name)
    paint = g.node("VertexColor")
    base = g.node("TextureSample", texture=texture(TEX + scan + "_diff"))
    g.out(g.times(g.times((base, "RGB"), paint), gain), "BASE_COLOR")
    normal = g.node("TextureSample", texture=texture(TEX + scan + "_nor_gl"), sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    g.out((normal, "RGB"), "NORMAL")
    g.out(.91, "ROUGHNESS")
    g.out(.16, "SPECULAR")
    return g.finish()


def crown(name, card, tint):
    g = Graph(name, True, .32)
    paint = g.node("VertexColor")
    leaf = g.node("TextureSample", texture=texture(CARDS + card))
    colour = g.times(g.times((leaf, "RGB"), paint), g.rgb(*tint))
    g.out(colour, "BASE_COLOR")
    # The same light through the leaves as the giant trees have (prepare_gianttrees.py).
    g.mat.set_editor_property("shading_model", u.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    g.out(g.times(colour, g.rgb(.80, .86, .38)), "SUBSURFACE_COLOR")
    g.out((leaf, "A"), "OPACITY_MASK")
    g.soft_normal(.46)
    g.out(.96, "ROUGHNESS")
    g.out(.03, "SPECULAR")
    return g.finish()


def painted(name, gain, sway=0., glow=0., tint=(1., 1., 1.)):
    g = Graph(name, True)
    paint = g.node("VertexColor")
    g.out(g.times(g.times(paint, gain), g.rgb(*tint)), "BASE_COLOR")
    g.soft_normal(.55)
    g.out(.92, "ROUGHNESS")
    g.out(.06, "SPECULAR")
    if sway:
        g.sway(paint, sway)
    if glow:
        # The gill side carries the light. World code raises Glow after dark.
        light = g.times(g.times(paint, (paint, "A")), g.node("ScalarParameter", parameter_name="Glow", default_value=glow))
        g.out(light, "EMISSIVE_COLOR")
    return g.finish()


def floor():
    """Leaf litter laid over the landscape. Red is canopy shade, alpha coverage."""
    g = Graph("M_DeepFloor", False, .34)
    paint = g.node("VertexColor")
    place = g.node("ComponentMask", {"": g.node("WorldPosition")}, r=True, g=True, b=False, a=False)
    uv = g.node("Divide", {"A": place}, const_b=410.)
    wide = g.node("Divide", {"A": place}, const_b=1730.)
    litter = g.node("TextureSample", {"UVs": uv}, texture=texture(TEX + "forrest_ground_01_diff"))
    broad = g.node("TextureSample", {"UVs": wide}, texture=texture(TEX + "forrest_ground_01_diff"))
    mud = g.node("TextureSample", {"UVs": uv}, texture=texture(TEX + "mud_forest_diff"))
    # Green gathers damp soil in the hollows between the root plates.
    ground = g.node("LinearInterpolate", {"A": g.times((litter, "RGB"), g.rgb(1.34, .88, .60)),
                                          "B": g.times((mud, "RGB"), g.rgb(.62, .56, .47)), "Alpha": (paint, "G")})
    macro = g.node("Add", {"A": g.times((broad, "G"), 1.35)}, const_b=.52)
    g.out(g.times(g.times(ground, macro), (paint, "R")), "BASE_COLOR")
    ragged = g.node("Add", {"A": g.times((litter, "R"), .9)}, const_b=.62)
    g.out(g.times((paint, "A"), ragged), "OPACITY_MASK")
    normal = g.node("TextureSample", {"UVs": uv}, texture=texture(TEX + "forrest_ground_01_nor_gl"),
                    sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    g.out((normal, "RGB"), "NORMAL")
    g.out(g.node("LinearInterpolate", {"Alpha": (paint, "G")}, const_a=.95, const_b=.66), "ROUGHNESS")
    g.out(.14, "SPECULAR")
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
    task.filename = str(SOURCE)
    task.destination_path = ROOT
    task.automated = task.save = task.replace_existing = True
    task.options = stack
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    found = {}
    for path in lib.list_assets(ROOT):
        asset = u.load_asset(path)
        if isinstance(asset, u.StaticMesh):
            found[asset.get_name()] = asset
    return found


def simplify(mesh, recipe):
    options = u.StaticMeshReductionOptions()
    options.set_editor_property("auto_compute_lod_screen_size", False)
    levels = []
    for screen, fraction in recipe:
        level = u.StaticMeshReductionSettings()
        level.set_editor_property("percent_triangles", fraction)
        level.set_editor_property("screen_size", screen)
        levels.append(level)
    options.set_editor_property("reduction_settings", levels)
    meshes.set_lods(mesh, options)
    if meshes.get_lod_count(mesh) != len(recipe) or not meshes.set_lod_screen_sizes(mesh, [s for s, _ in recipe]):
        raise RuntimeError("Could not configure levels for " + mesh.get_name())


materials = {
    "DW_Bark": bark("M_DeepBark", "bark_brown_02", 1.45),
    "DW_Pine": bark("M_DeepPine", "pine_bark", 1.35),
    "DW_Leaf": crown("M_DeepLeaf", "WF_Sessile", (.84, .84, .47)),
    "DW_Needle": crown("M_DeepNeedle", "WF_Needles", (.76, .82, .56)),
    "DW_Blade": painted("M_DeepBlade", .92, tint=(1.16, .76, .66)),
    "DW_Moss": painted("M_DeepMoss", 1.15, 5., tint=(1.12, .98, .72)),
    "DW_Glow": painted("M_DeepGlow", .7, 0., .22),
}
floor()
kit = bring()
for needed in (*TREES, "CrownOak_Moss", "ArchOak_Moss", "HollowRoad_Moss", "WidowOak_Moss", "HazelBrake", "TrailingIvy",
               "Bracken15", "Bracken9", "NurseLog", "SplitStump", "ShedBough", "CopperLitter", "Shelves"):
    if needed not in kit:
        raise RuntimeError("Import lost " + needed)
for name, mesh in sorted(kit.items()):
    for index, slot in enumerate(mesh.get_editor_property("static_materials")):
        mesh.set_material(index, materials[str(slot.material_slot_name)])
    # This project draws without Nanite, which would leave only its halved
    # fallback mesh on screen.
    nanite = mesh.get_editor_property("nanite_settings")
    nanite.set_editor_property("enabled", False)
    meshes.set_nanite_settings(mesh, nanite, True)
    if name in LEVELS:
        simplify(mesh, LEVELS[name])
    if not lib.save_loaded_asset(mesh, False):
        raise RuntimeError("Cannot save " + name)
    box = mesh.get_bounding_box()
    u.log("Deepwood %s: %s triangles, %d sections, z %.0f to %.0f cm" % (
        mesh.get_path_name(), [mesh.get_num_triangles(i) for i in range(meshes.get_lod_count(mesh))],
        mesh.get_num_sections(0), box.min.z, box.max.z))
u.log("Deepwood kit saved: %d meshes" % len(kit))
