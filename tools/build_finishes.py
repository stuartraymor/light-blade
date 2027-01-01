import unreal as u
folder="/Game/LightBlade/Trial/Wardrobe"
edit=u.MaterialEditingLibrary
lib=u.EditorAssetLibrary
def surface(name):
    if lib.does_asset_exist(folder+"/"+name):
        mat=u.load_asset(folder+"/"+name)
        edit.delete_all_material_expressions(mat)
        return mat
    return u.AssetToolsHelpers.get_asset_tools().create_asset(name,folder,u.Material,u.MaterialFactoryNew())
def node(kind,x,y,**props):
    n=edit.create_material_expression(m,getattr(u,"MaterialExpression"+kind),x,y)
    for k,v in props.items():n.set_editor_property(k,v)
    return n
def out(a,pin,source=""):
    assert edit.connect_material_property(a,source,getattr(u.MaterialProperty,"MP_"+pin))
def finish():
    edit.recompile_material(m)
    assert lib.save_loaded_asset(m,False)
m=surface("M_Blight")
m.set_editor_property("two_sided",True)
out(node("Constant3Vector",-420,0,constant=u.LinearColor(2.8,.055,4.2,1)),"EMISSIVE_COLOR")
finish()
m=surface("M_Cart")
m.set_editor_property("blend_mode",u.BlendMode.BLEND_MASKED)
m.set_editor_property("opacity_mask_clip_value",.34)
sample=node("TextureSample",-1120,0,texture=u.load_asset("/Game/LightBlade/Tex/rocky_trail_diff"))
tint=node("Constant3Vector",-1000,400,constant=u.LinearColor(.87,.82,.69,1))
mix=node("Multiply",-570,0)
assert edit.connect_material_expressions(sample,"",mix,"A")
assert edit.connect_material_expressions(tint,"",mix,"B")
# Vertex red marks damp ruts, green the grass verge, blue loose gravel.
wear=node("VertexColor",-1610,-480)
def wire(a,b,pin,output=""):
    assert edit.connect_material_expressions(a,output,b,pin)
def mix_by(x,y,a,b,channel):
    blend=node("LinearInterpolate",x,y)
    wire(a,blend,"A")
    wire(b,blend,"B")
    wire(wear,blend,"Alpha",channel)
    return blend
def tone(y,r,g,b):
    return node("Constant3Vector",-1200,y,constant=u.LinearColor(r,g,b,1))
wet=mix_by(-860,780,tone(700,.88,.88,.84),tone(880,.44,.42,.39),"R")
verge=mix_by(-590,850,wet,tone(1060,.57,.68,.39),"G")
hue=mix_by(-350,770,verge,tone(1240,1.14,1.17,1.21),"B")
earth=node("Multiply",-130,30)
wire(mix,earth,"A")
wire(hue,earth,"B")
out(earth,"BASE_COLOR")
out(node("TextureSample",-600,430,texture=u.load_asset("/Game/LightBlade/Tex/rocky_trail_nor_gl"),sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL),"NORMAL")

speck=node("Multiply",-800,-520,const_b=.65)
assert edit.connect_material_expressions(sample,"R",speck,"A")
mud=node("Add",-580,-500,const_b=.79)
assert edit.connect_material_expressions(speck,"",mud,"A")
fray=node("Multiply",-300,-350)
assert edit.connect_material_expressions(wear,"A",fray,"A")
assert edit.connect_material_expressions(mud,"",fray,"B")
out(fray,"OPACITY_MASK")
arm=node("TextureSample",-1310,1500,texture=u.load_asset("/Game/LightBlade/Tex/rocky_trail_arm"),sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
out(arm,"AMBIENT_OCCLUSION","R")
rough=node("LinearInterpolate",-940,1550,const_a=.60,const_b=.96)
wire(arm,rough,"Alpha","G")
damp=mix_by(-490,1420,rough,node("Constant",-880,1760,r=.39),"R")
out(damp,"ROUGHNESS")
out(node("Constant",-260,305,r=.27),"SPECULAR")
finish()
m=surface("M_Tonic")
out(node("Constant3Vector",-400,0,constant=u.LinearColor(.014,.133,.173,1)),"BASE_COLOR")
out(node("Constant3Vector",-400,170,constant=u.LinearColor(.018,.39,.68,1)),"EMISSIVE_COLOR")
out(node("Constant",-400,300,r=.14),"ROUGHNESS")
finish()
