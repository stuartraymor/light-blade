"""Project the existing seamless cloud noise across the Frontier daylight key."""
import unreal as u

edit = u.MaterialEditingLibrary
lib = u.EditorAssetLibrary
folder = "/Game/LightBlade/World"
name = "M_CloudShade"
path = folder + "/" + name
if lib.does_asset_exist(path):
    mat = u.load_asset(path)
    edit.delete_all_material_expressions(mat)
else:
    mat = u.AssetToolsHelpers.get_asset_tools().create_asset(
        name, folder, u.Material, u.MaterialFactoryNew())
mat.set_editor_property("material_domain", u.MaterialDomain.MD_LIGHT_FUNCTION)


def node(kind, x, y, **settings):
    n = edit.create_material_expression(mat, getattr(u, "MaterialExpression" + kind), x, y)
    for key, value in settings.items():
        n.set_editor_property(key, value)
    return n


def link(a, b, pin, channel=""):
    assert edit.connect_material_expressions(a, channel, b, pin)


# Project along the sun direction at pitch -31 and yaw 97. The mask stays
# fixed to the land across camera movement, independent of the light atlas.
pos = node("WorldPosition", -1750, -30)
uv = node("AppendVector", -900, -20)
for i, axis in enumerate(((1., 0., -.203), (0., 1., 1.652))):
    row = node("DotProduct", -1200, i*280)
    scale = (36800., 22400.)[i]
    vec = node("Constant3Vector", -1550, 160+i*280,
               constant=u.LinearColor(*(v/scale for v in axis), 1.))
    link(pos, row, "A")
    link(vec, row, "B")
    link(row, uv, ("A","B")[i])

tex = u.load_asset("/Game/LightBlade/Tex/noise")
assert tex.get_editor_property("srgb")
sample = node("TextureSample", -700, 0, texture=tex)
link(uv, sample, "UVs")
# The source is sRGB, so midpoint grey reads as 0.214. Keep indirect
# skylight intact and let broken sunlight through over the brighter slopes.
gain = node("Multiply", -440, 40, const_b=2.15)
link(sample, gain, "A", "R")
bias = node("Add", -210, 40, const_b=.285)
link(gain, bias, "A")
limit = node("Saturate", 20, 40)
link(bias, limit, "")
assert edit.connect_material_property(limit, "", u.MaterialProperty.MP_EMISSIVE_COLOR)
edit.recompile_material(mat)
assert lib.save_loaded_asset(mat, False)
u.log("CloudShade saved")
