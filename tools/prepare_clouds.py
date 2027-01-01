"""Calibrate the Frontier skies without reimporting the world or terrain."""
import os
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


def panorama(name):
    path = world_dir + "/" + name
    if not lib.does_asset_exist(path):
        task = u.AssetImportTask()
        task.filename = os.path.join(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()),
                                     "SourceAssets", "sky", name+".hdr")
        task.destination_path = world_dir
        task.automated = task.save = True
        tools.import_asset_tasks([task])
    texture = u.load_asset(path)
    assert isinstance(texture, u.TextureCube), path
    return texture


def sky_layer(texture, y, stretch, lift, shoulder, tint, opposite=False):
    # Raise the sampling angle to bring the broken clouds above the low
    # horizon into the narrow band visible from the third-person camera.
    direction = node("Multiply", -1720, y)
    link(ray, direction, "A")
    horizontal = 1. if opposite else -1.
    link(rgb(-1950, y+215, horizontal, horizontal, -stretch), direction, "B")
    raised = node("Add", -1450, y)
    link(direction, raised, "A")
    link(rgb(-1710, y+300, 0., 0., lift), raised, "B")
    sample = node("TextureSample", -1210, y, texture=texture,
                  sampler_type=u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    link(raised, sample, "UVs")
    scale = node("Multiply", -900, y+220, const_b=shoulder)
    link(sample, scale, "A")
    denominator = node("Add", -710, y+220, const_b=1.)
    link(scale, denominator, "A")
    radiance = node("Divide", -515, y)
    link(sample, radiance, "A")
    link(denominator, radiance, "B")
    colour = node("Multiply", -290, y)
    link(radiance, colour, "A")
    link(rgb(-550, y-240, *tint), colour, "B")
    return colour


clouds = panorama("kloofendal_48d_partly_cloudy_puresky_2k")
stars = panorama("qwantani_night_puresky_2k")
for night in ((False,) if os.getenv('LIGHTBLADE_DAY_ONLY') else (False, True)):
    mat = material("M_CloudbankNight" if night else "M_CloudbankDay")
    mat.set_editor_property("shading_model", u.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("is_sky", True)
    ray = node("CameraVectorWS", -2240, 0)
    # Cross the two banks at different elevations. The open half of the
    # panorama otherwise exposes clear blue sky across the entire moor.
    banks = node("Add", -80, 830)
    if night:
        link(sky_layer(clouds, 830, 2.5, .21, .48, (.008, .014, .017)), banks, "A")
        link(sky_layer(clouds, 1660, 1.87, .32, .42, (.010, .017, .020), True), banks, "B")
        # Retain the night panorama underneath a cool, broken overcast.
        sky = node("Add", 185, 0)
        link(sky_layer(stars, 0, 1.3, .025, .65, (.002, .004, .007)), sky, "A")
        link(banks, sky, "B")
    else:
        link(sky_layer(clouds, 0, 2.15, .145, .39, (.83, .86, .82)), banks, "A")
        link(sky_layer(clouds, 830, 1.86, .31, .39, (.64, .65, .60), True), banks, "B")
        # Preserve the HDR cloud shape and mute the saturated blue between banks.
        # CameraVectorWS points back to the viewer, along the incoming sun
        # direction for FRotator(-31,97,0). Broaden the silver lining over
        # the western hills without adding a second solar disc.
        grey = node("Desaturation", 160, 830)
        link(banks, grey, "Input")
        link(node("Constant", 0, 970, r=.54), grey, "Fraction")
        facing = node("DotProduct", -410, 1440)
        link(ray, facing, "A")
        link(rgb(-690, 1490, -.10446, .85078, -.51504), facing, "B")
        clamp = node("Saturate", -205, 1440)
        link(facing, clamp, "")
        lobe = node("Power", 0, 1440, const_exponent=7.)
        link(clamp, lobe, "Base")
        light = node("Multiply", 225, 1250)
        link(lobe, light, "A")
        link(rgb(0, 1190, .83, .74, .56), light, "B")
        shape = node("Add", 420, 1160)
        link(light, shape, "A")
        link(rgb(165, 1065, .84, .87, .90), shape, "B")
        sky = node("Multiply", 640, 830)
        link(grey, sky, "A")
        link(shape, sky, "B")
    output(sky, "EMISSIVE_COLOR")
    finish()
