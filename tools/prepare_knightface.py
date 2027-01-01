"""Build weathered knight skin using the existing body UVs and rest-space anatomy."""
import unreal as u

edit = u.MaterialEditingLibrary
lib = u.EditorAssetLibrary
folder = "/Game/LightBlade/Trial/Wardrobe"
name = "M_KnightFace"
path = folder + "/" + name
if lib.does_asset_exist(path):
    mat = u.load_asset(path)
    edit.delete_all_material_expressions(mat)
else:
    mat = u.AssetToolsHelpers.get_asset_tools().create_asset(
        name, folder, u.Material, u.MaterialFactoryNew())


def node(kind, x, y, **settings):
    n = edit.create_material_expression(mat, getattr(u, "MaterialExpression" + kind), x, y)
    for key, value in settings.items():
        n.set_editor_property(key, value)
    return n


def connect(src, dst, pin="", channel=""):
    assert edit.connect_material_expressions(src, channel, dst, pin), pin


def output(src, prop):
    assert edit.connect_material_property(src, "", getattr(u.MaterialProperty, "MP_" + prop))


# Centimetres in the duellist's bind pose. Interpolate before applying the
# contours so that socket shadows follow the face through every head turn.
pos = node("VertexInterpolator", -930, -280)
connect(node("PreSkinnedPosition", -1220, -280), pos, "VS")
diff = node("TextureSample", -900, -60, texture=u.load_asset("/Game/LightBlade/Tex/skin_diff"))
normal = node("TextureSample", -900, 280, texture=u.load_asset("/Game/LightBlade/Tex/skin_nor_gl"),
              sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
pins = []
for key in ("RestCm", "Pigment", "Grain"):
    pin = u.CustomInput()
    pin.set_editor_property("input_name", key)
    pins.append(pin)
shade = node("Custom", -400, -140, description="Weathered complexion", inputs=pins,
             output_type=u.CustomMaterialOutputType.CMOT_FLOAT3, code="""
float x = abs(RestCm.x);
float z = RestCm.z;
float2 eye = float2((x-3.0)*.39, (z-165.9)*.64);
float socket = exp2(-dot(eye,eye));
float beard = 1-smoothstep(156.6,159.2,z-.55*x+.32*Grain.x);
float hood = smoothstep(165.5,170.6,z);
float fold = (x-1.55+.42*(z-162))*4;
float cheek = exp2(-fold*fold-.35*(z-160.7)*(z-160.7));
float3 cold = Pigment*float3(.52,.65,.72);
cold *= (1-.63*socket)*(1-.48*hood)*(1-.32*cheek);
cold *= lerp(float3(1,1,1), float3(.46,.56,.63), beard);
cold *= clamp(1+Grain.x*(.19+.36*beard),.62,1.3);
return lerp(Pigment*.58,cold,smoothstep(145,153,z));
""")
connect(pos, shade, "RestCm")
connect(diff, shade, "Pigment", "RGB")
connect(normal, shade, "Grain", "RGB")
output(shade, "BASE_COLOR")
output(normal, "NORMAL")
output(node("Constant", -300, 280, r=.58), "ROUGHNESS")
output(node("Constant", -300, 400, r=.27), "SPECULAR")
edit.set_base_material_usage(mat, u.MaterialUsage.MATUSAGE_SKELETAL_MESH)
edit.recompile_material(mat)
assert lib.save_loaded_asset(mat, False), path
u.log("Built " + path)
