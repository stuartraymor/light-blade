"""Prepare the traveller's dyed cloth and hide from the existing PBR library."""
import unreal as u

edit = u.MaterialEditingLibrary
lib = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
folder = "/Game/LightBlade/Trial/Wardrobe"


def node(kind, x, y, **kwargs):
    value = edit.create_material_expression(mat, getattr(u, "MaterialExpression"+kind), x, y)
    for prop, setting in kwargs.items():
        value.set_editor_property(prop, setting)
    return value


def link(a, b, pin):
    assert edit.connect_material_expressions(a, "", b, pin)


def output(a, pin, channel=""):
    assert edit.connect_material_property(a, channel, getattr(u.MaterialProperty,"MP_"+pin))


for label, texture, repeat, depth in (
    ("Wool", "rough_linen", 1.5, .23),
    ("Hide", "fabric_leather_02", 1., .56),
):
    name = "M_Traveller" + label
    if lib.does_asset_exist(folder+"/"+name):
        mat = u.load_asset(folder+"/"+name)
        edit.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(name, folder, u.Material, u.MaterialFactoryNew())
    mat.set_editor_property("two_sided", True)
    base = "/Game/LightBlade/Tex/" + texture + "_"
    uv = node("TextureCoordinate", -1280, 0, u_tiling=repeat, v_tiling=repeat)
    def sample(suffix, y, sampler):
        path = base + suffix
        if label == "Wool" and suffix == "diff":
            # The shared rough_linen_diff asset was imported as a normal map.
            path = "/Game/LightBlade/Trial/Town/stall_red/stall_red/Textures/lb_linen_diff"
        tex = u.load_asset(path)
        assert tex, base + suffix
        result = node("TextureSample", -990, y, texture=tex, sampler_type=sampler)
        link(uv, result, "UVs")
        return result

    sampler = u.MaterialSamplerType
    diffuse = sample("diff", -400, sampler.SAMPLERTYPE_COLOR)
    # Use the hide and thread relief without replacing the garment dye.
    grain = node("Desaturation", -705, -400)
    link(diffuse, grain, "")
    scale = node("Multiply", -480, -400, const_b=1.65)
    link(grain, scale, "A")
    dye = node("Add", -275, -400, const_b=.43)
    link(scale, dye, "A")
    result = node("Multiply", -80, -300)
    link(dye, result, "A")
    link(node("VertexColor", -310, -165), result, "B")
    output(result, "BASE_COLOR")
    normal = sample("nor_gl", 80, sampler.SAMPLERTYPE_NORMAL)
    relief = node("Multiply", -380, 80)
    link(normal, relief, "A")
    link(node("Constant3Vector", -700, 215, constant=u.LinearColor(depth,depth,1.,1.)), relief, "B")
    output(relief, "NORMAL")
    arm = sample("arm", 510, sampler.SAMPLERTYPE_MASKS)
    rough = node("LinearInterpolate", -400, 550, const_a=.72 if label=="Wool" else .54, const_b=.96)
    assert edit.connect_material_expressions(arm, "G", rough, "Alpha")
    output(rough, "ROUGHNESS")
    output(arm, "AMBIENT_OCCLUSION", "R")
    output(node("Constant", -375, 800, r=.17 if label=="Wool" else .26), "SPECULAR")
    # A very low sky fill preserves the green dye in shadow. Broaden the
    # grazing response of the nap and keep a narrower sheen on worn hide.
    # Modulating by the actual dyed weave and occlusion keeps seams dark.
    wool = label == "Wool"
    edge = node("Fresnel", -1150, 1000, exponent=2.4 if wool else 3.45,
                base_reflect_fraction=0.)
    scatter = node("LinearInterpolate", -880, 980,
                   const_a=.056 if wool else .061, const_b=.25 if wool else .205)
    link(edge, scatter, "Alpha")
    cavity = node("Multiply", -640, 950)
    link(scatter, cavity, "A")
    assert edit.connect_material_expressions(arm, "R", cavity, "B")
    sky = node("Multiply", -400, 950)
    link(cavity, sky, "A")
    link(node("Constant3Vector", -690, 1180,
              constant=u.LinearColor(.53, .84, 1.28, 1.)), sky, "B")
    bounce = node("Multiply", -105, 930)
    link(result, bounce, "A")
    link(sky, bounce, "B")
    output(bounce, "EMISSIVE_COLOR")
    edit.recompile_material(mat)
    assert lib.save_loaded_asset(mat, False)
    u.log("Prepared traveller " + name)
