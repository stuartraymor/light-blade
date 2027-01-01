"""Build the Bark Spider's painted shell in Unreal after importing the terrain textures."""
import unreal as u

edit = u.MaterialEditingLibrary
lib = u.EditorAssetLibrary
folder = "/Game/LightBlade/Trial"
name = "M_BarkChitin"
path = folder + "/" + name
mask = u.load_asset("/Game/LightBlade/Tex/bark_brown_02_arm")
assert mask and not mask.get_editor_property("srgb"), "Expected the linear bark ARM texture"

if lib.does_asset_exist(path):
    mat = u.load_asset(path)
    edit.delete_all_material_expressions(mat)
else:
    mat = u.AssetToolsHelpers.get_asset_tools().create_asset(
        name, folder, u.Material, u.MaterialFactoryNew())
assert mat, path


def node(kind, x, y, **settings):
    n = edit.create_material_expression(mat, getattr(u, "MaterialExpression" + kind), x, y)
    assert n, kind
    for prop, value in settings.items():
        n.set_editor_property(prop, value)
    return n


def connect(src, dst, pin="", channel=""):
    if not edit.connect_material_expressions(src, channel, dst, pin):
        raise RuntimeError(f"Cannot connect {src} [{channel}] to {dst} [{pin}]")


def output(src, prop):
    assert edit.connect_material_property(src, "", getattr(u.MaterialProperty, "MP_" + prop)), prop


# The GLB spans 2.3199 metres. The imported bind mesh spans 231.99 cm,
# displayed as 266.79 cm at BuildRig's scale of 1.15. Generate both UV
# pairs before skinning to keep the grain on the bending legs.
position = node("PreSkinnedPosition", -2250, 40)


def projected_mask(axis_u, axis_v, repeat_cm, y):
    uv = node("AppendVector", -1450, y)
    for axis, pin, offset in ((axis_u, "A", -125), (axis_v, "B", 125)):
        scale = 1.15 / repeat_cm
        vector = node("Constant3Vector", -2130, y + offset,
                      constant=u.LinearColor(axis[0]*scale, axis[1]*scale, axis[2]*scale, 1.))
        dot = node("DotProduct", -1700, y + offset)
        connect(position, dot, "A")
        connect(vector, dot, "B")
        connect(dot, uv, pin)
    interpolated = node("VertexInterpolator", -1250, y)
    connect(uv, interpolated, "VS")
    sample = node("TextureSample", -1040, y, texture=mask,
                  sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
    connect(interpolated, sample, "UVs")
    return sample


# Each projection has orthogonal axes. Their opposing slopes retain
# structure on the steep shins as well as the nearly horizontal carapace.
large = projected_mask((.8, .6, 0.), (-.36, .48, .8), 34., -410)
fine = projected_mask((.6, -.8, 0.), (.64, .48, .6), 15., 310)
grain = node("LinearInterpolate", -730, -120, const_alpha=.34)
connect(large, grain, "A", "R")
connect(fine, grain, "B", "R")
wear = node("LinearInterpolate", -525, -200, const_a=.54, const_b=1.42)
connect(grain, wear, "Alpha")
dye = node("Multiply", -240, -200)
connect(node("VertexColor", -540, -440), dye, "A")
connect(wear, dye, "B")
output(dye, "BASE_COLOR")

# Most of the source green channel lies between .82 and .96. Keep worn
# ridges satin and the darker furrows rough without baking in the lighting.
ridge = node("LinearInterpolate", -525, 135, const_a=.455, const_b=.055)
connect(grain, ridge, "Alpha")
rough = node("Multiply", -540, 375, const_b=.4)
connect(large, rough, "A", "G")
surface = node("Add", -230, 180)
connect(ridge, surface, "A")
connect(rough, surface, "B")
output(surface, "ROUGHNESS")
output(node("Constant", -225, 400, r=.34), "SPECULAR")
edit.set_base_material_usage(mat, u.MaterialUsage.MATUSAGE_SKELETAL_MESH)
edit.recompile_material(mat)
assert lib.save_loaded_asset(mat, False), path
u.log("Built " + path)
