"""Prepare project-owned materials for housing trim. Run with -AllowCommandletRendering."""
import unreal as u

edit = u.MaterialEditingLibrary
lib = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
usage = u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES
folder = "/Game/LightBlade/Trial/Framing"
for name in ("Dawn_navy", "Dawn_gold", "Dawn_dark", "Dawn_brown", "Rowan_navy",
             "Tide_navy", "Tide_white", "iron", "castle_wall"):
    path = ("Trial/Wardrobe/" if "_" in name and name != "castle_wall" else "Materials/") + "M_" + name
    mat = u.load_asset("/Game/LightBlade/" + path)
    assert isinstance(mat, u.Material), path
    if not edit.has_material_usage(mat, usage):
        edit.set_material_usage(mat, usage)
        edit.recompile_material(mat)
        assert lib.save_loaded_asset(mat, False)


def node(kind, x, y, **kwargs):
    value = edit.create_material_expression(mat, getattr(u, "MaterialExpression"+kind), x, y)
    for prop, setting in kwargs.items():
        value.set_editor_property(prop, setting)
    return value


def link(a, b, pin):
    assert edit.connect_material_expressions(a, "", b, pin)


def output(a, pin, channel=""):
    assert edit.connect_material_property(a, channel, getattr(u.MaterialProperty,"MP_"+pin))


for key, texture, tint, repeat in (
    ("oak", "oak", (.94, .72, .51), 2.2),
    ("oak_grey", "oak", (.54, .52, .49), 2.4),
    ("brick", "brick", (.87, .71, .60), 3.),
    ("slate", "slate", (.65, .72, .79), 3.),
    ("plaster", "plaster", (.72, .65, .49), 2.),
    ("canvas_red", "linen", (.54, .069, .028), 1.)):
    name = "lb_" + key
    if lib.does_asset_exist(folder+"/"+name):
        mat = u.load_asset(folder+"/"+name)
        edit.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(name, folder, u.Material, u.MaterialFactoryNew())
    edit.set_material_usage(mat, usage)
    model = "house_a" if texture != "linen" else "stall_red"
    base = f"/Game/LightBlade/Trial/Town/{model}/{model}/Textures/lb_{texture}_"
    uv = node("TextureCoordinate", -1080, 0, u_tiling=repeat, v_tiling=repeat)
    def sample(suffix, y, sampler):
        tex = u.load_asset(base + suffix)
        assert tex, base + suffix
        result = node("TextureSample", -820, y, texture=tex, sampler_type=sampler)
        link(uv, result, "UVs")
        return result
    sampler = u.MaterialSamplerType
    color = sample("diff", -340, sampler.SAMPLERTYPE_COLOR)
    paint = node("Multiply", -330, -310)
    link(color, paint, "A")
    link(node("Constant3Vector", -580, -540, constant=u.LinearColor(*tint, 1.)), paint, "B")
    output(paint, "BASE_COLOR")
    normal = sample("nor_gl", 120, sampler.SAMPLERTYPE_NORMAL)
    output(normal, "NORMAL")
    arm_tex = u.load_asset(base + "arm")
    kind = sampler.SAMPLERTYPE_COLOR if arm_tex.get_editor_property("srgb") else sampler.SAMPLERTYPE_LINEAR_COLOR
    packed = sample("arm", 510, kind)
    output(packed, "ROUGHNESS", "G")
    output(packed, "AMBIENT_OCCLUSION", "R")
    edit.recompile_material(mat)
    assert lib.save_loaded_asset(mat, False)
    u.log("Verified framing " + name)
