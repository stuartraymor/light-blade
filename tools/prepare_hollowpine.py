"""Build the road material for Hollowpine only, via Unreal's Python commandlet.

LayCartway supplies dampness, verge, loose gravel and coverage in vertex RGBA.
UV0 is the existing warped trail projection. No changes to M_Cart or M_Wilds.
"""
import unreal as u


FOLDER = "/Game/LightBlade/Trial/Wardrobe"
NAME = "M_HollowCart"
PATH = FOLDER + "/" + NAME
edit = u.MaterialEditingLibrary
lib = u.EditorAssetLibrary


def build():
    # Resolve every dependency before replacing an existing graph.
    textures = {}
    for key in ("rocky_trail_diff", "rocky_trail_arm", "rocky_trail_nor_gl",
                "mud_forest_diff", "forrest_ground_01_diff", "forrest_ground_01_nor_gl"):
        textures[key] = u.load_asset("/Game/LightBlade/Tex/" + key)
        if not textures[key]:
            raise RuntimeError("Missing Hollowpine road texture " + key)

    if lib.does_asset_exist(PATH):
        mat = u.load_asset(PATH)
        if not isinstance(mat, u.Material):
            raise RuntimeError("Expected a Material at " + PATH)
        edit.delete_all_material_expressions(mat)
    else:
        tools = u.AssetToolsHelpers.get_asset_tools()
        mat = tools.create_asset(NAME, FOLDER, u.Material, u.MaterialFactoryNew())
        if not mat:
            raise RuntimeError("Cannot create " + PATH)
    mat.set_editor_property("blend_mode", u.BlendMode.BLEND_MASKED)
    mat.set_editor_property("opacity_mask_clip_value", .34)

    def node(kind, x, y, **properties):
        expr = edit.create_material_expression(mat, getattr(u, "MaterialExpression" + kind), x, y)
        for key, value in properties.items():
            expr.set_editor_property(key, value)
        return expr

    def wire(source, target, pin):
        expr, channel = source if isinstance(source, tuple) else (source, "")
        if not edit.connect_material_expressions(expr, channel, target, pin):
            raise RuntimeError(f"Cannot connect {expr}.{channel} to {target}.{pin}")

    def output(source, pin):
        if not edit.connect_material_property(source, "", getattr(u.MaterialProperty, "MP_" + pin)):
            raise RuntimeError("Cannot connect " + pin)

    def texture(name, x, y, coords=None):
        props = {"texture": textures[name]}
        if name.endswith("_nor_gl"):
            props["sampler_type"] = u.MaterialSamplerType.SAMPLERTYPE_NORMAL
        elif name.endswith("_arm"):
            props["sampler_type"] = u.MaterialSamplerType.SAMPLERTYPE_MASKS
        if coords is not None:
            props["sampler_source"] = u.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS
        tex = node("TextureSample", x, y, **props)
        if coords is not None:
            wire(coords, tex, "UVs")
        return tex

    def rgb(x, y, r, g, b):
        return node("Constant3Vector", x, y, constant=u.LinearColor(r, g, b, 1.))

    def product(x, y, a, b):
        result = node("Multiply", x, y)
        wire(a, result, "A")
        if isinstance(b, float):
            result.set_editor_property("const_b", b)
        else:
            wire(b, result, "B")
        return result

    def blend(x, y, a, b, weight):
        result = node("LinearInterpolate", x, y)
        for pin, value in (("A", a), ("B", b)):
            if isinstance(value, float):
                result.set_editor_property("const_" + pin.lower(), value)
            else:
                wire(value, result, pin)
        wire(weight, result, "Alpha")
        return result

    # Keep the original opacity expression isolated. DBFrontier rejects
    # triangles below 60/255 based on this exact upper bound and clip value.
    wear = node("VertexColor", -3020, -300)
    rock = texture("rocky_trail_diff", -2580, -740)
    grain = product(-2100, -760, (rock, "R"), .65)
    gain = node("Add", -1830, -760, const_b=.79)
    wire(grain, gain, "A")
    output(product(-560, -760, (wear, "A"), gain), "OPACITY_MASK")

    # Gravel fans have G and B both set. They must remain stone even in
    # the outer verge, where the surrounding mesh is entirely pine litter.
    soil = node("OneMinus", -2740, -230)
    wire((wear, "B"), soil, "")
    wet = product(-2440, -270, soil, (wear, "R"))
    bank = product(-2440, -100, soil, (wear, "G"))

    # Match M_Wilds' world-space scale, orientation and forest-floor tint.
    # The mud uses the same stable projection beneath the UV0 gravel.
    pos = node("WorldPosition", -3460, 620)
    xy = node("ComponentMask", -3170, 620, r=True, g=True, b=False, a=False)
    wire(pos, xy, "")
    uv = node("Divide", -2900, 620, const_b=410.)
    wire(xy, uv, "A")
    litter = texture("forrest_ground_01_diff", -2400, 780, uv)
    forest = product(-1750, 800, litter, rgb(-2220, 1160, .68, .76, .57))
    mud = texture("mud_forest_diff", -2340, 340, uv)

    # Damp soil collects in broken depressions. Keep the stone highlights
    # and use the imported gravel normal throughout the dry centre.
    tint = blend(-1840, -230, rgb(-2140, -440, .88, .88, .84),
                 rgb(-2140, -160, .55, .53, .48), wet)
    hue = blend(-1540, -190, tint, rgb(-1800, 35, 1.14, 1.17, 1.21), (wear, "B"))
    gravel = product(-1410, -510, rock, rgb(-1780, -540, .87, .82, .69))
    earth = product(-1130, -260, gravel, hue)
    track = blend(-830, -30, earth, mud, product(-1440, 280, wet, .26))
    output(blend(-480, 110, track, forest, bank), "BASE_COLOR")

    relief = texture("rocky_trail_nor_gl", -2200, 1460)
    leaves = texture("forrest_ground_01_nor_gl", -2160, 1890, uv)
    pool = product(-1680, 1350, wet, wet)
    softened = blend(-1200, 1650, relief, rgb(-1680, 1650, 0., 0., 1.),
                     product(-1420, 1350, pool, .58))
    normal = node("Normalize", -440, 1570)
    wire(blend(-820, 1570, softened, leaves, bank), normal, "")
    output(normal, "NORMAL")

    arm = texture("rocky_trail_arm", -2110, 2370)
    dry = blend(-1660, 2280, .60, .96, (arm, "G"))
    ruts = blend(-1240, 2280, dry, .28, wet)
    output(blend(-490, 2230, ruts, .93, bank), "ROUGHNESS")
    output(blend(-490, 2460, .27, .13, bank), "SPECULAR")
    output(blend(-490, 2700, (arm, "R"), 1., bank), "AMBIENT_OCCLUSION")

    edit.recompile_material(mat)
    if not lib.save_loaded_asset(mat, False):
        raise RuntimeError("Cannot save " + PATH)
    u.log("Hollowpine road material saved: " + PATH)


build()
