"""Build two new, game-owned surfaces with UnrealEditor-Cmd -run=pythonscript.

Only new packages under World/Finishes are saved. Leave Handoff-05 materials,
meshes, texture settings and earlier generations untouched.
"""
import unreal as ue


edit = ue.MaterialEditingLibrary
library = ue.EditorAssetLibrary
tools = ue.AssetToolsHelpers.get_asset_tools()
destination = "/Game/LightBlade/World/Finishes"
source = "/Game/LightBlade/ArtExpansion"
textures = (source + "/Creatures/Beasts/SK_OssuaryHoundBeastVI/"
            "SK_OssuaryHoundBeastVI/Textures/T_OssuaryHoundBeastVI_")
detail = source + "/Textures/CreatureDetail/T_"


def build(role):
    bone = role == "Bone"
    name = "M_Ossuary" + role + "VI"
    if library.does_asset_exist(destination + "/" + name):
        ue.log("OssuaryFinish already present " + name)
        return
    material = tools.create_asset(name, destination, ue.Material, ue.MaterialFactoryNew())
    assert material
    material.set_editor_property("two_sided", True)

    def node(kind, x, y, **props):
        value = edit.create_material_expression(material, getattr(ue, "MaterialExpression" + kind), x, y)
        for key, prop in props.items():
            value.set_editor_property(key, prop)
        return value

    def link(a, b, pin, channel=""):
        assert edit.connect_material_expressions(a, channel, b, pin), (channel, pin)

    def out(value, pin, channel=""):
        assert edit.connect_material_property(value, channel, getattr(ue.MaterialProperty, "MP_" + pin))

    def op(kind, x, y, a, b, channel=""):
        value = node(kind, x, y)
        link(a, value, "A", channel)
        if isinstance(b, float):
            value.set_editor_property("const_b", b)
        else:
            link(b, value, "B")
        return value

    def tint(x, y, r, g, b):
        return node("Constant3Vector", x, y, constant=ue.LinearColor(r, g, b, 1.))

    def sample(path, sampler, x, y, uv=None):
        texture = ue.load_asset(path)
        assert texture, path
        value = node("TextureSample", x, y, texture=texture,
                     sampler_type=getattr(ue.MaterialSamplerType, "SAMPLERTYPE_" + sampler))
        if uv:
            link(uv, value, "UVs")
        return value

    # Most of the cranium and jaw are in the hide section, not in bone.
    # Source linear green medians are .046 (chest), .129 (skull) and .162
    # (jaw). Let the dark sockets, gums and undersides keep their pigment.
    vertex = node("VertexColor", -2750, -820)
    if bone:
        grade = tint(-1710, -740, 1.45, 1.74, 2.34)
    else:
        low = op("Subtract", -2450, -700, vertex, .061, "G")
        strength = op("Multiply", -2240, -700, low, 11.)
        ivory = node("Saturate", -2030, -700)
        link(strength, ivory, "")
        grade = node("LinearInterpolate", -1720, -720)
        link(tint(-2060, -1140, 1.07, 1.13, 1.22), grade, "A")
        link(tint(-2060, -930, 1.86, 2.22, 2.99), grade, "B")
        link(ivory, grade, "Alpha")
    paint = op("Multiply", -1490, -800, vertex, grade)
    pigment = sample(textures + "Hide", "COLOR", -2340, -335)
    grain = op("Multiply", -1980, -335, pigment, .78, "RGB")
    pigment_level = op("Add", -1740, -335, grain, .43)
    color = op("Multiply", -1250, -640, paint, pigment_level)

    repeat = 3.15 if bone else 3.7
    uv = node("TextureCoordinate", -2820, 240, u_tiling=repeat, v_tiling=repeat)
    masks = sample(detail + role + "_CRD", "MASKS", -2410, 180, uv)
    pits = op("Add", -1790, 20, op("Multiply", -2040, 20, masks, .69, "R"), .31)
    wear = op("Add", -1790, 225, op("Multiply", -2040, 225, masks, .91, "B"), .52)
    relief = op("Multiply", -1440, 0, pits, wear)
    base = op("Multiply", -940, -305, color, relief)
    out(base, "BASE_COLOR")
    out(masks, "AMBIENT_OCCLUSION", "R")
    out(op("Multiply", -875, 125, masks, .49 if bone else .45, "R"), "SPECULAR")
    rough = node("LinearInterpolate", -870, 340, const_a=.34 if bone else .29,
                 const_b=.79 if bone else .84)
    link(masks, rough, "Alpha", "G")
    out(rough, "ROUGHNESS")

    # Preserve both scales of authored normal detail. Keep the fine pits
    # weaker than the baked skull planes for a stable silhouette in motion.
    bumps = sample(detail + role + "_N", "NORMAL", -2410, 855, uv)
    form = sample(textures + "Normal", "NORMAL", -1920, 1270)
    delta = op("Subtract", -1930, 930, bumps, tint(-2300, 1180, 0., 0., 1.), "RGB")
    fine = op("Multiply", -1640, 930, delta, .56 if bone else .46)
    combined = op("Add", -1320, 1150, form, fine, "RGB")
    normal = node("Normalize", -1030, 1150)
    link(combined, normal, "")
    out(normal, "NORMAL")

    # Cool sky bounce, weighted by the upward normal and the cavities.
    # Use the existing surface pass instead of a light attached to the head.
    edge = node("Fresnel", -1770, 1790, exponent=3.8, base_reflect_fraction=0.)
    wrap = node("LinearInterpolate", -1500, 1790, const_a=.094, const_b=.36)
    link(edge, wrap, "Alpha")
    sky = op("DotProduct", -1760, 2080, node("PixelNormalWS", -2040, 2030),
             tint(-2040, 2220, 0., 0., 1.))
    up = op("Add", -1250, 2070, op("Multiply", -1490, 2070, sky, .41), .59)
    ambient = op("Multiply", -995, 1850, wrap, up)
    bounce = op("Multiply", -760, 1850, masks, ambient, "R")
    cool = op("Multiply", -530, 1710, tint(-800, 1510, .65, .86, 1.17), bounce)
    out(op("Multiply", -260, 920, base, cool), "EMISSIVE_COLOR")
    edit.set_material_usage(material, ue.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    edit.recompile_material(material)
    assert library.save_loaded_asset(material, False)
    ue.log("OssuaryFinish built " + material.get_path_name())


for section in ("Hide", "Bone"):
    build(section)
