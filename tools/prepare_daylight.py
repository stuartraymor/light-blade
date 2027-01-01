"""Build the moving sky, the drifting cloud shadows and the water.

Run through build-daylight.bat with no other project editor open. Writes only
M_SkyCycle, M_CloudDrift, M_Water, a cloud map and two water textures. The older sky, cloud
and water materials stay, and the game falls back to them if these are missing.
make_water_maps.py and make_cloud_map.py in tools draw the maps in SourceAssets/tex.
"""
import os
import unreal as u

FOLDER = "/Game/LightBlade/World"
TEX = "/Game/LightBlade/Tex"
PROJECT = u.Paths.convert_relative_path_to_full(u.Paths.project_dir())
lib = u.EditorAssetLibrary
edit = u.MaterialEditingLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
Kind = u.MaterialSamplerType


class Graph:
    """Fail the build on a missing pin instead of saving a grey surface."""

    def __init__(self, name):
        path = f"{FOLDER}/{name}"
        if lib.does_asset_exist(path):
            self.mat = u.load_asset(path)
            edit.delete_all_material_expressions(self.mat)
        else:
            self.mat = tools.create_asset(name, FOLDER, u.Material, u.MaterialFactoryNew())
        self.at = 0

    def node(self, kind, inputs=None, /, **props):
        self.at += 1
        expr = edit.create_material_expression(self.mat, getattr(u, "MaterialExpression" + kind),
                                               -2400 + 260 * (self.at % 8), 210 * (self.at // 8))
        for key, value in props.items():
            expr.set_editor_property(key, value)
        for pin, source in (inputs or {}).items():
            node, channel = source if isinstance(source, tuple) else (source, "")
            if not edit.connect_material_expressions(node, channel, expr, pin):
                raise RuntimeError(f"{self.mat.get_name()}: cannot connect {kind}.{pin}")
        return expr

    def rgb(self, r, g, b):
        return self.node("Constant3Vector", constant=u.LinearColor(r, g, b, 1.))

    def vector(self, name, r, g, b):
        return self.node("VectorParameter", parameter_name=name, default_value=u.LinearColor(r, g, b, 0.))

    def code(self, text, inputs, size=3):
        slots = []
        for name in inputs:
            slot = u.CustomInput()
            slot.set_editor_property("input_name", name)
            slots.append(slot)
        kinds = {1: u.CustomMaterialOutputType.CMOT_FLOAT1, 3: u.CustomMaterialOutputType.CMOT_FLOAT3}
        return self.node("Custom", inputs, inputs=slots, code=text, output_type=kinds[size])

    def out(self, source, pin):
        node, channel = source if isinstance(source, tuple) else (source, "")
        if not edit.connect_material_property(node, channel, getattr(u.MaterialProperty, "MP_" + pin)):
            raise RuntimeError(f"{self.mat.get_name()}: cannot connect {pin}")

    def save(self):
        edit.recompile_material(self.mat)
        if not lib.save_loaded_asset(self.mat, False):
            raise RuntimeError("cannot save " + self.mat.get_name())
        u.log("Daylight saved " + self.mat.get_name())


def texture(name, normal=False):
    path = f"{TEX}/{name}"
    task = u.AssetImportTask()
    task.filename = os.path.join(PROJECT, "SourceAssets", "tex", name + ".png")
    task.destination_path = TEX
    task.automated = task.replace_existing = True
    tools.import_asset_tasks([task])
    asset = u.load_asset(path)
    if not asset:
        raise RuntimeError("cannot import " + task.filename)
    asset.set_editor_property("srgb", False)
    asset.set_editor_property("compression_settings", u.TextureCompressionSettings.TC_NORMALMAP if normal
                              else u.TextureCompressionSettings.TC_MASKS)
    lib.save_loaded_asset(asset, False)
    return asset


# Matched side by side with Reference Art: day with Rolling Meadow and Distant
# Ruins and Meadow Watchtower, sunset with Forest Guard Camp at Dusk, dusk with
# Hooded Traveller at Dusk, night with Moonlit City Approach.
SKY = r"""
float3 V = -normalize(Ray);
float H = saturate(V.z);
float ToSun = saturate(dot(V, SunWay));
float ToMoon = saturate(dot(V, MoonWay));
float Side = saturate(dot(V.xy, normalize(SunWay.xy + 1e-5)));

// One flat layer of broken cloud, lit from the side that faces the sun or moon.
// Three sizes of billow. Two more reads towards the light give every puff a
// bright side and a shaded one, as in Meadow Watchtower.
float2 P = V.xy / (H + .20);
float2 UV = P * .15 + T * float2(.00062, .00021);
float2 Key = normalize((Share.z > .5 ? MoonWay.xy : SunWay.xy) + 1e-5);
float Near = smoothstep(0., .12, H);
float Big = Texture2DSample(Clouds, CloudsSampler, UV).r;
float Puff = Texture2DSample(Clouds, CloudsSampler, UV * 3.1 + .31).g;
float Wisp = Texture2DSample(Clouds, CloudsSampler, UV * 8.3 + .17).g;
float D = Big + ((Puff - .5) * .72 + (Wisp - .5) * .28) * .26 * (.35 + .65 * Near) + Weather.x * .30;
float Rim = saturate(.5 + (Big - Texture2DSample(Clouds, CloudsSampler, UV + Key * .0286).r) * 2.6
    + (Puff - Texture2DSample(Clouds, CloudsSampler, UV * 3.1 + .31 + Key * .035).g) * .38 * (.3 + .7 * Near));
float High = Texture2DSample(Clouds, CloudsSampler, P * .05 + .5).b;
float Cover = smoothstep(.14, .46, D);
float Thick = smoothstep(.30, 1., D);
float Veil = smoothstep(.35, .95, High);
float Far = exp(-H * 9.);
float3 Sky = 0;
if (Share.x > .001)
{
    float Blue = saturate(-Weather.x);
    float3 Day = lerp(lerp(float3(.33, .46, .62), float3(.19, .36, .60), Blue), float3(.80, .85, .88), exp(-H * 4.));
    Day = lerp(Day, float3(.84, .87, .88), Veil * (.62 - .42 * Blue));
    float Light = pow(saturate(Rim * .95 - .62 * Thick + .34) + 1e-5, 1.1);
    float3 Lit = lerp(float3(.155, .18, .21), float3(1.02, .985, .91), Light);
    Lit += ToSun * ToSun * ToSun * float3(.62, .52, .36) * (1. - Thick);
    Day = lerp(Day, Lit, Cover * .97);
    Day = lerp(Day, float3(.80, .83, .84), exp(-H * 13.) * .55);
    Day *= lerp(float3(1., 1., 1.), float3(1.10, .96, .80), min(1., Share.y * 2.) * (.35 + .65 * Side));
    Day *= 1. - .34 * Weather.y;
    Sky += Share.x * Day * (.80 + pow(ToSun, 4.) * float3(.55, .48, .34));
}
if (Share.y > .001)
{
    // While the sun is up the cloud is blue grey over a peach horizon, as in
    // Forest Guard Camp. The violet of Hooded Traveller comes after it has set.
    float Late = saturate(Share.z * 5.);
    float3 Cool = lerp(float3(.55, .78, .76), float3(.66, .75, .82), Late);
    float3 Peach = lerp(float3(1.75, 2., 1.75), float3(.85, .85, .95), Late);
    float3 Dusk = lerp(float3(.026, .028, .062), float3(.085, .064, .100), exp(-H * 4.5)) * Cool;
    Dusk += float3(.50, .235, .110) * Peach * exp(-H * 7.) * (.05 + .95 * Side * Side * Side);
    Dusk += float3(.95, .48, .20) * (pow(ToSun, 40.) * .40 + pow(ToSun, 900.) * 2.2);
    float3 Lit = lerp(float3(.062, .056, .088), float3(.021, .023, .041), Thick) * Cool * (.60 + .8 * Rim);
    Lit += float3(.36, .160, .090) * Peach * exp(-H * 4.5) * pow(max(Side, 1e-4), 2.2) * (.20 + 1.1 * Rim) * (1. - .62 * Thick);
    Sky += Share.y * lerp(lerp(Dusk, Lit, Cover * .90), Dusk, Far * .55);
}
if (Share.z > .001)
{
    float3 Night = float3(.0050, .0090, .0146) + Far * float3(.0060, .0095, .0125);
    // One star in a few cells of a grid laid over the faces of a cube.
    float3 Face = abs(V);
    float Longest = max(Face.x, max(Face.y, Face.z));
    float3 Grid = V / Longest * 95.;
    float3 Cell = floor(Grid + .5);
    float3 Mix = float3(.1031, .1030, .0973);
    float3 A = frac((Cell + 200.) * Mix);
    A += dot(A, A.yxz + 33.33);
    A = frac((A.xxy + A.yyx) * A.zyx);
    float3 B = frac((Cell + 417.) * Mix);
    B += dot(B, B.yxz + 33.33);
    B = frac((B.xxy + B.yyx) * B.zyx);
    float3 Offset = (Grid - Cell - (A - .5) * .5) * step(Face, Longest - 1e-5);
    float Rank = smoothstep(.80, 1., B.x);
    float3 Stars = smoothstep(.12, .02, length(Offset)) * Rank * Rank * (.05 + .6 * B.y * B.y * B.y)
        * lerp(float3(1., .86, .72), float3(.74, .88, 1.12), B.z);
    Night += Stars * smoothstep(.05, .30, H) * (1. - Cover) * (1. - .6 * Veil);
    Night += float3(.62, .78, 1.) * (pow(ToMoon, 10.) * .010 + pow(ToMoon, 70.) * .030 + pow(ToMoon, 700.) * .10);
    float Shine = .0127 + .75 * (pow(ToMoon, 5.) * .030 + pow(ToMoon, 22.) * .055);
    Night = lerp(Night, float3(.62, .80, 1.) * lerp(1.35, .30, Thick) * (.45 + 1.1 * Rim) * Shine, Cover * .93);
    float3 X = normalize(float3(-MoonWay.y, MoonWay.x, 1e-5));
    float2 Q = float2(dot(V, X), dot(V, cross(MoonWay, X))) / .0320;
    float Disc = smoothstep(1.04, .96, length(Q)) * step(0., dot(V, MoonWay));
    float Seas = smoothstep(-.35, .45, sin(Q.x * 3.1 + 1.3 + 1.7 * sin(Q.y * 2.3)) * cos(Q.y * 3.7 - .6));
    Night += Disc * (.62 + .38 * Seas) * float3(.40, .46, .50) * (1. - (.80 + .19 * saturate(Weather.x)) * Cover * Thick);
    // Lightning behind the cloud: thin edges burn, thick bellies stay black.
    Night += Flash * float3(.30, .36, .46) * (.10 + .90 * exp(-H * 3.)) * lerp(.35, lerp(1.3, .25, Thick), Cover);
    Sky += Share.z * 1.52 * lerp(Night, float3(.0085, .0142, .0195), Far * .6);
}
return Sky;
"""


def sky():
    g = Graph("M_SkyCycle")
    for key, value in (("shading_model", u.MaterialShadingModel.MSM_UNLIT), ("two_sided", True), ("is_sky", True)):
        g.mat.set_editor_property(key, value)
    clouds = texture("lb_cloud")
    g.out(g.code(SKY, {
        "Ray": g.node("CameraVectorWS"),
        "Clouds": g.node("TextureObject", texture=clouds, sampler_type=Kind.SAMPLERTYPE_MASKS),
        "T": g.node("Time"),
        "SunWay": g.vector("SunWay", .104, -.851, .515),
        "MoonWay": g.vector("MoonWay", .659, -.534, .530),
        "Weather": g.vector("Weather", 0., 0., 0.),
        "Flash": g.node("ScalarParameter", parameter_name="Flash", default_value=0.),
        "Share": g.vector("Share", 1., 0., 0.)}), "EMISSIVE_COLOR")
    g.save()


def cloud_shadows():
    # Follow the light down to the ground, so the mask moves with the sun, and
    # let the wind carry it across the land at about four metres a second.
    g = Graph("M_CloudDrift")
    g.mat.set_editor_property("material_domain", u.MaterialDomain.MD_LIGHT_FUNCTION)
    # Plain nodes, not a Custom one: world positions are double-width numbers
    # that custom shader text cannot take.
    place = g.node("WorldPosition")
    flat = g.node("ComponentMask", {"": place}, r=True, g=True, b=False, a=False)
    height = g.node("ComponentMask", {"": place}, r=False, g=False, b=True, a=False)
    slant = g.node("ComponentMask", {"": g.vector("Slant", -.203, 1.652, 0.)}, r=True, g=True, b=False, a=False)
    down = g.node("Add", {"A": flat, "B": g.node("Multiply", {"A": height, "B": slant})})
    wind = g.node("Multiply", {"A": g.node("Time"), "B": g.node("Constant2Vector", r=390., g=130.)})
    uv = g.node("Divide", {"A": g.node("Add", {"A": down, "B": wind}), "B": g.node("Constant2Vector", r=36800., g=22400.)})
    sample = g.node("TextureSample", {"UVs": uv}, texture=u.load_asset(TEX + "/noise"))
    strength = g.node("ScalarParameter", parameter_name="Strength", default_value=1.)
    g.out(g.code("return lerp(.79, max(.22, saturate(N * 2.5 + .05)), S);", {"N": (sample, "R"), "S": strength}, 1), "EMISSIVE_COLOR")
    g.save()


def _slot(name):
    slot = u.CustomInput()
    slot.set_editor_property("input_name", name)
    return slot


def water():
    # Vertex red is depth and green is broken water. UV1 follows the current in metres.
    g = Graph("M_Water")
    g.mat.set_editor_property("two_sided", True)
    ripple, foam = texture("lb_water_nor", True), texture("lb_water_foam")
    # The three sizes below must divide 9.6 metres: the mesh starts its map again there.
    flow = g.node("TextureCoordinate", coordinate_index=1)
    paint = g.node("VertexColor")
    clock = g.node("Time")

    def moving(scale, x, y):
        return g.node("Custom", {"F": flow, "T": clock}, inputs=[_slot("F"), _slot("T")],
                      output_type=u.CustomMaterialOutputType.CMOT_FLOAT2,
                      code=f"return F / {scale} + frac(T * float2({x}, {y}));")

    wide = g.node("TextureSample", {"UVs": moving(9.6, .004, -.052)}, texture=ripple, sampler_type=Kind.SAMPLERTYPE_NORMAL)
    fine = g.node("TextureSample", {"UVs": moving(3.2, -.017, -.23)}, texture=ripple, sampler_type=Kind.SAMPLERTYPE_NORMAL)
    lace = g.node("TextureSample", {"UVs": moving(4.8, .006, -.19)}, texture=foam, sampler_type=Kind.SAMPLERTYPE_MASKS)
    far = g.node("PixelDepth")
    # Calm the ripples with distance, or they sparkle from frame to frame.
    g.out(g.code("float2 N = (W.xy * (.30 + .55 * Broken) + F.xy * (.24 + .60 * Broken)) * lerp(1., .22, saturate(Far / 14000.));"
                 "return normalize(float3(N, 1.));",
                 {"W": wide, "F": fine, "Broken": (paint, "G"), "Far": far}), "NORMAL")
    # Lace gathers in a thin line where the water meets the bank and breaks over the drops.
    froth = g.code("float Bank = smoothstep(.17, .015, Depth) * .55;"
                   "float Drop = Broken * .95;"
                   "return saturate((L - 1. + max(Bank, Drop) * 1.35) * 1.9) * lerp(1., .8, saturate(Far / 20000.));",
                   {"L": (lace, "R"), "Depth": (paint, "R"), "Broken": (paint, "G"), "Far": far}, 1)
    g.out(g.code("float3 C = lerp(float3(.088, .098, .062), float3(.020, .072, .070), smoothstep(0., .38, Depth));"
                 "C = lerp(C, float3(.006, .031, .044), smoothstep(.30, 1., Depth));"
                 "return lerp(C, float3(.62, .69, .71), Froth);", {"Depth": (paint, "R"), "Froth": froth}), "BASE_COLOR")
    g.out(g.code("return lerp(lerp(.09, .24, saturate(Far / 16000.)), .82, Froth);", {"Far": far, "Froth": froth}, 1), "ROUGHNESS")
    g.out(g.node("Constant", r=.42), "SPECULAR")
    g.save()


def weather():
    # One number shared by every ground material: 0 is dry, 1 is soaked.
    path = f"{FOLDER}/MPC_Weather"
    asset = u.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(
        "MPC_Weather", FOLDER, u.MaterialParameterCollection, u.MaterialParameterCollectionFactoryNew())
    if not any(str(p.get_editor_property("parameter_name")) == "Wetness" for p in asset.get_editor_property("scalar_parameters")):
        wet = u.CollectionScalarParameter()
        wet.set_editor_property("parameter_name", "Wetness")
        wet.set_editor_property("default_value", 0.)
        asset.set_editor_property("scalar_parameters", [wet])
    if not lib.save_loaded_asset(asset, False):
        raise RuntimeError("cannot save MPC_Weather")


weather()
sky()
cloud_shadows()
water()
