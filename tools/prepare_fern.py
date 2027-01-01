"""Restore the separate CC0 Poly Haven opacity maps on gameplay plants.

Source pages at https://polyhaven.com/a/<asset>. The glTFs reference
opaque JPEG colour. The matching PNG masks use the same atlas.
Run after import_assets.py with commandlet rendering enabled.
"""
import os
import unreal as u

edit = u.MaterialEditingLibrary
lib = u.EditorAssetLibrary
assets = u.AssetToolsHelpers.get_asset_tools()
folder = "/Game/LightBlade/Trial"


def prepare(asset, label):
    name = "M_" + label
    path = folder + "/" + name
    texture_root = f"/Game/LightBlade/Import/props/{asset}/{asset}/Textures/{asset}_"
    alpha_name = asset + "_alpha_2k"
    target = "/Game/LightBlade/Tex/" + alpha_name
    if not lib.does_asset_exist(target):
        task = u.AssetImportTask()
        task.set_editor_property("filename", u.Paths.convert_relative_path_to_full(
            u.Paths.project_dir() + "SourceAssets/tex/" + alpha_name + ".png"))
        task.set_editor_property("destination_path", "/Game/LightBlade/Tex")
        task.set_editor_property("automated", True)
        assets.import_asset_tasks([task])
    alpha = u.load_asset(target)
    assert alpha, target
    alpha.set_editor_property("compression_settings", u.TextureCompressionSettings.TC_MASKS)
    alpha.set_editor_property("srgb", False)
    assert lib.save_loaded_asset(alpha, False)

    if lib.does_asset_exist(path):
        mat = u.load_asset(path)
        edit.delete_all_material_expressions(mat)
    else:
        mat = assets.create_asset(name, folder, u.Material, u.MaterialFactoryNew())


    def node(kind, x, y, **settings):
        n = edit.create_material_expression(mat, getattr(u, "MaterialExpression" + kind), x, y)
        for key, value in settings.items():
            n.set_editor_property(key, value)
        return n


    def output(src, prop, channel=""):
        assert edit.connect_material_property(src, channel, getattr(u.MaterialProperty, "MP_" + prop))


    mat.set_editor_property("blend_mode", u.BlendMode.BLEND_MASKED)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("opacity_mask_clip_value", .36)
    colour = node("TextureSample", -750, -330, texture=u.load_asset(texture_root + "diff_1k"))
    mask = node("TextureSample", -750, 0, texture=alpha,
                sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
    output(mask, "OPACITY_MASK", "R")
    output(colour, "BASE_COLOR", "RGB")
    output(node("Constant", -380, 80, r=.74), "ROUGHNESS")
    output(node("Constant", -380, 210, r=.21), "SPECULAR")
    # Cancel the back-face normal flip on these thin folded leaves.
    normal = node("TextureSample", -970, 390, texture=u.load_asset(texture_root + "nor_gl_1k"),
                  sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    both = node("Multiply", -400, 380)
    assert edit.connect_material_expressions(normal, "RGB", both, "A")
    assert edit.connect_material_expressions(node("TwoSidedSign", -750, 690), "", both, "B")
    output(both, "NORMAL")
    edit.set_base_material_usage(mat, u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    edit.recompile_material(mat)
    assert lib.save_loaded_asset(mat, False)
    mesh = u.load_asset("/Game/LightBlade/Models/" + asset)
    # Both weed slots reference the same diffuse and normal atlases.
    slots = mesh.get_editor_property("static_materials")
    assert 1 <= len(slots) <= (2 if asset == "weed_plant_02" else 1)
    for slot in range(len(slots)):
        mesh.set_material(slot, mat)
    assert lib.save_loaded_asset(mesh, False)
    u.log("Plant cutout assigned to " + mesh.get_path_name())


plants = {"fern_02": "Fern", "shrub_03": "ShrubLeaf", "nettle_plant": "NettleLeaf",
          "weed_plant_02": "RoadWeed", "dandelion_01": "Dandelion"}
for plant, label in plants.items():
    if not os.getenv("LIGHTBLADE_SKIP_FERN") or plant != "fern_02":
        prepare(plant, label)
