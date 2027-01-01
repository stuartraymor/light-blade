"""Rebuild M_cobblestone in place: browner stone, dark damp joints, worn patches and rain.

Compare with Hearthhaven Training Square in Reference Art. The scan used to be laid
bare, far paler than the picture and the same all over the square. No new textures.
Every mesh that uses the material picks it up; nothing else is touched.
"""
import unreal as u

lib, edit = u.EditorAssetLibrary, u.MaterialEditingLibrary
PATH = "/Game/LightBlade/Materials/M_cobblestone"
SCAN = "/Game/LightBlade/Tex/cobblestone_floor_08"
WEATHER = "/Game/LightBlade/World/MPC_Weather"
WEAR = "/Game/LightBlade/Tex/rocky_trail_diff"
Kind = u.MaterialSamplerType

for needed in (PATH, SCAN + "_diff", SCAN + "_arm", SCAN + "_nor_gl", WEAR):
    if not lib.does_asset_exist(needed):
        raise RuntimeError("missing " + needed)
mat = u.load_asset(PATH)
edit.delete_all_material_expressions(mat)


def node(kind, x, y, **props):
    n = edit.create_material_expression(mat, getattr(u, "MaterialExpression" + kind), x, y)
    for key, value in props.items():
        n.set_editor_property(key, value)
    return n


def link(a, b, pin, out=""):
    if not edit.connect_material_expressions(a, out, b, pin):
        raise RuntimeError(f"cannot connect {pin}")


def out(a, pin, channel=""):
    if not edit.connect_material_property(a, channel, getattr(u.MaterialProperty, "MP_" + pin)):
        raise RuntimeError(f"cannot connect {pin}")


def code(text, given, width, x, y):
    slots = []
    for name in given:
        slot = u.CustomInput()
        slot.set_editor_property("input_name", name)
        slots.append(slot)
    kind = {1: u.CustomMaterialOutputType.CMOT_FLOAT1, 3: u.CustomMaterialOutputType.CMOT_FLOAT3}[width]
    n = node("Custom", x, y, inputs=slots, code=text, output_type=kind)
    for name, (source, channel) in given.items():
        link(source, n, name, channel)
    return n


def scan(suffix, y, kind):
    return node("TextureSample", -1100, y, texture=u.load_asset(SCAN + suffix), sampler_type=kind)


stone = scan("_diff", 0, Kind.SAMPLERTYPE_COLOR)
arm = scan("_arm", 300, Kind.SAMPLERTYPE_MASKS)
relief = scan("_nor_gl", 600, Kind.SAMPLERTYPE_NORMAL)
flat = node("ComponentMask", -1900, 900, r=True, g=True, b=False, a=False)
link(node("WorldPosition", -2150, 900), flat, "")


def patch(size, y):
    place = node("Divide", -1650, y, const_b=size)
    link(flat, place, "A")
    picture = node("TextureSample", -1400, y, texture=u.load_asset(WEAR), sampler_type=Kind.SAMPLERTYPE_COLOR)
    link(place, picture, "UVs")
    return picture


wide, near = patch(2330., 900), patch(610., 1200)
if lib.does_asset_exist(WEATHER):
    rain = node("CollectionParameter", -1400, 1500, collection=u.load_asset(WEATHER), parameter_name="Wetness")
else:
    rain = node("Constant", -1400, 1500, r=0.)
# How trodden and dirty the spot is, from 0 to 1.
grime = code("return saturate((Wide * .6 + Near * .4 - .14) * 2.6);", {"Wide": (wide, "R"), "Near": (near, "R")}, 1, -900, 1000)
out(code("float Joint = 1. - smoothstep(.60, .76, Cavity);"
         "float3 C = Stone * lerp(float3(.72, .67, .63), float3(.50, .445, .385), Grime);"
         "C = lerp(C, float3(.060, .046, .032), Joint * .72);"
         "return C * lerp(1., .55, Wet);",
         {"Stone": (stone, "RGB"), "Cavity": (arm, "R"), "Grime": (grime, ""), "Wet": (rain, "")}, 3, -600, 0), "BASE_COLOR")
# Trodden crowns are smoother than the joints, so a low sun runs along them.
out(code("float R = Rough * lerp(1., .80, smoothstep(.72, .81, Cavity) * Grime);"
         "return clamp(lerp(R, .22 + .25 * Rough, Wet), .12, 1.);",
         {"Rough": (arm, "G"), "Cavity": (arm, "R"), "Grime": (grime, ""), "Wet": (rain, "")}, 1, -600, 300), "ROUGHNESS")
out(code("return normalize(float3(N.xy * 1.35, N.z));", {"N": (relief, "RGB")}, 3, -600, 600), "NORMAL")
out(arm, "AMBIENT_OCCLUSION", "R")
edit.recompile_material(mat)
if not lib.save_loaded_asset(mat, False):
    raise RuntimeError("cannot save M_cobblestone")
u.log("Paving saved M_cobblestone")
