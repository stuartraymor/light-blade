"""Generate a knight-only blackened steel material from the local metal_plate_02 textures."""
import unreal as u

lib = u.EditorAssetLibrary
edit = u.MaterialEditingLibrary
folder = "/Game/LightBlade/Trial/Wardrobe"
name = "M_BlackenedSteel"
if lib.does_asset_exist(folder+"/"+name):
    mat = u.load_asset(folder+"/"+name)
    edit.delete_all_material_expressions(mat)
else:
    mat = u.AssetToolsHelpers.get_asset_tools().create_asset(name,folder,u.Material,u.MaterialFactoryNew())


def node(kind,x,y,**properties):
    result = edit.create_material_expression(mat,getattr(u,"MaterialExpression"+kind),x,y)
    for key,value in properties.items():
        result.set_editor_property(key,value)
    return result


def sample(suffix,kind,y):
    tex = u.load_asset("/Game/LightBlade/Tex/metal_plate_02_"+suffix)
    assert tex, suffix
    return node("TextureSample",-1050,y,texture=tex,
                sampler_type=getattr(u.MaterialSamplerType,"SAMPLERTYPE_"+kind))


def output(source,prop,channel=""):
    assert edit.connect_material_property(source,channel,getattr(u.MaterialProperty,"MP_"+prop))


# The supplied scan is already dark. Preserve its scratches and cool the highlights slightly.
diffuse = sample("diff","COLOR",-440)
tint = node("Constant3Vector",-990,-660,constant=u.LinearColor(.92,1.07,1.22,1.))
color = node("Multiply",-570,-440)
assert edit.connect_material_expressions(diffuse,"",color,"A")
assert edit.connect_material_expressions(tint,"",color,"B")
output(color,"BASE_COLOR")
arm = sample("arm","MASKS",30)
for y,prop,channel,lo,hi in ((-140,"METALLIC","B",.12,.84),(90,"ROUGHNESS","G",.23,.62)):
    ramp = node("LinearInterpolate",-560,y,const_a=lo,const_b=hi)
    assert edit.connect_material_expressions(arm,channel,ramp,"Alpha")
    output(ramp,prop)
output(arm,"AMBIENT_OCCLUSION","R")
output(sample("nor_gl","NORMAL",485),"NORMAL")
mat.set_editor_property("two_sided",True)
edit.recompile_material(mat)
assert lib.save_loaded_asset(mat,False)
u.log("Blackened steel saved")
