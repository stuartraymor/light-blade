"""Import the townspeople, what they carry and the street dressing. Run through build-townsfolk.bat.

Sources: SourceAssets/Towns, or Saved/Incoming/towns (models/*.glb, models/dyes.json, textures/T_TownCloth_*.png).
Writes only /Game/LightBlade/Towns. Finished models are kept, so a stopped run can be started again.
Each body is bound to the hero's skeleton. DBTownsfolk.cpp gives it back its own bone lengths.
"""
from pathlib import Path
import json
import struct
import sys
import unreal as u

PROJECT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
sys.path.insert(0, str(PROJECT / "tools"))
from deepwood_graph import Graph, lib, texture, edit

ROOT = "/Game/LightBlade/Towns"
SOURCE = next(p for p in (PROJECT / "SourceAssets/Towns", PROJECT / "Saved/Incoming/towns") if (p / "models/dyes.json").is_file())
SCRATCH = PROJECT / "Saved/Towns"
tools = u.AssetToolsHelpers.get_asset_tools()
bodies = u.get_default_object(u.SkeletalMeshEditorSubsystem)
statics = u.get_default_object(u.StaticMeshEditorSubsystem)
SKELETAL = u.MaterialUsage.MATUSAGE_SKELETAL_MESH
# Radius over distance: the lighter versions take over at about 5, 12 and 30 metres.
SIZES = (.20, .083, .033)


def picture(file, folder, normal=False, data=False):
    path = f"{folder}/{Path(file).stem}"
    if lib.does_asset_exist(path):
        return texture(path)
    task = u.AssetImportTask()
    task.filename, task.destination_path = str(file), folder
    task.automated = task.replace_existing = True
    tools.import_asset_tasks([task])
    found = texture(path)
    if normal or data:
        found.set_editor_property("srgb", False)
        found.set_editor_property("compression_settings", u.TextureCompressionSettings.TC_NORMALMAP if normal else u.TextureCompressionSettings.TC_MASKS)
        found.set_editor_property("flip_green_channel", normal)  # drawn the OpenGL way
    if not lib.save_loaded_asset(found, False):
        raise RuntimeError("Cannot save " + path)
    return found


def embedded(file):
    """Material name to picture file, for the pictures packed inside a model."""
    data = file.read_bytes()
    size = struct.unpack("<I", data[12:16])[0]
    info = json.loads(data[20:20 + size])
    blob = 20 + size + 8
    out = {}
    for mat in info.get("materials", []):
        link = mat.get("pbrMetallicRoughness", {}).get("baseColorTexture")
        if not link:
            continue
        image = info["images"][info["textures"][link["index"]]["source"]]
        view = info["bufferViews"][image["bufferView"]]
        start = blob + view.get("byteOffset", 0)
        path = SCRATCH / (image["name"] + (".png" if "png" in image["mimeType"] else ".jpg"))
        path.write_bytes(data[start:start + view["byteLength"]])
        out[part(mat["name"])] = path
    return out


def part(slot):
    return str(slot).replace(".", "_").split("_")[0]


def paint(g):
    """Vertex colour. PaintGamma lets a colour space slip in the importer be put right without a new import."""
    gamma = g.node("ScalarParameter", parameter_name="PaintGamma", default_value=1.)
    return g.node("Power", {"Base": (g.node("VertexColor"), ""), "Exp": gamma})


def cloth(name, sway=False):
    g = Graph(name, True, root=ROOT + "/Materials")
    dye = g.node("VectorParameter", parameter_name="Dye", default_value=u.LinearColor(1, 1, 1, 1))
    tone = g.node("TextureSample", texture=weave["Tone"], sampler_type=g.kind(weave["Tone"].get_path_name().split(".")[0]))
    base = g.times(g.times(g.times(paint(g), (dye, "")), (tone, "R")), 1.55)
    # Loose fibres catch light along the edge of a sleeve.
    edge = g.node("Fresnel", exponent=3.4, base_reflect_fraction=0.)
    g.out(g.times(base, g.node("LinearInterpolate", {"Alpha": edge}, const_a=1., const_b=1.45)), "BASE_COLOR")
    bump = g.node("TextureSample", texture=weave["Normal"], sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    g.out((bump, "RGB"), "NORMAL")
    rough = g.node("TextureSample", texture=weave["Rough"], sampler_type=g.kind(weave["Rough"].get_path_name().split(".")[0]))
    g.out((rough, "R"), "ROUGHNESS")
    g.out(.22, "SPECULAR")
    if sway:
        where = g.node("WorldPosition")
        phase = g.node("DotProduct", {"A": where, "B": g.rgb(.013, .011, .004)})
        wave = g.node("Sine", {"": g.node("Add", {"A": phase, "B": g.times(g.node("Time"), 1.9)})}, period=6.283)
        g.out(g.times(wave, g.rgb(2.6, 2.6, .5)), "WORLD_POSITION_OFFSET")
    return done(g)


def plain(name, rough, metal=0., normal=None, lift=1., two_sided=False):
    g = Graph(name, two_sided, root=ROOT + "/Materials")
    g.out(g.times(paint(g), float(lift)), "BASE_COLOR")
    g.out(float(rough), "ROUGHNESS")
    g.out(float(metal), "METALLIC")
    if normal:
        bump = g.node("TextureSample", texture=texture(normal), sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        soft = g.times((bump, "RGB"), g.rgb(.45, .45, 1.))
        g.out(g.node("Normalize", {"": soft}), "NORMAL")
    return done(g)


def face():
    """A painted face. Thin skin scatters a little warm light back where it turns away."""
    g = Graph("M_TownSkin", root=ROOT + "/Materials")
    look = g.node("TextureSampleParameter2D", parameter_name="Pattern", texture=first_face)
    edge = g.node("Fresnel", exponent=2.6, base_reflect_fraction=0.)
    warm = g.node("LinearInterpolate", {"A": g.rgb(1, 1, 1), "B": g.rgb(1.18, .95, .88), "Alpha": edge})
    g.out(g.times((look, "RGB"), warm), "BASE_COLOR")
    g.out(g.node("ScalarParameter", parameter_name="Rough", default_value=.52), "ROUGHNESS")
    g.out(.38, "SPECULAR")
    return done(g)


def done(g):
    if not edit.set_base_material_usage(g.mat, SKELETAL, True) and not edit.has_material_usage(g.mat, SKELETAL):
        raise RuntimeError("Cannot use on people: " + g.mat.get_name())
    return g.finish()


def variant(name, parent, dye=None, look=None, rough=None):
    path = f"{ROOT}/Materials/People/{name}"
    item = texture(path) if lib.does_asset_exist(path) else tools.create_asset(
        name, ROOT + "/Materials/People", u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew())
    edit.set_material_instance_parent(item, parent)
    if dye:
        edit.set_material_instance_vector_parameter_value(item, "Dye", u.LinearColor(*dye, 1.))
    if look:
        edit.set_material_instance_texture_parameter_value(item, "Pattern", look)
    if rough:
        edit.set_material_instance_scalar_parameter_value(item, "Rough", rough)
    edit.update_material_instance(item)
    if not lib.save_loaded_asset(item, False):
        raise RuntimeError("Cannot save " + path)
    return item


def bring(file, kind, folder):
    """Import one model without its materials and move it to a short fixed path."""
    wanted = f"{ROOT}/{folder}/{file.stem}"
    if lib.does_asset_exist(wanted):
        return u.load_asset(wanted), False
    pipeline = u.load_asset("/Interchange/Pipelines/DefaultGLTFAssetsPipeline")
    settings = pipeline.get_editor_property("mesh_pipeline")
    settings.set_editor_property("combine_static_meshes_behavior", u.InterchangeCombineStaticMeshesBehavior.ALL)
    settings.set_editor_property("combine_skeletal_meshes_behavior", u.InterchangeCombineSkeletalMeshesBehavior.BY_SKELETON)
    settings.set_editor_property("create_physics_asset", False)
    pipeline.get_editor_property("material_pipeline").set_editor_property("import_materials", False)
    common = pipeline.get_editor_property("common_skeletal_meshes_and_animations_properties")
    common.set_editor_property("skeleton", bones if kind is u.SkeletalMesh else None)
    stack = u.InterchangePipelineStackOverride()
    stack.add_pipeline(pipeline)
    stack.add_pipeline(u.load_asset("/Interchange/Pipelines/DefaultGLTFPipeline"))
    task = u.AssetImportTask()
    task.filename, task.destination_path = str(file), f"{ROOT}/Import/{file.stem}"
    task.automated = task.replace_existing = True
    task.save = False
    task.options = stack
    tools.import_asset_tasks([task])
    found = [a for a in map(u.load_asset, task.get_editor_property("imported_object_paths")) if isinstance(a, kind)]
    if len(found) != 1:
        raise RuntimeError(f"{file.name}: expected one mesh, found {found}")
    if kind is u.SkeletalMesh and found[0].get_editor_property("skeleton") != bones:
        raise RuntimeError(f"{file.name} did not take the hero's skeleton")
    if not lib.rename_asset(found[0].get_path_name().split(".")[0], wanted):
        raise RuntimeError("Cannot name " + wanted)
    return u.load_asset(wanted), True


def finish_person(mesh, wear):
    dressed = []                               # looping hands out copies, so collect the changed ones
    for slot in mesh.get_editor_property("materials"):
        slot.set_editor_property("material_interface", wear[part(slot.material_slot_name)])
        dressed.append(slot)
    mesh.set_editor_property("materials", dressed)
    if any(slot.get_editor_property("material_interface") is None for slot in mesh.get_editor_property("materials")):
        raise RuntimeError("Materials did not stay on " + mesh.get_name())


def person(file):
    who = file.stem
    mesh, fresh = bring(file, u.SkeletalMesh, "People")
    looks = embedded(file)
    wear = dict(shared)
    for key in ("wool", "linen"):
        wear[key] = variant(f"MI_{who}_{key}", shared["cloth"], dye=dyes[who][key])
    wear["skin"] = variant(f"MI_{who}_skin", skin, look=picture(looks["skin"], ROOT + "/Faces"))
    wear["eyes"] = variant("MI_" + looks["eyes"].stem, skin, look=picture(looks["eyes"], ROOT + "/Faces"), rough=.12)
    finish_person(mesh, wear)
    if fresh:
        lighter(mesh)
    save(mesh)


def lighter(mesh):
    if not bodies.regenerate_lod(mesh, 1 + len(SIZES), False, False):
        raise RuntimeError("Cannot make lighter versions of " + mesh.get_name())
    for index, size in enumerate(SIZES, 1):
        bodies.set_lod_properties(mesh, index, {"ScreenSize": f"(Default={size:.4f})", "LODHysteresis": "0.015"})


def save(mesh):
    if not lib.save_loaded_asset(mesh, False):
        raise RuntimeError("Cannot save " + mesh.get_name())
    box = mesh.get_bounds()
    u.log(f"Townsfolk {mesh.get_name()}: half size {box.box_extent.x:.0f} {box.box_extent.y:.0f} {box.box_extent.z:.0f} cm")


SCRATCH.mkdir(parents=True, exist_ok=True)
dyes = json.loads((SOURCE / "models/dyes.json").read_text())
hero = u.load_asset("/Game/LightBlade/Hero/hero")
bones = hero.get_editor_property("skeleton")
weave = {k: picture(SOURCE / f"textures/T_TownCloth_{k}.png", ROOT + "/Textures", normal=k == "Normal", data=k != "Normal") for k in ("Tone", "Normal", "Rough")}
people = [SOURCE / f"models/{who}.glb" for who in sorted(dyes)]
first_face = picture(embedded(people[0])["skin"], ROOT + "/Faces")
skin = face()
shared = {"cloth": cloth("M_TownCloth"), "leather": plain("M_TownLeather", .56, normal="/Game/LightBlade/Tex/brown_leather_nor_gl"),
          "hair": plain("M_TownHair", .47, lift=1.1, two_sided=True), "metal": plain("M_TownMetal", .36, 1., lift=1.35),
          "flesh": plain("M_TownFlesh", .52)}
shared["kit"] = shared["cloth"]
swaying = cloth("M_TownSway", True)
wood = plain("M_TownWood", .74, two_sided=True)

wrong = []
for count, file in enumerate(people + sorted((SOURCE / "models").glob("carry_*.glb")) + sorted((SOURCE / "models").glob("life_*.glb"))):
    try:
        if file in people:
            person(file)
        elif file.stem.startswith("carry_"):
            mesh, _ = bring(file, u.SkeletalMesh, "Life")
            finish_person(mesh, {**shared, "kit": wood})
            save(mesh)
        else:
            mesh, _ = bring(file, u.StaticMesh, "Life")
            windy = file.stem in ("life_pennants", "life_washing")
            wear = {**shared, "kit": wood, "cloth": swaying if windy else shared["cloth"]}
            for index, slot in enumerate(mesh.get_editor_property("static_materials")):
                mesh.set_material(index, wear[part(slot.material_slot_name)])
            nanite = mesh.get_editor_property("nanite_settings")
            nanite.set_editor_property("enabled", False)  # the project draws without it
            statics.set_nanite_settings(mesh, nanite, True)
            save(mesh)
    except Exception as error:
        wrong.append(file.stem)
        u.log_warning(f"Townsfolk {file.stem}: {error}")
    if count % 5 == 4:
        u.SystemLibrary.collect_garbage()
u.log(f"Townsfolk import finished, {len(wrong)} problems {wrong}")
if wrong:
    raise RuntimeError("Not everything was imported")
