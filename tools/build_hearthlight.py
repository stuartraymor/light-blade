"""One additive, vertex-painted flame material shared by all active fires."""
import unreal as u

folder = "/Game/LightBlade/World"
name = "M_Hearthlight"
assets = u.EditorAssetLibrary
edit = u.MaterialEditingLibrary
if assets.does_asset_exist(folder + "/" + name):
    mat = u.load_asset(folder + "/" + name)
    edit.delete_all_material_expressions(mat)
else:
    mat = u.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, u.Material, u.MaterialFactoryNew())
mat.set_editor_property("two_sided", True)
mat.set_editor_property("blend_mode", u.BlendMode.BLEND_ADDITIVE)
mat.set_editor_property("shading_model", u.MaterialShadingModel.MSM_UNLIT)
paint = edit.create_material_expression(mat, u.MaterialExpressionVertexColor, -650, 0)
heat = edit.create_material_expression(mat, u.MaterialExpressionMultiply, -320, -90)
heat.set_editor_property("const_b", 5.0)
assert edit.connect_material_expressions(paint, "", heat, "A")
assert edit.connect_material_property(heat, "", u.MaterialProperty.MP_EMISSIVE_COLOR)
assert edit.connect_material_property(paint, "A", u.MaterialProperty.MP_OPACITY)
edit.recompile_material(mat)
assert assets.save_loaded_asset(mat, False)

# Suppress the original frozen tongues in the imported mesh.
name = "M_CooledFlame"
if assets.does_asset_exist(folder + "/" + name):
    mat = u.load_asset(folder + "/" + name)
    edit.delete_all_material_expressions(mat)
else:
    mat = u.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, u.Material, u.MaterialFactoryNew())
mat.set_editor_property("blend_mode", u.BlendMode.BLEND_MASKED)
mat.set_editor_property("shading_model", u.MaterialShadingModel.MSM_UNLIT)
zero = edit.create_material_expression(mat, u.MaterialExpressionConstant, -200, 0)
zero.set_editor_property("r", 0.0)
assert edit.connect_material_property(zero, "", u.MaterialProperty.MP_OPACITY_MASK)
edit.recompile_material(mat)
assert assets.save_loaded_asset(mat, False)
