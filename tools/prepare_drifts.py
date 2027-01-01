"""Import the snow that lies against walls, for World/DBSnowdrifts.cpp. Run through build-drifts.bat with Unreal closed.
Writes only /Game/LightBlade/World/Drifts. Safe to run again."""
from pathlib import Path
import sys
import unreal as u

PROJECT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
sys.path.insert(0, str(PROJECT / "tools"))
from deepwood_graph import Graph, lib, texture

ROOT = "/Game/LightBlade/World/Drifts"
TEX = "/Game/LightBlade/Tex/"
meshes = u.get_default_object(u.StaticMeshEditorSubsystem)


def snow():
    """The open snow of M_Wilds, by the same world-wide patches, so a drift has the colour of the ground beside it."""
    g = Graph("M_snow_drift", root=ROOT)
    g.mat.set_editor_property("tangent_space_normal", False)
    flat = g.node("ComponentMask", {"": g.node("WorldPosition")}, r=True, g=True, b=False, a=False)
    def over(name, cm, kind="_diff"):
        sampler = u.MaterialSamplerType.SAMPLERTYPE_NORMAL if kind == "_nor_gl" else g.kind(TEX + name + kind)
        return g.node("TextureSample", {"UVs": g.node("Divide", {"A": flat}, const_b=float(cm))}, texture=texture(TEX + name + kind),
                      sampler_type=sampler, sampler_source=u.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
    def step(source, low, high, channel):
        return g.node("LinearInterpolate", {"Alpha": (source, channel)}, const_a=low, const_b=high)
    band = g.node("SmoothStep", {"Value": (over("rocky_trail", 2700), "R")}, const_min=.05, const_max=.42)
    tone = g.node("LinearInterpolate", {"A": g.rgb(.40, .47, .57), "B": g.rgb(.68, .70, .73), "Alpha": band})
    tone = g.times(g.times(tone, step(over("rocky_trail", 6300), .66, 2.04, "R")), step(over("leafy_grass", 48200), .78, 2.25, "G"))
    g.out(g.node("Saturate", {"": tone}), "BASE_COLOR")
    wind = g.times(g.node("ComponentMask", {"": (over("rocky_trail", 410, "_nor_gl"), "RGB")}, r=True, g=True, b=False, a=False), .16)
    lift = g.node("AppendVector", {"A": wind, "B": g.node("Constant", r=0.)})
    g.out(g.node("Normalize", {"": g.node("Add", {"A": g.node("VertexNormalWS"), "B": lift})}), "NORMAL")
    g.out(.88, "ROUGHNESS")
    g.out(.18, "SPECULAR")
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
    task.filename = str(PROJECT / "SourceAssets/Drifts" / (name + ".glb"))
    task.destination_path = ROOT
    task.automated = task.replace_existing = True
    task.save = False
    task.options = stack
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    final = f"{ROOT}/{name}/StaticMeshes/{name}"                            # where World/DBSnowdrifts.cpp looks
    mesh = u.load_asset(final)
    if not isinstance(mesh, u.StaticMesh):
        raise RuntimeError(f"{name} did not arrive at {final}: {list(task.get_editor_property('imported_object_paths'))}")
    return mesh


paint = snow()
for name in ("drift_a", "drift_b", "drift_c"):
    mesh = bring(name)
    for index in range(len(mesh.get_editor_property("static_materials"))):
        mesh.set_material(index, paint)
    size = mesh.get_bounding_box()
    wide, out, high = size.max.x - size.min.x, size.max.y, size.max.z
    if not (280 < wide < 320 and 120 < out < 240 and 25 < high < 90):
        raise RuntimeError(f"{name} came in turned or at the wrong size: {wide:.0f} along, {out:.0f} out, {high:.0f} high")
    if not lib.save_loaded_asset(mesh, False):
        raise RuntimeError("Cannot save " + name)
    u.log("%s: %.0f cm along the wall, %.0f out, %.0f high" % (name, wide, out, high))
u.log("Snow drifts ready")
