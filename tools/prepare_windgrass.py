"""Build grass materials without rebuilding the level. Use -RollingOnly or -TuftsOnly for one variant."""
import unreal as u

world_dir = "/Game/LightBlade/World"
lib = u.EditorAssetLibrary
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

def taper_sway(position, tips):
    # Rolling meadow only. UVs store local offsets in cm, not texture samples.
    xy = node("TextureCoordinate",-1740,2120,coordinate_index=0)
    z = node("ComponentMask",-1450,2360,r=True,g=False,b=False,a=False)
    link(node("TextureCoordinate",-1740,2360,coordinate_index=1),z,"")
    delta = node("AppendVector",-1150,2120)
    link(xy,delta,"A")
    link(z,delta,"B")
    root = node("Subtract",-870,1960)
    link(position,root,"A")
    link(delta,root,"B")
    distance = node("Distance",-560,1950)
    link(root,distance,"A")
    link(node("CameraPositionWS",-870,2200),distance,"B")
    # The closest incoming row is ~18 m from the player. Let the permanent
    # cover take over before that row appears. No opacity mask or dithering.
    start = node("Subtract",-300,1950,const_b=1275.)
    link(distance,start,"A")
    ramp = node("Multiply",-50,1950,const_b=1./450.)
    link(start,ramp,"A")
    fade = node("Saturate",200,1950)
    link(ramp,fade,"")
    collapse = node("Multiply",120,1590,const_b=-1.)
    link(delta,collapse,"A")
    result = node("LinearInterpolate",520,1300)
    link(tips,result,"A")
    link(collapse,result,"B")
    link(fade,result,"Alpha")
    return result

def shade_vale(paint):
    # Rolling Meadow and Distant Ruins: brown gold, about half as bright as raw
    # straw. Same centre and falloff as the dry ground in build_frontier.py.
    place = node("ComponentMask",-2300,-700,r=True,g=True,b=False,a=False)
    link(node("WorldPosition",-2550,-700),place,"")
    centre = node("ComponentMask",-2300,-900,r=True,g=True,b=False,a=False)
    link(rgb(-2550,-900,177000.,61500.,0.),centre,"")
    distance = node("Distance",-2050,-800)
    link(place,distance,"A")
    link(centre,distance,"B")
    falloff = node("Multiply",-1850,-800,const_b=-.00005)
    link(distance,falloff,"A")
    fade = node("Add",-1650,-800,const_b=1.86)
    link(falloff,fade,"A")
    vale = node("Saturate",-1450,-800)
    link(fade,vale,"")
    tint = node("LinearInterpolate",-1200,-700)
    link(rgb(-1450,-600,1.,1.,1.),tint,"A")
    link(rgb(-1450,-420,.54,.51,.50),tint,"B")
    link(vale,tint,"Alpha")
    result = node("Multiply",-480,-420)
    link(paint,result,"A")
    link(tint,result,"B")
    return result

def taper_tuft(position, tips):
    # Transform each individual mesh pivot, never the bounds of the HISM batch.
    # World-space subtraction preserves the random scale, slope and yaw.
    space = u.MaterialPositionTransformSource
    pivot = node("TransformPosition",-1000,1950,
                 transform_source_type=space.TRANSFORMPOSSOURCE_INSTANCE,
                 transform_type=space.TRANSFORMPOSSOURCE_WORLD)
    link(rgb(-1310,1950,0.,0.,0.),pivot,"")
    collapse = node("Subtract",-600,1950)
    link(pivot,collapse,"A")
    link(position,collapse,"B")
    # Cull start = 1 (full wind), end = 0 (all vertices meet at the root).
    # This fades the motion together with the tuft, using the existing cull
    # bands on each component and keeping the opaque foliage shader.
    result = node("LinearInterpolate",270,1330)
    link(collapse,result,"A")
    link(tips,result,"B")
    link(node("PerInstanceFadeAmount",-120,1980),result,"Alpha")
    return result

rolling = "M_WindgrassRolling"
tuft = "M_WindgrassTuft"
args = u.SystemLibrary.get_command_line().split()
if "-TuftsOnly" in args:
    names = (tuft,)
elif "-RollingOnly" in args:
    names = (rolling,)
else:
    names = ("M_Windgrass", "M_WindgrassTile", rolling, tuft)
for name in names:
    # Direct transmission from the sun through thin blades, with small gusts at the tips.
    tile = name in ("M_WindgrassTile", rolling)
    mat = material(name)
    mat.set_editor_property("two_sided",True)
    mat.set_editor_property("shading_model",u.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    edit.set_material_usage(mat,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    paint = node("VertexColor",-920,-250)
    warm = node("Multiply",-670,-250)
    link(paint,warm,"A")
    link(rgb(-920,-40,1.08,1.04,.84),warm,"B")
    warm = shade_vale(warm)
    output(warm,"BASE_COLOR")
    # Both faces of a bent grass ribbon should share its upward lighting
    # normal. Cancel the automatic backface flip for the painted blades.
    mat.set_editor_property("tangent_space_normal",tile)
    if tile:
        normal = node("Multiply",-340,510)
        link(rgb(-890,380,0.,0.,1.),normal,"A")
        link(node("TwoSidedSign",-620,540),normal,"B")
        output(normal,"NORMAL")
    else:
        # Imported tuft ribbons bend downward. Use an upward lighting normal
        # biased by the blade orientation, identical on both visible sides.
        blade = node("Transform",-1580,220)
        link(rgb(-1960,200,0.,0.,1.),blade,"")
        tilt = node("Multiply",-1310,210,const_b=.42)
        link(blade,tilt,"A")
        up = node("Add",-1030,200)
        link(tilt,up,"A")
        link(rgb(-1370,425,0.,0.,1.),up,"B")
        normal = node("Normalize",-680,200)
        link(up,normal,"")
        output(normal,"NORMAL")
    through = node("Multiply",-380,-230,const_b=.42)
    link(warm,through,"A")
    output(through,"SUBSURFACE_COLOR")
    output(node("Constant",-300,200,r=.83),"ROUGHNESS")
    output(node("Constant",-300,340,r=.12),"SPECULAR")
    coord = node("WorldPosition",-1810,700)
    phase = node("DotProduct",-1510,700)
    link(coord,phase,"A")
    link(rgb(-1810,940,.0012,.00045,0.),phase,"B")
    clock = node("Time",-1770,1200)
    slow = node("Multiply",-1490,1200,const_b=.37)
    link(clock,slow,"A")
    offset = node("Add",-1180,700)
    link(phase,offset,"A")
    link(slow,offset,"B")
    wave = node("Sine",-930,700)
    link(offset,wave,"")
    wind = node("Multiply",-610,700)
    link(wave,wind,"A")
    link(rgb(-900,960,1.7,.94,0.),wind,"B")
    if tile:
        # A tile spans many elevations. Each blade carries its bend weight in alpha.
        bend = node("VertexColor",-1160,1650)
    else:
        # Use instance space so the same root mask works at every terrain elevation.
        local = node("LocalPosition",-1920,1650)
        height = node("ComponentMask",-1640,1650,r=False,g=False,b=True,a=False)
        link(local,height,"")
        amount = node("Divide",-1420,1650,const_b=31.)
        link(height,amount,"A")
        bend = node("Saturate",-1160,1650)
        link(amount,bend,"")
    gust = node("Multiply",-1150,1340,const_b=.11)
    link(clock,gust,"A")
    gustphase = node("Add",-900,1350)
    link(gust,gustphase,"A")
    link(phase,gustphase,"B")
    pulse = node("Sine",-700,1340)
    link(gustphase,pulse,"")
    gain = node("LinearInterpolate",-510,1320,const_a=1.15,const_b=1.72)
    link(pulse,gain,"Alpha")
    sway = node("Multiply",-300,1230)
    link(gain,sway,"A")
    link(bend,sway,"B","A" if tile else "")
    tips = node("Multiply",-120,800)
    link(wind,tips,"A")
    link(sway,tips,"B")
    if name == rolling:
        tips = taper_sway(coord,tips)
    elif name == tuft:
        tips = taper_tuft(coord,tips)
    output(tips,"WORLD_POSITION_OFFSET")
    finish()
