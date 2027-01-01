"""Build a standalone playable level. The source benchmark remains unchanged."""
import sys
from pathlib import Path
import unreal as u
sys.path.insert(0, str(Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / "tools"))
from import_trial import root, lib, bring, source
import os

world_dir = "/Game/LightBlade/World"
level = world_dir + "/Frontier"
edit = u.MaterialEditingLibrary
tools = u.AssetToolsHelpers.get_asset_tools()

def material(name):
    path = world_dir + "/" + name
    if lib.does_asset_exist(path):
        m = u.load_asset(path)
        edit.delete_all_material_expressions(m)
        return m
    return tools.create_asset(name,world_dir,u.Material,u.MaterialFactoryNew())

def node(kind,x,y,**props):
    n = edit.create_material_expression(mat,getattr(u,"MaterialExpression"+kind),x,y)
    for k,v in props.items():
        n.set_editor_property(k,v)
    return n

def link(a,b,pin,out=""):
    if not edit.connect_material_expressions(a,out,b,pin):
        raise RuntimeError(str(b)+" "+pin)

def output(value,pin):
    assert edit.connect_material_property(value,"",getattr(u.MaterialProperty,"MP_"+pin))

def rgb(x,y,r,g,b):
    return node("Constant3Vector",x,y,constant=u.LinearColor(r,g,b,1))

def finish():
    edit.recompile_material(mat)
    assert lib.save_loaded_asset(mat,False)

wilds_only = os.environ.get("LIGHTBLADE_WILDS_ONLY") == "1"
if not wilds_only:
    mat = material("M_Current")
    mat.set_editor_property("two_sided",True)
    f = node("Fresnel",-550,100,exponent=3.2)
    blend = node("LinearInterpolate",-270,0)
    link(rgb(-550,-320,.008,.116,.136),blend,"A")
    link(rgb(-550,-120,.126,.376,.48),blend,"B")
    link(f,blend,"Alpha")
    output(blend,"BASE_COLOR")
    output(node("Constant",-220,220,r=.21),"ROUGHNESS")
    pan = node("Panner",-980,510,speed_x=.018,speed_y=.046)
    ripples = node("TextureSample",-740,480,texture=u.load_asset("/Game/LightBlade/Tex/rocky_trail_nor_gl"),
                   sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    link(pan,ripples,"UVs")
    strength = node("Multiply",-360,480)
    link(ripples,strength,"A")
    link(rgb(-730,800,.24,.24,1),strength,"B")
    output(strength,"NORMAL")
    finish()

mat = material("M_Wilds")
pos = node("WorldPosition",-3700,0)
xy = node("ComponentMask",-3490,0,r=True,g=True,b=False,a=False)
link(pos,xy,"")
tile = node("Divide",-3250,0,const_b=410.)
link(xy,tile,"A")
norm = node("Divide",-3250,400,const_b=806600.)
link(xy,norm,"A")
uv = node("Add",-3000,400,const_b=.5)
link(norm,uv,"A")
shared = u.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS
def detail(name,y):
    sample = node("TextureSample",-2920,y,texture=u.load_asset("/Game/LightBlade/Tex/"+name+"_nor_gl"),
                  sampler_source=shared,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    link(tile,sample,"UVs")
    return sample

def diffuse(name,tint,y):
    color = rgb(-2500,y,*tint)
    if not name:
        return color
    tex = node("TextureSample",-2810,y,sampler_source=shared,texture=u.load_asset("/Game/LightBlade/Tex/"+name+"_diff"))
    link(tile,tex,"UVs")
    mul = node("Multiply",-2260,y)
    link(tex,mul,"A")
    link(color,mul,"B")
    return mul

def custom(code,inputs,size,y):
    slots = []
    for name in inputs:
        slot = u.CustomInput()
        slot.set_editor_property("input_name",name)
        slots.append(slot)
    kind = {1:u.CustomMaterialOutputType.CMOT_FLOAT1,3:u.CustomMaterialOutputType.CMOT_FLOAT3}[size]
    n = node("Custom",-2300,y,inputs=slots,code=code,output_type=kind)
    for name,(source,out) in inputs.items():
        link(source,n,name,out)
    return n

cliffs = "/Game/LightBlade/World/Gorge/Textures/rock_face_03_diff"
has_cliffs = lib.does_asset_exist(cliffs)
if has_cliffs:
    facing = node("VertexNormalWS",-2650,11200)
    # Custom shader text cannot take a double-width world position. The difference of two is an ordinary one.
    twice = node("Multiply",-2900,11200,const_b=2.)
    link(pos,twice,"A")
    spot = node("Subtract",-2780,11200)
    link(twice,spot,"A")
    link(pos,spot,"B")
    faces = {}
    for name,code in (("East","return float3(P.y, -P.z, 0.) / 570.;"),("South","return float3(P.x, -P.z, 0.) / 570.;"),
                      ("Above","return float3(P.x, P.y, 0.) / 570.;")):
        side = node("ComponentMask",-2050,11200+300*len(faces),r=True,g=True,b=False,a=False)
        link(custom(code,{"P":(spot,"")},3,11200+300*len(faces)),side,"")
        face = node("TextureSample",-1800,11200+300*len(faces),texture=u.load_asset(cliffs),sampler_source=shared)
        link(side,face,"UVs")
        faces[name] = (face,"")

relief = detail("leafy_grass",-980)
base = diffuse("leafy_grass",(.34,.65,.29),-480)

def afar(name,cm,y,kind="_diff"):
    """The same pictures again at another scale, for patches, blots and drifts."""
    over = node("Divide",-3050,y,const_b=float(cm))
    link(xy,over,"A")
    more = {"sampler_type":u.MaterialSamplerType.SAMPLERTYPE_NORMAL} if kind == "_nor_gl" else {}
    sample = node("TextureSample",-2810,y,sampler_source=shared,texture=u.load_asset("/Game/LightBlade/Tex/"+name+kind),**more)
    link(over,sample,"UVs")
    return sample

def survey(name,kind,compression,y):
    """A map of the whole world that no weight map holds. No smaller copies: one texel is four metres."""
    dest = world_dir+"/Masks"
    path = os.path.join(source,"SourceAssets/world",name+".png")
    if not lib.does_asset_exist(dest+"/"+name):
        if not os.path.isfile(path):
            return None
        task = u.AssetImportTask()
        task.filename = path
        task.destination_path = dest
        task.automated = task.save = True
        tools.import_asset_tasks([task])
        texture = u.load_asset(dest+"/"+name)
        texture.set_editor_property("srgb",False)
        texture.set_editor_property("compression_settings",compression)
        texture.set_editor_property("mip_gen_settings",u.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        lib.save_loaded_asset(texture)
    sample = node("TextureSample",-2650,y,texture=u.load_asset(dest+"/"+name),sampler_source=shared,sampler_type=kind)
    link(uv,sample,"UVs")
    return sample

# Meadow Watchtower and Sunfield Meadow Road: no grass is one green. Dry tufts,
# green hollows and bare soil follow each other every few metres.
blotch = afar("rocky_trail",6300,14000)
tufts = afar("leafy_grass",1900,14300)
blots = afar("rocky_trail",1700,14600)
green = base
base = custom("float Tuft = saturate((P - .31) * 3.4 + (M - .16) * 4. + .30);"
              "float Bare = saturate((B - .30) * 7. - (Green.g / .65 - .1) * 2.) * saturate((P - .33) * 6.);"
              "return lerp(lerp(Green, Dry * float3(.95,.92,.80), Tuft * .50), Soil, Bare * .7);",
              {"Green":(base,""),"Dry":(diffuse("withered_grass",(.68,.64,.34),14900),""),
               "Soil":(diffuse("farm_soil",(.68,.65,.42),15200),""),
               "P":(blotch,"R"),"M":(tufts,"G"),"B":(blots,"G")},3,14000)
across = survey("road_across",u.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE,u.TextureCompressionSettings.TC_GRAYSCALE,15500)
beside = survey("road_side",u.MaterialSamplerType.SAMPLERTYPE_NORMAL,u.TextureCompressionSettings.TC_NORMALMAP,15800)
snowy = ruts = None
for i,(mask,tex,tint) in enumerate([
        ("DryGrass","withered_grass",(.68,.64,.34)),("ForestFloor","forrest_ground_01",(.68,.76,.57)),
        ("Farmland","farm_soil",(.68,.65,.42)),("Rock","mossy_rock",(.64,.68,.72)),
        ("Snow",None,(.79,.86,.95)),("RiverBed",None,(.092,.105,.075)),("Sand",None,(.58,.43,.255)),
        ("Road","stony_dirt_path",(.58,.49,.4))]):
    if mask == "Rock":
        # Fade a tapestry of dry grass into the lower slopes before layering
        # rock, snow, waterways and roads. Preserve those authored boundaries.
        centre = node("ComponentMask",-4450,2860,r=True,g=True,b=False,a=False)
        link(rgb(-4800,2860,177000.,61500.,0.),centre,"")
        distance = node("Distance",-4200,2700)
        link(xy,distance,"A")
        link(centre,distance,"B")
        falloff = node("Multiply",-3960,2700,const_b=-.00005)
        link(distance,falloff,"A")
        fade = node("Add",-3720,2700,const_b=1.86)
        link(falloff,fade,"A")
        vale = node("Saturate",-3490,2700)
        link(fade,vale,"")
        heather = node("Divide",-4540,3200,const_b=2380.)
        link(xy,heather,"A")
        fibre = node("TextureSample",-4270,3200,sampler_source=shared,
                     texture=u.load_asset("/Game/LightBlade/Tex/withered_grass_diff"))
        link(heather,fibre,"UVs")
        meadow = node("LinearInterpolate",-3900,3200)
        link(rgb(-4250,3500,.093,.088,.035),meadow,"A")
        link(rgb(-4250,3720,.33,.237,.112),meadow,"B")
        link(fibre,meadow,"Alpha","R")
        coverage = node("Multiply",-3250,2710,const_b=.79)
        link(vale,coverage,"A")
        ground = node("LinearInterpolate",-3100,3000)
        link(base,ground,"A")
        link(meadow,ground,"B")
        link(coverage,ground,"Alpha")
        base = ground
    name = "mask_"+mask
    dest = root+"/Masks"
    if not lib.does_asset_exist(dest+"/"+name):
        task = u.AssetImportTask()
        task.filename = os.path.join(source,"SourceAssets/world",name+".png")
        task.destination_path = dest
        task.automated = task.save = True
        tools.import_asset_tasks([task])
        texture = u.load_asset(dest+"/"+name)
        texture.set_editor_property("srgb",False)
        texture.set_editor_property("compression_settings",u.TextureCompressionSettings.TC_MASKS)
        lib.save_loaded_asset(texture)
    weight = node("TextureSample",-2650,i*670+300,texture=u.load_asset(dest+"/"+name),
                  sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
    link(uv,weight,"UVs")
    channel = "R"
    if mask == "Rock":
        stone = diffuse(tex,tint,i*670)
        if has_cliffs:
            # No moss up in the cold: bare grey rock, seen from whichever side the ground faces.
            stone = custom("float3 W = pow(abs(N), 4.); W /= W.x + W.y + W.z;"
                           "float3 Bare = (East * W.x + South * W.y + Above * W.z) * float3(.45,.75,1.38);"
                           "return lerp(Moss, Bare, smoothstep(15000., 17500., P.z));",
                           {"Moss":(stone,""),"N":(facing,""),"P":(spot,""),**faces},3,i*670+260)
        paint = stone
    elif mask == "Snow":
        # Snow lies in the hollows of the stone and slides off steep faces, so
        # its edge breaks along the rock instead of fading. Reuse the stone
        # sample. Drifts are blue in shade and warm where the wind packs them.
        slope = node("VertexNormalWS",-2650,i*670+520)
        weight = custom("return saturate((W - .5) * 2.6 + .5 + (.12 - Stone.g) * 3.4);",
                        {"W":(weight,"R"),"Stone":(stone,"")},1,i*670+520)
        channel = ""
        snowy = weight
        drift = node("TextureSample",-2810,i*670,sampler_source=shared,
                     texture=u.load_asset("/Game/LightBlade/Tex/rocky_trail_diff"))
        spread = node("Divide",-3050,i*670,const_b=2700.)
        link(xy,spread,"A")
        link(spread,drift,"UVs")
        paint = custom("float3 Snow = lerp(float3(.40,.47,.57), float3(.68,.70,.73), smoothstep(.05,.42,D));"
                       "float Bare = smoothstep(.20, .44, 1. - N.z + (Stone.g - .12) * .5);"
                       "return lerp(Snow, Stone * float3(1.,1.02,1.1), .94 * Bare);",
                       {"D":(drift,"R"),"N":(slope,""),"Stone":(stone,"")},3,i*670)
    elif mask == "RiverBed":
        # Wet cobbles, from the stone sample above.
        paint = custom("return Stone * float3(.62,.66,.54) + float3(.022,.026,.018);",{"Stone":(stone,"")},3,i*670)
    elif mask == "Road" and across and beside:
        # Carts cut two tracks, a metre and a fifth to each side of the middle.
        # Grass holds on between them and eats into the verge. Road.x is how much
        # earth shows, Road.y the track itself, Road.z the slope of its sides.
        # Squares and crossings have no middle; there the old mask decides.
        ruts = custom("float X = (A * 2. - 1.) * 10.;"
                      "float D = abs(X + (M - .16) * 3.4);"
                      "float On = smoothstep(7.5, 5., D), Keep = smoothstep(.02, .3, W);"
                      "float E = clamp((D - 1.2) / .75, -1., 1.);"
                      "float Track = (.5 + .5 * cos(3.14159 * E)) * (.72 + .28 * smoothstep(.2, .4, B.r));"
                      "float Rough = (B.g - .28) * 2.4 - (Green.g / .65 - .12) * 1.6;"
                      "float Cover = max(Track * 1.35, saturate((3.1 - D) * .55) * (.52 + .62 * smoothstep(.22, .42, Worn))) + Rough * .85;"
                      "float Square = (W - .5) * 2.6 + .6 + Rough * .8;"
                      "return float3(smoothstep(.22, .68, lerp(Square, Cover, On)) * Keep, Track * On * Keep, sin(3.14159 * E) * .42 * On * Keep * sign(X));",
                      {"A":(across,"R"),"W":(weight,"R"),"M":(tufts,"G"),"B":(blots,"RGB"),"Green":(green,""),
                       "Worn":(afar("rocky_trail",5100,16100),"R")},3,i*670+300)
        weight = custom("return Road.x * (1. - .25 * Snow);",{"Road":(ruts,""),"Snow":(snowy,"")},1,i*670+450)
        channel = ""
        # Tan earth and pale stones in the meadows, grey trodden slush on snow.
        paint = custom("float3 Earth = (Dirt * .25 + dot(Dirt, float3(.35,.5,.15)) * .75) * float3(2.75,2.10,1.30) + float3(.030,.021,.010);"
                       "Earth *= 1. - .30 * Road.y;"
                       "Earth = lerp(Earth, Stones * float3(1.045,.968,.858), smoothstep(.34, .50, Stones.g) * (1. - Road.y * .8) * .55);"
                       "float3 Slush = lerp(float3(.20,.20,.21), float3(.44,.48,.54), smoothstep(.12, .5, Drift * .5 + Stones.g * .5));"
                       "Slush = lerp(Slush, Earth * .75, saturate(Road.y * 1.1 - .25 + (Blot - .28) * 1.2) * .8);"
                       "return lerp(Earth, Slush, Snow);",
                       {"Dirt":(diffuse(tex,(1.,1.,1.),16400),""),"Stones":(afar("rocky_trail",230,16700),"RGB"),
                        "Road":(ruts,""),"Drift":(afar("rocky_trail",2700,17000),"R"),"Blot":(blots,"G"),"Snow":(snowy,"")},3,i*670)
    else:
        paint = diffuse(tex,tint,i*670)
    lerp = node("LinearInterpolate",-2010+i*220,i*390)
    link(base,lerp,"A")
    link(paint,lerp,"B")
    link(weight,lerp,"Alpha",channel)
    base = lerp
    next_relief = node("LinearInterpolate",-1890+i*220,3600+i*350)
    link(relief,next_relief,"A")
    surface = tex or {"Snow":"withered_grass","RiverBed":"mossy_rock","Sand":"farm_soil"}[mask]
    bump = detail(surface,5900+i*360)
    if not tex:
        gentle = node("Multiply",-2370,5900+i*360)
        link(bump,gentle,"A")
        soft = .34 if mask == "Snow" else .55 if mask == "RiverBed" else .18
        link(rgb(-2680,6100+i*360,soft,soft,1),gentle,"B")
        bump=gentle
    if mask == "Snow":
        # Wind has carved the snow into long low waves.
        bump = custom("return float3(Fine.xy + Wave.xy * .30 + Ripple.xy * .07, Fine.z);",
                      {"Fine":(bump,""),"Wave":(afar("rocky_trail",2700,17300,"_nor_gl"),"RGB"),
                       "Ripple":(afar("rocky_trail",900,17600,"_nor_gl"),"RGB")},3,17300)
    link(bump,next_relief,"B")
    link(weight,next_relief,"Alpha",channel)
    relief = next_relief
if ruts:
    # The sides of the tracks catch the light. The map of sides points across the road.
    relief = custom("return float3(Flat.xy - Side.xy * Road.z, Flat.z);",
                    {"Flat":(relief,""),"Side":(beside,"RGB"),"Road":(ruts,"")},3,17900)
# Wider patches break up the metre-scale repeat across distant hillsides.
broad = node("Divide",-2900,9100,const_b=6300.)
link(xy,broad,"A")
patch = node("TextureSample",-2570,9100,texture=u.load_asset("/Game/LightBlade/Tex/rocky_trail_diff"),sampler_source=shared)
link(broad,patch,"UVs")
patches = node("LinearInterpolate",-1900,9050,const_a=.66,const_b=2.04)
link(patch,patches,"Alpha","R")
weathered = node("Multiply",-180,0)
link(base,weathered,"A")
link(patches,weathered,"B")
# Long, soft bands of shade cross the smaller mottled patches.
bank = node("Divide",-2900,9600,const_b=48200.)
link(xy,bank,"A")
cloud = node("TextureSample",-2590,9600,texture=u.load_asset("/Game/LightBlade/Tex/leafy_grass_diff"),sampler_source=shared)
link(bank,cloud,"UVs")
shade = node("LinearInterpolate",-1900,9600,const_a=.78,const_b=2.25)
link(cloud,shade,"Alpha","G")
result = node("Multiply",20,0)
link(weathered,result,"A")
link(shade,result,"B")
# Steep ground shows its rock from the side. Laid from above, the picture would hang in long streaks.
# In the cold country this starts on gentler slopes, where the snow slides off.
if has_cliffs:
    result = custom("float2 W = N.xy * N.xy; W = W * W + .0001; W /= W.x + W.y;"
                    "float3 Rock = (East * W.x + South * W.y) * lerp(float3(.62,.90,1.35), float3(.557,.932,1.72), saturate((P.z - 9000.) / 6000.));"
                    "float Cold = smoothstep(15000., 17500., P.z);"
                    "return lerp(Ground, Rock, smoothstep(lerp(.72, .84, Cold), lerp(.52, .64, Cold), N.z));",
                    {"Ground":(result,""),"N":(facing,""),"P":(spot,""),"East":faces["East"],"South":faces["South"]},3,11900)
# No two valleys share a colour. Drift between dry gold, plain green and dull
# heath over half a kilometre, as between Meadow Watchtower and Mountain Valley.
wander = node("Divide",-2900,10100,const_b=151000.)
link(xy,wander,"A")
where = node("TextureSample",-2590,10100,texture=u.load_asset("/Game/LightBlade/Tex/leafy_grass_diff"),sampler_source=shared)
link(wander,where,"UVs")
# Close to the hero the ground gets a second, finer layer: grit and straw with
# their own relief. It fades out by eighteen metres, before it could shimmer.
fine = node("Divide",-2900,12600,const_b=93.)
link(xy,fine,"A")
grit = node("TextureSample",-2570,12600,texture=u.load_asset("/Game/LightBlade/Tex/rocky_trail_diff"),sampler_source=shared)
link(fine,grit,"UVs")
bumps = node("TextureSample",-2570,12900,texture=u.load_asset("/Game/LightBlade/Tex/rocky_trail_nor_gl"),
             sampler_source=shared,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
link(fine,bumps,"UVs")
close = custom("return saturate(1.25 - Far / 1440.);",{"Far":(node("PixelDepth",-2590,13200),"")},1,13200)
result = custom("return Ground * lerp(1., clamp(.50 + 1.65 * Grit, .55, 1.45), Close * .75);",
                {"Ground":(result,""),"Grit":(grit,"R"),"Close":(close,"")},3,12600)
relief = custom("return float3(Broad.xy + Fine.xy * .60 * Close, Broad.z);",
                {"Broad":(relief,""),"Fine":(bumps,"RGB"),"Close":(close,"")},3,12900)
# Rain darkens the soil and leaves water standing in the low, flat places.
rain = None
if lib.does_asset_exist("/Game/LightBlade/World/MPC_Weather"):
    rain = node("CollectionParameter",-2590,10400,collection=u.load_asset("/Game/LightBlade/World/MPC_Weather"),parameter_name="Wetness")
else:
    rain = node("Constant",-2590,10400,r=0.)
level_ground = node("VertexNormalWS",-2650,10600)
pool = custom("return Wet * smoothstep(.965,.995,N.z) * smoothstep(.30,.10,P);",{"Wet":(rain,""),"N":(level_ground,""),"P":(patch,"R")},1,10400)
if ruts:
    # A few deep places in the tracks hold water long after the rain.
    pool = custom("return max(Pool, Road.y * (1. - Snow) * smoothstep(.20, .13, P) * (.5 + .5 * Wet));",
                  {"Pool":(pool,""),"Road":(ruts,""),"Snow":(snowy,""),"P":(patch,"R"),"Wet":(rain,"")},1,18200)
result = custom("float K = saturate((W.g - .08) * 5.);"
                "float3 T = K < .5 ? lerp(float3(1.16,1.02,.74),float3(1.,1.,1.),K * 2.) : lerp(float3(1.,1.,1.),float3(.88,.92,.90),K * 2. - 1.);"
                "return Ground * T * lerp(1.,.58,Wet) * lerp(1.,.55,Pool);",
                {"Ground":(result,""),"W":(where,""),"Wet":(rain,""),"Pool":(pool,"")},3,10100)
output(result,"BASE_COLOR")
flat = node("LinearInterpolate",-300,6100)
link(relief,flat,"A")
link(rgb(-520,6300,0,0,1),flat,"B")
link(pool,flat,"Alpha")
normal = node("Normalize",-125,6100)
link(flat,normal,"")
output(normal,"NORMAL")
output(custom("return lerp(lerp(.93,.60,Wet),.07,Pool);",{"Wet":(rain,""),"Pool":(pool,"")},1,10700),"ROUGHNESS")
output(custom("return lerp(lerp(.13,.30,Wet),.5,Pool);",{"Wet":(rain,""),"Pool":(pool,"")},1,10900),"SPECULAR")
finish()

if not wilds_only:
    import runpy
    runpy.run_path(str(Path(__file__).with_name("prepare_windgrass.py")))
    runpy.run_path(str(Path(__file__).with_name("prepare_pelt.py")))

    runpy.run_path(str(Path(__file__).with_name("prepare_clouds.py")))


if not lib.does_asset_exist(level):
    back = bring("Horizon","../world/backdrop",u.StaticMesh)
    levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
    actors = u.get_editor_subsystem(u.EditorActorSubsystem)
    assert levels.load_level(root+"/TrainingSquare")
    world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
    world.get_world_settings().set_editor_property("default_game_mode",u.DBGameMode.static_class())
    for a in actors.get_all_level_actors():
        if isinstance(a,(u.ExponentialHeightFog,u.SkyLight,u.DirectionalLight,u.SkyAtmosphere,u.SkeletalMeshActor)):
            actors.destroy_actor(a)
        elif isinstance(a,u.Landscape):
            a.set_editor_property("landscape_material",u.load_asset(world_dir + "/M_Wilds"))
    distant = actors.spawn_actor_from_class(u.StaticMeshActor,u.Vector(0,0,0))
    distant.static_mesh_component.set_static_mesh(back)
    distant.static_mesh_component.set_material(0,u.load_asset(root+"/M_MeadowPaint"))
    distant.static_mesh_component.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    distant.static_mesh_component.set_cast_shadow(False)
    assert u.EditorLoadingAndSavingUtils.save_map(world,level)
    u.log("Frontier saved")
