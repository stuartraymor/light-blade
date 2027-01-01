"""Import the two human character rigs separately to retain their proportions."""
import sys
from pathlib import Path
import unreal as u
sys.path.insert(0, str(Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / "tools"))
from import_trial import bring
for name in ("blacksmith","swordswoman"):
    mesh = bring("People" if name=="blacksmith" else "Champion", name+"/"+name, u.SkeletalMesh)
    u.log("Resident "+mesh.get_path_name()+" "+str([str(slot.material_slot_name) for slot in mesh.get_editor_property("materials")]))
    assert mesh.get_name()==name

# Give the heroine's silver, embroidery, hair and cloth different light responses.
# Keep the original GLB materials as fallbacks and retain the supplied face artwork.
from import_trial import root, lib
edit = u.MaterialEditingLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
folder = root+"/Wardrobe"
def make(part, tint, metal, rough, weave, style="Dawn"):
    name = "M_"+style+"_"+part
    if lib.does_asset_exist(folder+"/"+name):
        mat = u.load_asset(folder+"/"+name)
        edit.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(name,folder,u.Material,u.MaterialFactoryNew())
    def node(kind,x,y,**props):
        n = edit.create_material_expression(mat,getattr(u,"MaterialExpression"+kind),x,y)
        for k,v in props.items():
            n.set_editor_property(k,v)
        return n
    def link(a,b,pin):
        assert edit.connect_material_expressions(a,"",b,pin)
    def out(a,pin):
        assert edit.connect_material_property(a,"",getattr(u.MaterialProperty,"MP_"+pin))
    def rgb(x,y,values):
        return node("Constant3Vector",x,y,constant=u.LinearColor(*values,1))
    color = rgb(-980,-370,tint)
    if part=="face":
        tex = node("TextureSample",-1200,-100,texture=u.load_asset(root+"/Champion/swordswoman/Textures/swordswoman_face"))
        blend = node("Multiply",-750,-310)
        link(color,blend,"A")
        link(tex,blend,"B")
        color = blend
    edge = node("Fresnel",-780,100,exponent=3.2,base_reflect_fraction=0.)
    shade = node("LinearInterpolate",-490,70,const_a=1.,const_b=.22 if part.startswith("hair") else .58)
    link(edge,shade,"Alpha")
    shaded = node("Multiply",-220,-210)
    link(color,shaded,"A")
    link(shade,shaded,"B")
    if part.startswith("hair"):
        coord=node("TextureCoordinate",-1950,1000)
        band=node("ComponentMask",-1740,1000,r=False,g=True,b=False,a=False)
        link(coord,band,"")
        frequency=node("Multiply",-1500,1000,const_b=4.7)
        link(band,frequency,"A")
        sheen=node("Sine",-1220,1000)
        link(frequency,sheen,"")
        crest=node("Max",-925,1000,const_b=0.)
        link(sheen,crest,"A")
        highlight=node("Power",-690,1000,const_exponent=5.)
        link(crest,highlight,"Base")
        intensity=node("Multiply",-470,1000,const_b=.28)
        link(highlight,intensity,"A")
        weight=node("Add",-250,1000,const_b=.87)
        link(intensity,weight,"A")
        lit=node("Multiply",-80,840)
        link(shaded,lit,"A")
        link(weight,lit,"B")
        shaded=lit
    out(shaded,"BASE_COLOR")
    out(node("Constant",-260,180,r=metal),"METALLIC")
    if not weave:
        out(node("Constant",-260,315,r=rough),"ROUGHNESS")
    if part in ("skin","face","hair","hair2"):
        bounce = node("Multiply",-270,-520,const_b=.073 if part=="face" else .029)
        link(shaded,bounce,"A")
        out(bounce,"EMISSIVE_COLOR")
    if weave:
        uv = node("TextureCoordinate",-1230,650,u_tiling=6.,v_tiling=6.)
        tex = node("TextureSample",-985,535,texture=u.load_asset("/Game/LightBlade/Tex/"+weave+"_nor_gl"),sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        link(uv,tex,"UVs")
        strength = node("Multiply",-560,600)
        link(tex,strength,"A")
        link(rgb(-970,900,(.24,.24,1.)),strength,"B")
        out(strength,"NORMAL")
        # Preserve each costume's dye while varying worn and recessed areas in reflected light.
        arm = node("TextureSample",-1000,1460,texture=u.load_asset("/Game/LightBlade/Tex/"+weave+"_arm"),
                   sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
        link(uv,arm,"UVs")
        occlusion=node("LinearInterpolate",-590,1650,const_a=.48,const_b=1.)
        assert edit.connect_material_expressions(arm,"R",occlusion,"Alpha")
        out(occlusion,"AMBIENT_OCCLUSION")
        polish=node("LinearInterpolate",-590,1360,const_a=max(.2,rough-.16),const_b=min(.96,rough+.15))
        assert edit.connect_material_expressions(arm,"G",polish,"Alpha")
        out(polish,"ROUGHNESS")
        if metal<.2:
            out(node("Constant",-250,465,r=.22),"SPECULAR")
    mat.set_editor_property("two_sided",True)
    edit.set_material_usage(mat,u.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    edit.recompile_material(mat)
    assert lib.save_loaded_asset(mat,False)

for style in ("dawn","tide","rowan"):
    cast = bring("Cast/"+style, "../../Saved/Cast/"+style,u.SkeletalMesh)
    u.log("Character rig "+cast.get_path_name())

make("white",(.60,.575,.52),0.,.78,"rough_linen")
make("navy",(.055,.046,.113),.03,.72,"rough_linen")
make("dark",(.024,.028,.048),.05,.65,"brown_leather")
make("brown",(.157,.065,.031),0.,.72,"brown_leather")
make("tan",(.245,.12,.059),0.,.74,"brown_leather")
make("gold",(.83,.49,.12),.74,.32,None)
make("steel",(.48,.55,.64),.72,.42,"metal_plate_02")
make("steel2",(.28,.34,.42),.74,.46,"metal_plate_02")
make("hair",(.54,.56,.69),.06,.54,None)
make("hair2",(.39,.405,.55),.07,.48,None)
make("face",(.92,.88,.85),0.,.75,None)
make("skin",(.88,.59,.44),0.,.7,None)

for style,colors in {
    "Tide":[(.024,.054,.17),(.011,.021,.08),(.028,.057,.20),(.025,.021,.082),(.11,.15,.28)],
    "Rowan":[(.205,.082,.036),(.080,.028,.016),(.20,.077,.028),(.075,.036,.023),(.34,.16,.066)]
}.items():
    for part,color in zip(("hair","hair2","navy","white","steel"),colors):
        make(part,color,.04,.56 if part.startswith("hair") else .77,None if part.startswith("hair") else "rough_linen",style)
for key,tint in (("Lantern",(5.4,2.04,.39)),("Window",(.54,.201,.052)),("Star",(.21,1.3,4.7)),("Ember",(3.1,.37,.045))):
    name="M_"+key
    if lib.does_asset_exist(folder+"/"+name):
        continue
    mat=tools.create_asset(name,folder,u.Material,u.MaterialFactoryNew())
    glow=edit.create_material_expression(mat,u.MaterialExpressionConstant3Vector,-400,0)
    glow.set_editor_property("constant",u.LinearColor(*tint,1))
    assert edit.connect_material_property(glow,"",u.MaterialProperty.MP_EMISSIVE_COLOR)
    mat.set_editor_property("two_sided",True)
    edit.recompile_material(mat)
    assert lib.save_loaded_asset(mat,False)
