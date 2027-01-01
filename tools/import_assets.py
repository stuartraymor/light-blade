"""Bring SourceAssets into the Unreal project.

Run with the editor closed:
  UnrealEditor-Cmd.exe LightBlade.uproject -run=pythonscript -script=tools/import_assets.py -AllowCommandletRendering
Use forward slashes in the script path, because "\t" is read as a tab. Materials need the rendering switch.

Everything ends up at the fixed paths that DBAssets.h looks for:
  Models/<mesh>  Hero/hero  Hero/A_<clip>  Audio/<sound>  Tex/<texture>  Materials/M_<name>  Maps/Path
Assets that already exist are kept, so the script can be run again after a failure.
"""
import os
import re

import unreal

ROOT = "/Game/LightBlade"
SOURCE = os.path.join(unreal.SystemLibrary.convert_to_absolute_path(unreal.Paths.project_dir()), "SourceAssets")
lib = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
edit = unreal.MaterialEditingLibrary
problems = []


def combined():
    """Unreal's own glTF import settings, changed in memory only, so that all parts of a file become one mesh."""
    base = "/Interchange/Pipelines/"
    assets = unreal.load_asset(base + "DefaultGLTFAssetsPipeline")
    meshes = assets.get_editor_property("mesh_pipeline")
    meshes.set_editor_property("combine_skeletal_meshes_behavior", unreal.InterchangeCombineSkeletalMeshesBehavior.BY_SKELETON)
    meshes.set_editor_property("combine_static_meshes_behavior", unreal.InterchangeCombineStaticMeshesBehavior.ALL)
    stack = unreal.InterchangePipelineStackOverride()
    stack.add_pipeline(assets)
    stack.add_pipeline(unreal.load_asset(base + "DefaultGLTFPipeline"))
    return stack


def separate():
    meshes = unreal.load_asset("/Interchange/Pipelines/DefaultGLTFAssetsPipeline").get_editor_property("mesh_pipeline")
    meshes.set_editor_property("combine_static_meshes_behavior", unreal.InterchangeCombineStaticMeshesBehavior.DO_NOT_COMBINE)


def import_file(path, folder, name="", options=None):
    task = unreal.AssetImportTask()
    if options:
        task.options = options
    task.filename = path
    task.destination_path = folder
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = True
    tools.import_asset_tasks([task])
    found = list(task.imported_object_paths)
    if not found:
        problems.append("nothing imported from " + path)
    return found


def files(folder, *endings):
    base = os.path.join(SOURCE, folder)
    return [os.path.join(base, f) for f in sorted(os.listdir(base)) if f.lower().endswith(endings)]


def stem(path):
    return os.path.splitext(os.path.basename(path))[0]


def rename(asset_path, wanted):
    asset_path = asset_path.split(".")[0]
    if asset_path == wanted:
        return
    if lib.does_asset_exist(wanted):
        lib.delete_asset(wanted)
    if not lib.rename_asset(asset_path, wanted):
        problems.append("could not rename %s to %s" % (asset_path, wanted))


# ---------------------------------------------------------------- textures and sounds
def textures():
    for path in files("tex", ".jpg", ".png"):
        name = stem(path)
        target = "%s/Tex/%s" % (ROOT, name)
        if lib.does_asset_exist(target):
            continue
        import_file(path, ROOT + "/Tex", name)
        tex = unreal.load_asset(target)
        if not tex:
            continue
        if name.endswith("_nor_gl"):
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            tex.set_editor_property("srgb", False)
            tex.set_editor_property("flip_green_channel", True)  # OpenGL normals to Unreal's
        elif name.endswith("_arm"):
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
            tex.set_editor_property("srgb", False)
        lib.save_loaded_asset(tex)


def sounds():
    for path in files("audio", ".ogg"):
        name = stem(path)
        target = "%s/Audio/%s" % (ROOT, name)
        if lib.does_asset_exist(target):
            continue
        import_file(path, ROOT + "/Audio", name)
        wave = unreal.load_asset(target)
        if wave and (name.startswith("mus_") or name in ("crowd", "wind", "birds")):
            wave.set_editor_property("looping", True)
            lib.save_loaded_asset(wave)


# ---------------------------------------------------------------- materials
def node(mat, cls, x, y):
    return edit.create_material_expression(mat, cls, x, y)


def material(name, tex=None, tint=(1, 1, 1), rough=0.75, metal=0.0, cutout=None, two_sided=False,
             tiling=1.0, glow=None, skinned=False, instanced=False, specular=None):
    path = "%s/Materials/M_%s" % (ROOT, name)
    if lib.does_asset_exist(path):
        return
    mat = tools.create_asset("M_" + name, ROOT + "/Materials", unreal.Material, unreal.MaterialFactoryNew())
    P = unreal.MaterialProperty
    mat.set_editor_property("two_sided", two_sided or cutout is not None)
    colour = node(mat, unreal.MaterialExpressionConstant3Vector, -700, 0)
    colour.set_editor_property("constant", unreal.LinearColor(tint[0], tint[1], tint[2], 1))

    def sample(asset, y, kind):
        found = unreal.load_asset("%s/Tex/%s" % (ROOT, asset))
        if not found:
            return None
        s = node(mat, unreal.MaterialExpressionTextureSample, -700, y)
        s.set_editor_property("texture", found)
        s.set_editor_property("sampler_type", kind)
        if tiling != 1.0:
            uv = node(mat, unreal.MaterialExpressionTextureCoordinate, -950, y)
            uv.set_editor_property("u_tiling", tiling)
            uv.set_editor_property("v_tiling", tiling)
            edit.connect_material_expressions(uv, "", s, "UVs")
        return s

    S = unreal.MaterialSamplerType
    base = sample((tex + "_diff") if tex else cutout, 250, S.SAMPLERTYPE_COLOR) if (tex or cutout) else None
    if base:
        mul = node(mat, unreal.MaterialExpressionMultiply, -350, 100)
        edit.connect_material_expressions(base, "RGB", mul, "A")
        edit.connect_material_expressions(colour, "", mul, "B")
        edit.connect_material_property(mul, "", P.MP_BASE_COLOR)
    else:
        edit.connect_material_property(colour, "", P.MP_BASE_COLOR)
    if cutout and base:
        mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        edit.connect_material_property(base, "A", P.MP_OPACITY_MASK)

    arm = sample(tex + "_arm", 550, S.SAMPLERTYPE_MASKS) if tex else None
    if arm:
        edit.connect_material_property(arm, "R", P.MP_AMBIENT_OCCLUSION)
        edit.connect_material_property(arm, "G", P.MP_ROUGHNESS)
    else:
        r = node(mat, unreal.MaterialExpressionConstant, -350, 450)
        r.set_editor_property("r", rough)
        edit.connect_material_property(r, "", P.MP_ROUGHNESS)
    normal = sample(tex + "_nor_gl", 850, S.SAMPLERTYPE_NORMAL) if tex else None
    if normal:
        edit.connect_material_property(normal, "RGB", P.MP_NORMAL)
    elif cutout and instanced:
        # Plant cards have normals that point up. Unreal flips them on the back faces, which turns those black: flip them back.
        flat = node(mat, unreal.MaterialExpressionConstant2Vector, -700, 850)
        sign = node(mat, unreal.MaterialExpressionTwoSidedSign, -700, 950)
        up = node(mat, unreal.MaterialExpressionAppendVector, -350, 850)
        edit.connect_material_expressions(flat, "", up, "A")
        edit.connect_material_expressions(sign, "", up, "B")
        edit.connect_material_property(up, "", P.MP_NORMAL)
    if metal:
        m = node(mat, unreal.MaterialExpressionConstant, -350, 600)
        m.set_editor_property("r", metal)
        edit.connect_material_property(m, "", P.MP_METALLIC)
    if specular is not None:
        s = node(mat, unreal.MaterialExpressionConstant, -350, 680)
        s.set_editor_property("r", specular)
        edit.connect_material_property(s, "", P.MP_SPECULAR)
    if glow:
        g = node(mat, unreal.MaterialExpressionConstant3Vector, -350, 750)
        g.set_editor_property("constant", unreal.LinearColor(glow[0], glow[1], glow[2], 1))
        edit.connect_material_property(g, "", P.MP_EMISSIVE_COLOR)
    if skinned:
        edit.set_material_usage(mat, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    if instanced:
        edit.set_material_usage(mat, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    edit.recompile_material(mat)
    lib.save_loaded_asset(mat)


def slash_material():
    """Unlit additive glow that takes its colour and fade from the vertices."""
    path = ROOT + "/Materials/M_slash"
    if lib.does_asset_exist(path):
        return
    mat = tools.create_asset("M_slash", ROOT + "/Materials", unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    mat.set_editor_property("two_sided", True)
    colour = node(mat, unreal.MaterialExpressionVertexColor, -600, 0)
    power = node(mat, unreal.MaterialExpressionConstant, -600, 200)
    power.set_editor_property("r", 14.0)
    mul = node(mat, unreal.MaterialExpressionMultiply, -300, 0)
    edit.connect_material_expressions(colour, "", mul, "A")
    edit.connect_material_expressions(power, "", mul, "B")
    edit.connect_material_property(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    edit.connect_material_property(colour, "A", unreal.MaterialProperty.MP_OPACITY)
    edit.recompile_material(mat)
    lib.save_loaded_asset(mat)


def path_material():
    """Soil that dithers away at the sides of the path, using the vertex alpha."""
    path = ROOT + "/Materials/M_path"
    if lib.does_asset_exist(path):
        return
    material("path", "farm_soil", tint=(0.8, 0.72, 0.62))
    mat = unreal.load_asset(path)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    colour = node(mat, unreal.MaterialExpressionVertexColor, -700, 1100)
    dither = node(mat, unreal.MaterialExpressionMaterialFunctionCall, -400, 1100)
    dither.set_editor_property("material_function", unreal.load_asset(
        "/Engine/Functions/Engine_MaterialFunctions02/Utility/DitherTemporalAA"))
    edit.connect_material_expressions(colour, "A", dither, "Alpha Threshold")
    edit.connect_material_property(dither, "", unreal.MaterialProperty.MP_OPACITY_MASK)
    edit.recompile_material(mat)
    lib.save_loaded_asset(mat)


def materials():
    path_material()
    ground = dict(cobblestone="cobblestone_floor_08", grass_ground="leafy_grass", forest_ground="forrest_ground_01",
                  farm_soil="farm_soil")
    for name, tex in ground.items():
        # The scanned grass is dry and yellow, so it is tinted toward a cooler green.
        material(name, tex, tint=(0.5, 0.72, 0.42) if name == "grass_ground" else (1, 1, 1))
    material("castle_wall", "medieval_blocks_05", tiling=3.0)
    material("chitin", "chitin", tint=(0.8, 0.7, 0.7))
    material("snake", "snake")
    # Hero and townsfolk
    skinned = dict(skinned=True)
    material("skin", "skin", rough=0.5, **skinned)
    material("eyes", None, tint=(0.35, 0.3, 0.25), rough=0.15, **skinned)
    material("brows", None, tint=(0.02, 0.013, 0.01), **skinned)
    material("shirt", "hessian_230", tint=(0.55, 0.5, 0.42), **skinned)
    material("trousers", "hessian_230", tint=(0.22, 0.2, 0.18), **skinned)
    for part in ("boots", "bracers", "jerkin", "skirt", "belt"):
        material(part, "fabric_leather_02", tint=(0.4, 0.3, 0.24) if part != "belt" else (0.2, 0.14, 0.1), **skinned)
    for style in ("short", "swept", "long", "tied"):
        material("hair_" + style, None, cutout="hair", tint=(0.06, 0.04, 0.03), rough=0.65,
                 specular=0.1, **skinned)  # low, or the sky turns black hair silver
    # Plants
    plant = dict(instanced=True)
    material("bark_oak", "bark_brown_02", **plant)
    material("bark_fir", "bark_brown_02", tint=(0.8, 0.7, 0.6), **plant)
    for name, card in dict(leaf="card_leaf", fir="card_fir", moss="card_moss", grass="card_grass", wheat="card_wheat").items():
        material(name, None, cutout=card, rough=0.8, **plant)
    # Weapons and monster details
    material("steel", None, tint=(0.62, 0.64, 0.68), rough=0.25, metal=1.0)
    material("iron", None, tint=(0.2, 0.19, 0.18), rough=0.45, metal=1.0, instanced=True)
    material("grip", None, tint=(0.05, 0.03, 0.02))
    material("staff", None, tint=(0.12, 0.07, 0.04), instanced=True)
    material("crystal", None, tint=(0.9, 0.7, 0.4), rough=0.1, glow=(6, 3.4, 1.2))
    material("eye", None, tint=(0.02, 0.0, 0.0), rough=0.08, glow=(1.6, 0.35, 0.05))
    material("fang", None, tint=(0.45, 0.36, 0.22), rough=0.35)
    material("mouth", None, tint=(0.18, 0.03, 0.03), rough=0.3)
    material("tongue", None, tint=(0.08, 0.01, 0.02), rough=0.3)
    slash_material()


# ---------------------------------------------------------------- models
def assign(mesh, slots_property):
    """Give each slot the material that has the slot's name."""
    slots = mesh.get_editor_property(slots_property)
    changed = []
    for slot in slots:
        name = re.sub(r"[._]\d+$", "", str(slot.get_editor_property("material_slot_name")))
        found = unreal.load_asset("%s/Materials/M_%s" % (ROOT, name))
        if found:
            slot.set_editor_property("material_interface", found)
        elif slot.get_editor_property("material_interface") is None:
            problems.append("no material for slot %s of %s" % (name, mesh.get_name()))
        changed.append(slot)
    mesh.set_editor_property(slots_property, changed)
    lib.save_loaded_asset(mesh)


def models():
    own = {"spider": ["body", "abdomen", "coxa", "femur", "tibia", "tarsus"], "snake": ["head", "jaw"],
           "trees": ["oak0", "oak1", "oak2", "fir0", "fir1", "fir2"], "patches": ["grass0", "grass1", "wheat"],
           "weapons": ["sword", "staff", "pole"]}
    for file, wanted in own.items():
        if all(lib.does_asset_exist("%s/Models/%s" % (ROOT, w)) for w in wanted):
            continue
        folder = "%s/Import/%s" % (ROOT, file)
        import_file(os.path.join(SOURCE, "models", file + ".glb"), folder)
        meshes = {}
        for path in lib.list_assets(folder, recursive=True):
            asset = unreal.load_asset(path)
            if isinstance(asset, unreal.StaticMesh):
                meshes[asset.get_name()] = path
        for name in wanted:
            match = next((p for n, p in meshes.items() if n == name or n.lower().endswith("_" + name)), None)
            if not match:
                problems.append("%s.glb: no mesh called %s, found %s" % (file, name, sorted(meshes)))
                continue
            rename(match, "%s/Models/%s" % (ROOT, name))
            assign(unreal.load_asset("%s/Models/%s" % (ROOT, name)), "static_materials")

    # Scanned props keep the materials that come inside their files.
    # These are one object made of several parts. The other files with several meshes hold variants, and the first is used.
    whole = ("kite_shield", "large_castle_door", "wooden_barrels_01", "wooden_bucket_01", "wooden_crate_01", "wooden_crate_02",
             "wooden_lantern_01")
    for path in files("models/props", ".glb"):
        name = stem(path)
        if lib.does_asset_exist("%s/Models/%s" % (ROOT, name)):
            continue
        folder = "%s/Import/props/%s" % (ROOT, name)
        import_file(path, folder, options=combined() if name in whole else None)
        separate()
        meshes = [p for p in lib.list_assets(folder, recursive=True) if isinstance(unreal.load_asset(p), unreal.StaticMesh)]
        if len(meshes) != 1 and (name in whole or not meshes):
            problems.append("%s: expected one mesh, found %d" % (name, len(meshes)))
        if meshes:
            rename(meshes[0], "%s/Models/%s" % (ROOT, name))


def own_copy(shared):
    """Copy a shared engine material into the project, with its parents, and allow it on instanced meshes."""
    target = "%s/Materials/Shared/%s" % (ROOT, shared.get_name())
    if lib.does_asset_exist(target):
        return unreal.load_asset(target)
    copy = lib.duplicate_asset(shared.get_path_name().split(".")[0], target)
    if isinstance(copy, unreal.MaterialInstanceConstant):
        edit.set_material_instance_parent(copy, own_copy(shared.get_editor_property("parent")))
        edit.update_material_instance(copy)
    else:
        edit.set_material_usage(copy, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
        edit.recompile_material(copy)
    lib.save_loaded_asset(copy, only_if_is_dirty=False)
    return copy


def prop_usage():
    """The world places its props as instances, which the engine's shared glTF materials do not allow."""
    for path in files("models/props", ".glb"):
        mesh = unreal.load_asset("%s/Models/%s" % (ROOT, stem(path)))
        for slot in mesh.get_editor_property("static_materials") if mesh else []:
            mat = slot.get_editor_property("material_interface")
            if not isinstance(mat, unreal.MaterialInstanceConstant):
                continue
            parent = mat.get_editor_property("parent")
            if parent and not parent.get_path_name().startswith(ROOT):
                edit.set_material_instance_parent(mat, own_copy(parent))
                edit.update_material_instance(mat)
                lib.save_loaded_asset(mat, only_if_is_dirty=False)

def hero():
    if lib.does_asset_exist(ROOT + "/Hero/hero"):
        return
    folder = ROOT + "/Import/hero"
    import_file(os.path.join(SOURCE, "models", "hero.glb"), folder, options=combined())
    clips, bodies = [], []
    for path in lib.list_assets(folder, recursive=True):
        asset = unreal.load_asset(path)
        if isinstance(asset, unreal.SkeletalMesh):
            bodies.append(path)
        elif isinstance(asset, unreal.AnimSequence):
            clips.append((asset.get_name(), path))
    if len(bodies) != 1:
        problems.append("hero: expected one combined body, found %s" % bodies)
    if bodies:
        rename(bodies[0], ROOT + "/Hero/hero")
        assign(unreal.load_asset(ROOT + "/Hero/hero"), "materials")
    names = ["idle", "talk", "walk", "jog", "sprint", "roll", "hit", "death", "ready", "ual_slash", "jab", "sit", "interact",
             "fix", "cast_loop", "jump", "stroll", "torch", "guard", "light1", "light2", "light3", "heavy", "crescent",
             "kick", "palm", "ward", "cast", "surge"]
    for want in names:
        match = next((p for n, p in clips if re.fullmatch(r"(hero[_|.]?)?%s" % want, n, re.I)), None)
        if match:
            rename(match, "%s/Hero/A_%s" % (ROOT, want))
        else:
            problems.append("hero: no clip called %s" % want)
    if clips:
        unreal.log("LightBlade clips found: %s" % [c[0] for c in clips])


def level():
    if not lib.does_asset_exist(ROOT + "/Maps/Path"):
        unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).new_level(ROOT + "/Maps/Path")
        unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level()


for step in (textures, sounds, materials, models, prop_usage, hero, level):
    try:
        step()
        unreal.log("LightBlade import: %s done" % step.__name__)
    except Exception as error:  # carry on, so that one run shows every problem
        problems.append("%s stopped: %s" % (step.__name__, error))

for line in problems:
    unreal.log_warning("LightBlade import: " + line)
unreal.log("LightBlade import finished with %d problems" % len(problems))
