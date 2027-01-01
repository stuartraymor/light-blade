"""Import the new hero cast, their weapons and finishes. Run through build-heroes.bat.

Sources: SourceAssets/Heroes (*.glb, T_*.png, tex/*.png). Writes only /Game/LightBlade/Heroes.
Finished models are kept, so a stopped run can be started again. Delete an asset to import it afresh.
"""
from pathlib import Path
import hashlib
import json
import struct
import sys
import unreal as u

PROJECT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
sys.path.insert(0, str(PROJECT / "tools"))
from deepwood_graph import Graph, lib, texture, edit

ROOT = "/Game/LightBlade/Heroes"
SOURCE = PROJECT / "SourceAssets/Heroes"
tools = u.AssetToolsHelpers.get_asset_tools()
bodies = u.get_default_object(u.SkeletalMeshEditorSubsystem)
statics = u.get_default_object(u.StaticMeshEditorSubsystem)
MASKS = u.MaterialSamplerType.SAMPLERTYPE_MASKS
SKELETAL = u.MaterialUsage.MATUSAGE_SKELETAL_MESH
FIGURES = ("dawn", "tide", "rowan", "kaelen")
PROPS = ("dawn_sword", "kaelen_sword", "kaelen_scabbard", "kaelen_sheath", "kaelen_staff")
SIZES = (.20, .09, .035)      # lighter versions take over past the usual camera distance
# weave and how strong its grain is; the tile sizes match the previews (tools/herokit.py)
WEAVE = {**dict.fromkeys(("wool", "navy", "dark", "white", "trousers"), ("wool", .8)), **dict.fromkeys(("lining", "red", "shirt", "lace", "wrap", "grip2"), ("linen", .7)),
         **dict.fromkeys(("brown", "tan", "jerkin", "pack", "glove", "strap", "grip"), ("leather", .8)), **dict.fromkeys(("gold", "gold2", "steel", "steel2", "pewter", "pewter2", "iron", "fuller"), ("steel", .4))}
LEATHER_DARK = {"rowan": ("navy", "dark"), "kaelen": ("dark",)}          # these two wear leather under the same slot names
METAL = .35                   # full metal turns black here, where little is bright enough to be reflected (seen on the old Kaelen)
GLOW = {"crystal": 3.2, "glass": .5, "gem": 1.4, "ember": 2.0}


def picture(file, normal=False, data=False):
    path = f"{ROOT}/Textures/{Path(file).stem}"
    if lib.does_asset_exist(path):
        return texture(path)
    task = u.AssetImportTask()
    task.filename, task.destination_path = str(file), ROOT + "/Textures"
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


def number(g, name, value):
    return g.node("ScalarParameter", parameter_name=name, default_value=float(value))


def shade(g):
    """The baked fold shadows. PaintGamma puts a colour space slip in the importer right without a new import."""
    return g.node("Power", {"Base": (g.node("VertexColor"), ""), "Exp": number(g, "PaintGamma", 1.)})


def grain(g, first):
    stretch = g.node("ComponentMask", {"": g.node("VectorParameter", parameter_name="Stretch", default_value=u.LinearColor(1, 1, 1, 1))}, r=True, g=True, b=False, a=False)
    where = g.times(g.times(g.node("TextureCoordinate"), number(g, "Tile", 6.)), stretch)
    bump = g.node("TextureSampleParameter2D", {"UVs": where}, parameter_name="Weave", texture=first, sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    flat = g.node("LinearInterpolate", {"A": g.rgb(0, 0, 1), "B": (bump, "RGB"), "Alpha": number(g, "Grain", .7)})
    g.out(g.node("Normalize", {"": flat}), "NORMAL")
    return where


def around(g, source, amount):
    """The detail pictures hold their middle value at one half: 1 where nothing changes, less in dark places, more in light ones."""
    return g.node("LinearInterpolate", {"B": g.times(source, 2.), "Alpha": amount}, const_a=1.)


def dyed(g):
    tint = g.node("VectorParameter", parameter_name="Tint", default_value=u.LinearColor(1, 1, 1, 1))
    return g.times(shade(g), (tint, ""))


def done(g):
    if not edit.set_base_material_usage(g.mat, SKELETAL, True) and not edit.has_material_usage(g.mat, SKELETAL):
        raise RuntimeError("Cannot use on people: " + g.mat.get_name())
    return g.finish()


def cloth():
    g = Graph("M_HeroCloth", True, root=ROOT + "/Finish")
    where = grain(g, weave["wool"])
    fine = g.node("TextureSampleParameter2D", {"UVs": where}, parameter_name="Detail", texture=tones["wool"], sampler_type=MASKS)
    big = g.node("TextureSample", {"UVs": g.node("TextureCoordinate", u_tiling=1.3, v_tiling=1.3)}, texture=wear, sampler_type=MASKS)
    worn = g.times(around(g, (fine, "R"), number(g, "Tone", 1.)), around(g, (big, "R"), number(g, "Wear", 1.5)))
    edge = g.node("Fresnel", exponent=3.6, base_reflect_fraction=0.)
    lift = g.node("LinearInterpolate", {"Alpha": g.times(edge, number(g, "Edge", .35))}, const_a=1., const_b=2.)
    g.out(g.times(g.times(dyed(g), worn), lift), "BASE_COLOR")
    g.out(g.times(number(g, "Rough", .7), around(g, (fine, "G"), number(g, "RoughVary", 1.))), "ROUGHNESS")
    g.out(number(g, "Metal", 0.), "METALLIC")
    g.out(number(g, "Shine", .35), "SPECULAR")
    # The simulated cloak keeps its dye in the vertex colours, not fold shadows: Folds 0 there.
    g.out(g.node("LinearInterpolate", {"B": (g.node("VertexColor"), "R"), "Alpha": number(g, "Folds", 1.)}, const_a=1.), "AMBIENT_OCCLUSION")
    return done(g)


def hair():
    g = Graph("M_HeroHair", True, root=ROOT + "/Finish")
    where = grain(g, weave["hair"])
    tone = g.node("TextureSample", {"UVs": where}, texture=strands, sampler_type=g.kind(strands.get_path_name().split(".")[0]))
    # Brighter where it faces the viewer, darker at the sides, as the hair is drawn in the art.
    facing = g.node("Fresnel", exponent=1.6, base_reflect_fraction=0.)
    glow = g.node("LinearInterpolate", {"Alpha": facing}, const_a=1.12, const_b=.62)
    base = g.times(g.times(dyed(g), (tone, "RGB")), glow)
    g.out(base, "BASE_COLOR")
    g.out(g.times(base, number(g, "Fill", .03)), "EMISSIVE_COLOR")
    g.out(number(g, "Rough", .34), "ROUGHNESS")
    g.out(.5, "SPECULAR")
    return done(g)


def single_hairs():
    """Ribbons of fine strands over the solid locks. Red cuts the shape, green is light and dark."""
    g = Graph("M_HeroStrand", True, masked=.35, root=ROOT + "/Finish")
    cut = g.node("TextureSample", texture=fibres, sampler_type=MASKS)
    facing = g.node("Fresnel", exponent=1.6, base_reflect_fraction=0.)
    glow = g.node("LinearInterpolate", {"Alpha": facing}, const_a=1.12, const_b=.70)
    base = g.times(g.times(dyed(g), (cut, "G")), glow)
    g.out(base, "BASE_COLOR")
    g.out(g.times(base, number(g, "Fill", .03)), "EMISSIVE_COLOR")
    g.out((cut, "R"), "OPACITY_MASK")
    g.out(number(g, "Rough", .34), "ROUGHNESS")
    g.out(.5, "SPECULAR")
    return done(g)


def face(first, shut):
    g = Graph("M_HeroFace", False, root=ROOT + "/Finish")
    look = g.node("TextureSampleParameter2D", parameter_name="Look", texture=first)
    lids = g.node("TextureSampleParameter2D", parameter_name="Lids", texture=shut)
    now = g.node("LinearInterpolate", {"A": (look, "RGB"), "B": (lids, "RGB"), "Alpha": number(g, "Shut", 0.)})
    edge = g.node("Fresnel", exponent=2.6, base_reflect_fraction=0.)
    warm = g.node("LinearInterpolate", {"A": g.rgb(1, 1, 1), "B": g.rgb(1.16, .95, .88), "Alpha": edge})
    base = g.times(g.times(now, shade(g)), warm)
    g.out(base, "BASE_COLOR")
    g.out(g.times(base, number(g, "Fill", .05)), "EMISSIVE_COLOR")
    pores = g.node("TextureSample", {"UVs": g.node("TextureCoordinate", u_tiling=13., v_tiling=6.6)}, texture=skin_grain, sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    flat = g.node("LinearInterpolate", {"A": g.rgb(0, 0, 1), "B": (pores, "RGB"), "Alpha": number(g, "Pores", 0.)})
    g.out(g.node("Normalize", {"": flat}), "NORMAL")
    g.out(number(g, "Rough", .55), "ROUGHNESS")
    g.out(.38, "SPECULAR")
    return done(g)


def light():
    g = Graph("M_HeroGlow", False, root=ROOT + "/Finish")
    base = dyed(g)
    g.out(base, "BASE_COLOR")
    g.out(g.times(base, number(g, "Glow", 1.)), "EMISSIVE_COLOR")
    g.out(.10, "ROUGHNESS")
    return done(g)


def variant(name, parent, numbers=(), tint=None, looks=()):
    path = f"{ROOT}/Finish/{name}"
    item = texture(path) if lib.does_asset_exist(path) else tools.create_asset(name, ROOT + "/Finish", u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew())
    edit.set_material_instance_parent(item, parent)
    if tint:
        edit.set_material_instance_vector_parameter_value(item, "Tint", u.LinearColor(*tint, 1.))
    for key, value in dict(numbers).items():
        edit.set_material_instance_scalar_parameter_value(item, key, float(value))
    for key, value in dict(looks).items():
        edit.set_material_instance_texture_parameter_value(item, key, value)
    edit.update_material_instance(item)
    if not lib.save_loaded_asset(item, False):
        raise RuntimeError("Cannot save " + path)
    return item


def part(slot):
    return str(slot).removeprefix("lbh_").split(".")[0]


def recipe(file):
    data = file.read_bytes()
    size = struct.unpack("<I", data[12:16])[0]
    out = {}
    for mat in json.loads(data[20:20 + size])["materials"]:
        q = mat["pbrMetallicRoughness"]
        out[part(mat["name"])] = (q.get("baseColorFactor", [1, 1, 1, 1])[:3], q.get("roughnessFactor", 1.), q.get("metallicFactor", 1.))
    return out


def wardrobe(file):
    who, out = file.stem, {}
    for key, (tint, rough, metal) in recipe(file).items():
        name = f"MI_{who}_{key}"
        anime = who in ("dawn", "tide", "rowan")
        if key in ("face", "eye"):
            kind = "Eye" if key == "eye" else "Face"
            look = picture(SOURCE / f"T_{who.title()}_{kind}.png")
            lids = picture(SOURCE / f"T_{who.title()}_Shut.png") if anime else look
            out[key] = variant(name, skin, {"Rough": .12 if key == "eye" else .55, "Fill": .06 if anime else 0., "Pores": .45 if who == "kaelen" and key == "face" else 0.}, looks={"Look": look, "Lids": lids})
        elif key in ("hair", "hair2"):
            out[key] = variant(name, locks, {"Tile": TILES["hair"], "Rough": rough, "Fill": .035 if anime else 0.}, tint)
        elif key == "strand":
            out[key] = variant(name, ribbons, {"Rough": rough, "Fill": .035}, tint)
        elif key in GLOW:
            out[key] = variant(name, lamp, {"Glow": GLOW[key]}, tint)
        else:
            kind, strength = WEAVE.get(key, ("linen", .25))
            if key in LEATHER_DARK.get(who, ()):
                kind = "leather"
            if key in ("wood", "wood2"):
                kind, strength = "hair", .8
            out[key] = variant(name, wool, {"Tile": TILES[kind], "Grain": strength, "Rough": max(rough, .38) if metal > .5 else rough, "Metal": min(metal, METAL), "Edge": 0. if metal > .5 else .3 if kind in ("wool", "linen") else .08, "Shine": .5 if metal > .5 else .3,
                                             "Tone": 1. if kind in tones and key in WEAVE else 0., "RoughVary": 0. if key not in WEAVE else 1.4 if metal > .5 else 1.,
                                             "Wear": 0. if key not in WEAVE else .5 if metal > .5 or key in ("white", "lace") else 1.5},
                                tint, {"Weave": weave[kind], "Detail": tones.get(kind, tones["wool"])})
    return out


def bring(file, kind):
    wanted, mark = f"{ROOT}/{file.stem}/{file.stem}", hashlib.sha1(file.read_bytes()).hexdigest()
    if lib.does_asset_exist(wanted):
        old = u.load_asset(wanted)
        known = lib.get_metadata_tag(old, "HeroSource")
        if known == mark or not known and not file.stem.startswith("kaelen"):   # Kaelen's pieces of 31 December were made anew
            lib.set_metadata_tag(old, "HeroSource", mark)
            return old, False
        del old
        u.log(f"Heroes {file.stem}: replacing the earlier model")
        if not lib.delete_asset(wanted):
            raise RuntimeError("Cannot replace " + wanted)
    pipeline = u.load_asset("/Interchange/Pipelines/DefaultGLTFAssetsPipeline")
    settings = pipeline.get_editor_property("mesh_pipeline")
    settings.set_editor_property("combine_static_meshes_behavior", u.InterchangeCombineStaticMeshesBehavior.ALL)
    settings.set_editor_property("combine_skeletal_meshes_behavior", u.InterchangeCombineSkeletalMeshesBehavior.BY_SKELETON)
    settings.set_editor_property("create_physics_asset", False)
    pipeline.get_editor_property("material_pipeline").set_editor_property("import_materials", False)
    pipeline.get_editor_property("common_skeletal_meshes_and_animations_properties").set_editor_property("skeleton", None)
    stack = u.InterchangePipelineStackOverride()
    stack.add_pipeline(pipeline)
    stack.add_pipeline(u.load_asset("/Interchange/Pipelines/DefaultGLTFPipeline"))
    task = u.AssetImportTask()
    task.filename, task.destination_path = str(file), f"{ROOT}/Import/{file.stem}"
    task.automated = task.replace_existing = True
    task.save = True
    task.options = stack
    tools.import_asset_tasks([task])
    found = [a for a in map(u.load_asset, task.get_editor_property("imported_object_paths")) if isinstance(a, kind)]
    if len(found) != 1:
        raise RuntimeError(f"{file.name}: expected one mesh, found {found}")
    if not lib.rename_asset(found[0].get_path_name().split(".")[0], wanted):
        raise RuntimeError("Cannot name " + wanted)
    made = u.load_asset(wanted)
    lib.set_metadata_tag(made, "HeroSource", mark)
    return made, True


def save(mesh):
    if not lib.save_loaded_asset(mesh, False):
        raise RuntimeError("Cannot save " + mesh.get_name())
    box = mesh.get_bounds()
    u.log(f"Heroes {mesh.get_name()}: half size {box.box_extent.x:.0f} {box.box_extent.y:.0f} {box.box_extent.z:.0f} cm")


def figure(file):
    mesh, fresh = bring(file, u.SkeletalMesh)
    wear, dressed = wardrobe(file), []         # looping hands out copies, so collect the changed ones
    for slot in mesh.get_editor_property("materials"):
        slot.set_editor_property("material_interface", wear[part(slot.material_slot_name)])
        dressed.append(slot)
    mesh.set_editor_property("materials", dressed)
    if fresh:
        if not bodies.regenerate_lod(mesh, 1 + len(SIZES), False, False):
            raise RuntimeError("Cannot make lighter versions of " + file.stem)
        for index, size in enumerate(SIZES, 1):
            bodies.set_lod_properties(mesh, index, {"ScreenSize": f"(Default={size:.4f})", "LODHysteresis": "0.015"})
    save(mesh)


def prop(file):
    mesh, _ = bring(file, u.StaticMesh)
    wear = wardrobe(file)
    for index, slot in enumerate(mesh.get_editor_property("static_materials")):
        mesh.set_material(index, wear[part(slot.material_slot_name)])
    nanite = mesh.get_editor_property("nanite_settings")
    nanite.set_editor_property("enabled", False)  # the project draws without it
    statics.set_nanite_settings(mesh, nanite, True)
    save(mesh)


TILES = {'wool': 9.0, 'linen': 4.5, 'leather': 4.0, 'steel': 5.0, 'hair': 1.0}
weave = {k: picture(SOURCE / f"tex/{k}_nor.png", normal=True) for k in ("wool", "linen", "leather", "steel", "hair")}
strands = picture(SOURCE / "tex/hair_tone.png")
tones = {k: picture(SOURCE / f"tex/{k}_tone.png", data=True) for k in ("wool", "linen", "leather", "steel")}
wear, fibres = (picture(SOURCE / f"tex/{k}.png", data=True) for k in ("wear", "strand"))
skin_grain = picture(SOURCE / "tex/skin_nor.png", normal=True)
wool, locks, ribbons, lamp = cloth(), hair(), single_hairs(), light()
skin = face(picture(SOURCE / "T_Dawn_Face.png"), picture(SOURCE / "T_Dawn_Shut.png"))
def cloak():
    """Kaelen's simulated cloak. DBCape paints dye, mud and seams into the vertex colours; the tint takes the dye to the art's grey-green."""
    item = variant("MI_kaelen_cloak", wool, {"Tile": 6., "Grain": .8, "Rough": .9, "Metal": 0., "Edge": .3, "Shine": .3, "Tone": 1., "RoughVary": 1., "Wear": 1.5, "Folds": 0.},
                   (.77, .67, .82), {"Weave": weave["wool"], "Detail": tones["wool"]})
    edit.set_material_instance_vector_parameter_value(item, "Stretch", u.LinearColor(1., .55, 1., 1.))
    edit.update_material_instance(item)
    if not lib.save_loaded_asset(item, False):
        raise RuntimeError("Cannot save the cloak's finish")


cloak()
wrong = []
for name in PROPS + FIGURES:
    try:
        (figure if name in FIGURES else prop)(SOURCE / f"{name}.glb")
    except Exception as error:
        wrong.append(name)
        u.log_warning(f"Heroes {name}: {error}")
    u.SystemLibrary.collect_garbage()
u.log(f"Heroes import finished, {len(wrong)} problems {wrong}")
if wrong:
    raise RuntimeError("Not everything was imported")
