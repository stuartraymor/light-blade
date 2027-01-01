"""Build the wolf undercoat from the FieldFur strand atlas after prepare_pelt.py."""
import unreal as u

edit = u.MaterialEditingLibrary
lib = u.EditorAssetLibrary
folder = "/Game/LightBlade/Trial"
name = "M_WolfUndercoat"
path = folder + "/" + name
mask = u.load_asset("/Game/LightBlade/World/T_CoatDensity")
assert mask and not mask.get_editor_property("srgb"), "Expected the linear coat density mask"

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


# Project in centimetres on the rest mesh. Strand direction runs back
# along Y on the shoulders and down Z on the legs. No camera-space noise.
position = node("PreSkinnedPosition", -2250, 40)


def projected_mask(axis_u, axis_v, repeat_cm, y):
    uv = node("AppendVector", -1450, y)
    for axis, pin, offset in ((axis_u, "A", -125), (axis_v, "B", 125)):
        scale = 1. / repeat_cm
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


# The red channel carries wisps running along V. Two skew projections
# keep the mane and the flanks textured even where one axis foreshortens.
large = projected_mask((.67, .08, .73), (.08, .87, -.44), 40., -410)
fine = projected_mask((.81, .32, -.46), (-.12, .75, .65), 23., 310)
grain = node("LinearInterpolate", -730, -120, const_alpha=.31)
connect(large, grain, "A", "R")
connect(fine, grain, "B", "R")
locks = node("LinearInterpolate", -530, -200, const_a=.06, const_b=1.7)
connect(grain, locks, "Alpha")
tint = node("Multiply", -430, -480)
connect(node("VertexColor", -740, -590), tint, "A")
connect(node("Constant3Vector", -740, -750, constant=u.LinearColor(.72, .85, .97, 1.)), tint, "B")
coat = node("Multiply", -180, -220)
connect(tint, coat, "A")
connect(locks, coat, "B")
output(coat, "BASE_COLOR")
rough = node("LinearInterpolate", -450, 210, const_a=.63, const_b=.94)
connect(large, rough, "Alpha", "B")
output(rough, "ROUGHNESS")
output(node("Constant", -225, 400, r=.19), "SPECULAR")
edit.set_base_material_usage(mat, u.MaterialUsage.MATUSAGE_SKELETAL_MESH)
edit.recompile_material(mat)
assert lib.save_loaded_asset(mat, False), path
u.log("Built " + path)
