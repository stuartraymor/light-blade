"""Import the giant trees and undergrowth and build their materials.

Run through build-gianttrees.bat with no other project editor open. The source
is SourceAssets/DeepForest/GiantTrees (see build_forest.py, build_haunted.py and
build_variants.py). Only assets under GiantTrees, HauntedTrees and ExtraTrees in
/Game/LightBlade/World/Deepwood are written.
"""
from pathlib import Path
import sys
import unreal as u

PROJECT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
sys.path.insert(0, str(PROJECT / "tools"))
from deepwood_graph import ROOT, Graph, lib, texture

KIT = ROOT + "/GiantTrees"
TEX = "/Game/LightBlade/Tex/"
SOURCE = PROJECT / "SourceAssets/DeepForest/GiantTrees"
meshes = u.get_default_object(u.StaticMeshEditorSubsystem)
TREES = ("ancient0", "ancient1", "ancient2", "canopy0", "canopy1", "canopy2", "titan0", "titan1",
         "haunted0", "haunted1", "haunted2", "deadtree0", "ancient3", "ancient4", "haunted3", "haunted4", "fir0", "fir1")
PLANTS = ("fernbig0", "fernbig1", "ivybed", "shrub0", "shrub1", "log0", "log1", "tangle0", "glowcaps", "shaft0",
          "tangle1", "tangle2", "rootscan0", "rootscan1", "mosstuft0", "litter0", "litter1", "creeper0", "debris0",
          "mossbank0", "mossbank1", "fernbank0", "snag0", "bough0", "rootweb0", "rootweb1", "rootweb2",
          "stones0", "stones1", "arch0", "arch1", "leaffall0", "leaffall1")
# Metres at which each lighter version takes over, at full size.
STEPS = {"ancient": (26., 80., 170.), "canopy": (17., 60., 150.), "titan": (38., 130., 420.),
         "haunted": (28., 80., 170.), "deadtree": (22., 65., 150.), "fir": (16., 48., 115.)}


def picture(name, cutout=False, bumps=False):
    task = u.AssetImportTask()
    task.filename = str(SOURCE / "tex" / name)
    task.destination_path = KIT + "/Textures"
    task.automated = task.save = task.replace_existing = True
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    found = texture(KIT + "/Textures/" + Path(name).stem)
    if bumps:
        # OpenGL normals: green points up in the file, down in Unreal.
        found.set_editor_property("compression_settings", u.TextureCompressionSettings.TC_NORMALMAP)
        found.set_editor_property("srgb", False)
        found.set_editor_property("flip_green_channel", True)
        if not lib.save_loaded_asset(found, False):
            raise RuntimeError("Cannot save " + name)
    if cutout:
        # Smaller mips would otherwise lose thin leaves and thin the crowns.
        found.set_editor_property("do_scale_mips_for_alpha_coverage", True)
        found.set_editor_property("alpha_coverage_thresholds", u.Vector4(0., 0., 0., .32))
        if not lib.save_loaded_asset(found, False):
            raise RuntimeError("Cannot save " + name)
    return found


def own(g, low, high, stride):
    """A tint of its own for every planted tree. stride picks a different draw."""
    draw = g.node("Frac", {"": g.times(g.node("PerInstanceRandom"), stride)})
    return draw, g.node("LinearInterpolate", {"A": g.rgb(*low), "B": g.rgb(*high), "Alpha": draw})


def skin(scan):
    """Colour, masks (red shade, green roughness, blue height) and normals of a scan from this kit."""
    masks = picture(scan + "_arm.jpg")
    masks.set_editor_property("compression_settings", u.TextureCompressionSettings.TC_MASKS)
    masks.set_editor_property("srgb", False)
    if not lib.save_loaded_asset(masks, False):
        raise RuntimeError("Cannot save " + scan)
    return picture(scan + "_diff.jpg"), masks, picture(scan + "_nor.jpg", bumps=True)


def settle(g):
    """Bends the foot of a tree down or up to the ground it stands on.

    Instance values 1 to 4 hold the slope in X and Y, that plane at the trunk and
    the height of the ground there. Pieces that lie flat already have slope 0.
    """
    value = lambda index: g.node("PerInstanceCustomData", data_index=index, const_default_value=0.)
    place = g.node("WorldPosition")
    axis = lambda k: g.node("ComponentMask", {"": place}, r=k == 0, g=k == 1, b=k == 2, a=False)
    plane = g.node("Add", {"A": g.times(axis(0), value(1)), "B": g.times(axis(1), value(2))})
    drop = g.node("Subtract", {"A": plane, "B": value(3)})
    height = g.node("Subtract", {"A": axis(2), "B": value(4)})
    hold = g.node("Saturate", {"": g.node("OneMinus", {"": g.node("Divide", {"A": height}, const_b=500.)})})
    return g.times(g.rgb(0., 0., 1.), g.times(drop, hold)), height


MOSS = (1.32, 1.36, 1.95)


def fuzz(g, cover):
    """Moss catches light along its rim, where the shoots are seen from the side."""
    rim = g.node("Fresnel", exponent=3.2, base_reflect_fraction=0.)
    return g.times(g.rgb(.055, .062, .022), g.times(rim, cover))


def bark(name, scan, moss, tint, mossy=1., depth=.035):
    """Scanned bark. Vertex red is shade, vertex green lets moss grow over it.

    Instance value 0 is how wet the wood is: dry at the edge, soaked in the dark
    heart, where low roughness draws thin cold edges in moonlight.
    """
    g = Graph(name, root=KIT)
    colour, masks, bumps = skin(scan)
    paint = g.node("VertexColor")
    wet = g.node("PerInstanceCustomData", data_index=0, const_default_value=0.)
    fine = g.node("TextureCoordinate", u_tiling=3.3, v_tiling=3.3)
    # The furrows shift against the ridges as the walker passes.
    flat = g.node("TextureSample", texture=masks, sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
    deep = g.node("BumpOffset", {"Coordinate": g.node("TextureCoordinate"), "Height": (flat, "B")}, height_ratio=depth, reference_plane=.7)
    base = g.node("TextureSample", {"UVs": deep}, texture=colour)
    scanned = g.node("TextureSample", {"UVs": deep}, texture=masks, sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
    close = g.node("TextureSample", {"UVs": fine}, texture=masks,
                   sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
    lawn = g.node("TextureCoordinate", u_tiling=2.1, v_tiling=2.1)
    green = g.node("TextureSample", {"UVs": lawn}, texture=moss[0])
    # Moss holds on to the raised plates and leaves the furrows bare, so its edge follows the bark.
    rough = g.node("Add", {"A": g.times((scanned, "B"), 1.25 * mossy)}, const_b=.02)
    growth = g.node("LinearInterpolate", {"Alpha": g.node("Frac", {"": g.times(g.node("PerInstanceRandom"), 7.31)})},
                    const_a=1.5, const_b=3.0)
    bend, height = settle(g)
    g.out(bend, "WORLD_POSITION_OFFSET")
    up = g.node("ComponentMask", {"": g.node("VertexNormalWS")}, r=False, g=False, b=True, a=False)
    low = g.node("Saturate", {"": g.node("OneMinus", {"": g.node("Divide", {"A": height}, const_b=280.)})})
    tops = g.times(g.times(g.node("Saturate", {"": g.node("Subtract", {"A": g.times(up, 1.9)}, const_b=.75)}), low), rough)
    cover = g.node("Saturate", {"": g.node("Add", {"A": g.times(g.times((paint, "G"), rough), growth), "B": g.times(tops, .70)})})
    _, shade = own(g, (.80, .86, .92), (1.16, 1.05, .92), 1.)
    wood = g.times(g.times((base, "RGB"), g.rgb(*tint)), shade)
    mixed = g.node("LinearInterpolate", {"A": wood, "B": g.node("Add", {"A": g.times((green, "RGB"), g.rgb(*MOSS)), "B": fuzz(g, cover)}), "Alpha": cover})
    # A second, finer pass keeps cracks crisp when the walker stands beside it.
    cracks = g.node("LinearInterpolate", {"B": (close, "R"), "Alpha": g.node("Constant", r=.75)}, const_a=1.)
    soaked = g.node("LinearInterpolate", {"Alpha": wet}, const_a=1., const_b=.60)
    g.out(g.times(g.times(g.times(mixed, (paint, "R")), cracks), soaked), "BASE_COLOR")
    normal = g.node("TextureSample", {"UVs": deep}, texture=bumps,
                    sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    small = g.node("TextureSample", {"UVs": fine}, texture=bumps,
                   sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    ridged = g.node("Add", {"A": (normal, "RGB"), "B": g.times((small, "RGB"), g.rgb(.60, .60, 0.))})
    shoots = g.node("TextureSample", {"UVs": lawn}, texture=moss[1], sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    furred = g.node("Add", {"A": (shoots, "RGB"), "B": g.times((normal, "RGB"), g.rgb(.5, .5, 0.))})
    g.out(g.node("Normalize", {"": g.node("LinearInterpolate", {"A": ridged, "B": furred, "Alpha": cover})}), "NORMAL")
    damp = g.node("LinearInterpolate", {"Alpha": wet}, const_a=1., const_b=.46)
    g.out(g.node("LinearInterpolate", {"A": g.times((scanned, "G"), damp), "Alpha": g.times(cover, .6)}, const_b=.9), "ROUGHNESS")
    g.out(g.node("LinearInterpolate", {"Alpha": wet}, const_a=.16, const_b=.55), "SPECULAR")
    return g.finish()


def cushion(moss):
    """Banks of deep moss."""
    g = Graph("M_GiantMoss", root=KIT)
    paint = g.node("VertexColor")
    green = g.node("TextureSample", texture=moss[0])
    _, shade = own(g, (.78, .90, .85), (1.18, 1.06, .95), 2.3)
    body = g.node("Add", {"A": g.times(g.times((green, "RGB"), g.rgb(*MOSS)), shade), "B": fuzz(g, g.node("Constant", r=1.))})
    g.out(g.times(body, (paint, "R")), "BASE_COLOR")
    g.out((g.node("TextureSample", texture=moss[1], sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL), "RGB"), "NORMAL")
    g.out(.92, "ROUGHNESS")
    g.out(.14, "SPECULAR")
    return g.finish()


def roots(moss):
    """Roots cut from a scanned forest floor, in their own colours, with some moss."""
    g = Graph("M_GiantRoots", root=KIT)
    paint = g.node("VertexColor")
    wet = g.node("PerInstanceCustomData", data_index=0, const_default_value=0.)
    base = g.node("TextureSample", texture=picture("forest_roots_diff.jpg"))
    green = g.node("TextureSample", {"UVs": g.node("TextureCoordinate", u_tiling=12., v_tiling=6.)}, texture=moss[0])
    up = g.node("ComponentMask", {"": g.node("VertexNormalWS")}, r=False, g=False, b=True, a=False)
    grown = g.times(g.times(g.node("Saturate", {"": up}), g.node("Frac", {"": g.times(g.node("PerInstanceRandom"), 5.3)})), .85)
    cover = g.node("Saturate", {"": g.times(g.times(grown, (base, "G")), 3.4)})
    body = g.node("LinearInterpolate", {"A": g.times((base, "RGB"), g.rgb(1.0, .92, .80)),
                                        "B": g.times((green, "RGB"), g.rgb(*MOSS)), "Alpha": cover})
    g.out(g.times(g.times(body, (paint, "R")), g.node("LinearInterpolate", {"Alpha": wet}, const_a=1., const_b=.60)), "BASE_COLOR")
    g.out((g.node("TextureSample", texture=picture("forest_roots_nor.jpg", bumps=True),
                  sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL), "RGB"), "NORMAL")
    g.out(g.node("LinearInterpolate", {"Alpha": wet}, const_a=.86, const_b=.46), "ROUGHNESS")
    g.out(g.node("LinearInterpolate", {"Alpha": wet}, const_a=.16, const_b=.55), "SPECULAR")
    return g.finish()


def leaves(card, bumps, name="M_GiantLeaves"):
    g = Graph(name, True, .32, root=KIT)
    g.mat.set_editor_property("shading_model", u.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    paint = g.node("VertexColor")
    leaf = g.node("TextureSample", texture=card)
    _, shade = own(g, (.80, .94, .84), (1.18, 1.02, .82), 3.7)
    colour = g.times(g.times(g.times((leaf, "RGB"), paint), g.rgb(.90, .82, .66)), shade)
    g.out(colour, "BASE_COLOR")
    # Sun behind a crown shines through it. Moonlight is too weak to show.
    g.out(g.times(colour, g.rgb(.95, 1.0, .42)), "SUBSURFACE_COLOR")
    g.out((leaf, "A"), "OPACITY_MASK")
    # One rounded mass from far away, single curled leaves from close by.
    g.mat.set_editor_property("tangent_space_normal", False)
    mass = g.node("LinearInterpolate", {"A": g.node("VertexNormalWS"), "B": g.rgb(0, 0, 1)}, const_alpha=.30)
    curl = g.node("TextureSample", texture=bumps, sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    turned = g.node("Transform", {"": g.times((curl, "RGB"), g.rgb(1., 1., 0.))},
                    transform_source_type=u.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_TANGENT,
                    transform_type=u.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    g.out(g.node("Normalize", {"": g.node("Add", {"A": mass, "B": g.times(turned, .85)})}), "NORMAL")
    g.out(.66, "ROUGHNESS")
    g.out(.22, "SPECULAR")
    phase = g.node("DotProduct", {"A": g.node("WorldPosition"), "B": g.rgb(.011, .007, .002)})
    clock = g.node("Multiply", {"A": g.node("Time")}, const_b=1.15)
    wave = g.node("Sine", {"": g.node("Add", {"A": phase, "B": clock})}, period=6.283)
    sway = g.times(g.times(wave, (paint, "A")), g.rgb(5., 2.75, 0.))
    g.out(g.node("Add", {"A": sway, "B": settle(g)[0]}), "WORLD_POSITION_OFFSET")
    return g.finish()


def glow():
    g = Graph("M_GiantGlow", True, root=KIT)
    g.out(g.rgb(.10, .17, .18), "BASE_COLOR")
    g.out(g.rgb(.0022, .0062, .0085), "EMISSIVE_COLOR")
    g.out(.7, "ROUGHNESS")
    return g.finish()


def shaft():
    g = Graph("M_GiantShaft", True, root=KIT)
    g.mat.set_editor_property("shading_model", u.MaterialShadingModel.MSM_UNLIT)
    g.mat.set_editor_property("blend_mode", u.BlendMode.BLEND_ADDITIVE)
    paint = g.node("VertexColor")
    # Fade as the walker reaches a beam, or its sheets would show edge on.
    near = g.node("Saturate", {"": g.node("Divide", {"A": g.node("Subtract", {"A": g.node("PixelDepth")}, const_b=120.)}, const_b=700.)})
    g.out(g.times(g.times(g.rgb(.160, .140, .092), (paint, "A")), near), "EMISSIVE_COLOR")
    return g.finish()


def mist():
    """Low vapour that fades against the ground, and before the walker reaches it."""
    g = Graph("M_GiantMist", True, root=KIT)
    g.mat.set_editor_property("shading_model", u.MaterialShadingModel.MSM_UNLIT)
    g.mat.set_editor_property("blend_mode", u.BlendMode.BLEND_TRANSLUCENT)
    paint = g.node("VertexColor")
    near = g.node("Saturate", {"": g.node("Divide", {"A": g.node("Subtract", {"A": g.node("PixelDepth")}, const_b=170.)}, const_b=600.)})
    place = g.node("ComponentMask", {"": g.node("WorldPosition")}, r=True, g=True, b=False, a=False)
    drift = g.node("Panner", {"Coordinate": g.node("Divide", {"A": place}, const_b=900.)}, speed_x=.011, speed_y=.006)
    cloud = g.node("TextureSample", {"UVs": drift}, texture=texture(TEX + "noise"), sampler_type=g.kind(TEX + "noise"))
    torn = g.node("Add", {"A": g.times((cloud, "R"), 1.1)}, const_b=.35)
    soft = g.node("DepthFade", fade_distance_default=65.)
    body = g.times(g.times(g.times((paint, "A"), near), g.node("Saturate", {"": torn})), soft)
    g.out(g.node("VectorParameter", parameter_name="Tint", default_value=u.LinearColor(.02, .03, .034, 1.)), "EMISSIVE_COLOR")
    g.out(g.times(body, g.node("ScalarParameter", parameter_name="Body", default_value=.6)), "OPACITY")
    return g.finish()


def eyes():
    g = Graph("M_GiantEyes", root=KIT)
    g.mat.set_editor_property("shading_model", u.MaterialShadingModel.MSM_UNLIT)
    g.out(g.rgb(.085, .066, .022), "EMISSIVE_COLOR")
    return g.finish()


def floor(moss):
    """Litter, moss, mud and standing water. Red is shade, green damp, blue water, U moss."""
    g = Graph("M_GiantFloor", False, .34, root=KIT)
    paint = g.node("VertexColor")
    place = g.node("ComponentMask", {"": g.node("WorldPosition")}, r=True, g=True, b=False, a=False)
    uv = g.node("Divide", {"A": place}, const_b=410.)
    wide = g.node("Divide", {"A": place}, const_b=1730.)
    masks, bumps = u.MaterialSamplerType.SAMPLERTYPE_MASKS, u.MaterialSamplerType.SAMPLERTYPE_NORMAL
    def look(picture_, at, kind=None):
        extra = {"sampler_type": kind} if kind else {}
        return g.node("TextureSample", {"UVs": at}, texture=picture_, **extra)
    needles, trodden = skin("forest_litter"), skin("forest_track")
    step = g.node("Divide", {"A": place}, const_b=290.)
    litter, leafy, broad = look(needles[0], uv), look(needles[1], uv, masks), look(needles[1], wide, masks)
    mud, sodden = look(trodden[0], step), look(trodden[1], step, masks)
    # Leaves stay on top of the mud until the soil is really wet.
    height = g.node("Subtract", {"A": g.times((paint, "G"), 2.3), "B": g.times((leafy, "B"), 1.7)})
    damp = g.node("Saturate", {"": height})
    water = g.node("Saturate", {"": g.node("Subtract", {"A": g.times((paint, "B"), 2.6), "B": g.times((sodden, "B"), 1.5)})})
    ground = g.node("LinearInterpolate", {"A": g.times((litter, "RGB"), g.rgb(1.80, 1.72, 1.62)),
                                          "B": g.times((mud, "RGB"), g.rgb(.98, .90, .82)), "Alpha": damp})
    macro = g.node("Add", {"A": g.times((broad, "B"), .80)}, const_b=.55)
    # Moss climbs over the leaves from below, so single leaves still show at its edge.
    thick = g.node("Divide", {"A": place}, const_b=165.)
    lawn = look(moss[0], thick)
    amount = g.node("ComponentMask", {"": g.node("TextureCoordinate")}, r=True, g=False, b=False, a=False)
    bank = g.node("Saturate", {"": g.node("Subtract", {"A": g.times(amount, 2.8), "B": g.times((leafy, "B"), 1.45)})})
    bank = g.times(bank, g.node("OneMinus", {"": water}))
    ground = g.node("LinearInterpolate", {"A": ground, "B": g.node("Add", {"A": g.times((lawn, "RGB"), g.rgb(*MOSS)), "B": fuzz(g, bank)}), "Alpha": bank})
    dark = g.node("LinearInterpolate", {"Alpha": water}, const_a=1., const_b=.30)
    g.out(g.times(g.times(g.times(ground, macro), (paint, "R")), dark), "BASE_COLOR")
    ragged = g.node("Add", {"A": g.times((leafy, "B"), .5)}, const_b=.62)
    g.out(g.times((paint, "A"), ragged), "OPACITY_MASK")
    normal = g.node("LinearInterpolate", {"A": (look(needles[2], uv, bumps), "RGB"),
                                          "B": (look(trodden[2], step, bumps), "RGB"), "Alpha": damp})
    normal = g.node("LinearInterpolate", {"A": normal, "B": (look(moss[1], thick, bumps), "RGB"), "Alpha": bank})
    g.out(g.node("LinearInterpolate", {"A": normal, "B": g.rgb(0., 0., 1.), "Alpha": water}), "NORMAL")
    rough = g.node("LinearInterpolate", {"A": (leafy, "G"), "B": g.times((sodden, "G"), .62), "Alpha": damp})
    rough = g.node("LinearInterpolate", {"A": rough, "Alpha": bank}, const_b=.92)
    g.out(g.node("LinearInterpolate", {"A": rough, "Alpha": water}, const_b=.24), "ROUGHNESS")
    sheen = g.node("LinearInterpolate", {"Alpha": damp}, const_a=.16, const_b=.42)
    # Open sky in a puddle would glow blue under a closed roof of leaves.
    g.out(g.node("LinearInterpolate", {"A": sheen, "Alpha": water}, const_b=.13), "SPECULAR")
    return g.finish()


def stone(moss):
    """The forest's boulders: grey instead of the scan's red clay, moss on top."""
    g = Graph("M_GiantStone", root=KIT)
    scan = "/Game/LightBlade/Import/props/boulder_01/boulder_01/Textures/boulder_01_"
    maps = [u.load_asset(scan + kind) for kind in ("diff_1k", "nor_gl_1k")]
    if not all(maps):
        raise RuntimeError("Boulder scan missing")
    base = g.node("TextureSample", texture=maps[0])
    green = g.node("TextureSample", {"UVs": g.node("TextureCoordinate", u_tiling=4., v_tiling=4.)}, texture=moss[0])
    up = g.node("ComponentMask", {"": g.node("VertexNormalWS")}, r=False, g=False, b=True, a=False)
    ragged = g.node("Subtract", {"A": g.times(up, 2.6), "B": g.times((base, "R"), 2.2)})
    cover = g.times(g.node("Saturate", {"": ragged}), .92)
    grey = g.times((base, "RGB"), g.rgb(.62, .82, .94))
    g.out(g.node("LinearInterpolate", {"A": grey, "B": g.times((green, "RGB"), g.rgb(*MOSS)), "Alpha": cover}), "BASE_COLOR")
    g.out((g.node("TextureSample", texture=maps[1], sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL), "RGB"), "NORMAL")
    g.out(.88, "ROUGHNESS")
    g.out(.22, "SPECULAR")
    return g.finish()


def bring(name):
    pipeline = u.load_asset("/Interchange/Pipelines/DefaultGLTFAssetsPipeline")
    options = pipeline.get_editor_property("mesh_pipeline")
    options.set_editor_property("combine_static_meshes_behavior", u.InterchangeCombineStaticMeshesBehavior.DO_NOT_COMBINE)
    pipeline.get_editor_property("material_pipeline").set_editor_property("import_materials", False)
    stack = u.InterchangePipelineStackOverride()
    stack.add_pipeline(pipeline)
    stack.add_pipeline(u.load_asset("/Interchange/Pipelines/DefaultGLTFPipeline"))
    task = u.AssetImportTask()
    task.filename = str(SOURCE / "models" / (name + ".glb"))
    task.destination_path = ROOT       # the importer adds a folder with the file's name
    task.automated = task.replace_existing = True
    task.save = False                  # the separate detail levels never reach disk
    task.options = stack
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    found = {}
    for path in task.get_editor_property("imported_object_paths"):
        asset = u.load_asset(path)
        if isinstance(asset, u.StaticMesh):
            found[asset.get_name()] = asset
    return found


moss = picture("forest_moss_diff.jpg"), picture("forest_moss_nor.jpg", bumps=True)
materials = {
    "DF_Bark": bark("M_GiantBark", "forest_bark", moss, (.60, .49, .37)),
    "DF_Redwood": bark("M_GiantRedwood", "forest_furrow", moss, (1.15, 1.0, .88)),
    "DF_Moss": cushion(moss),
    "DF_Stone": bark("M_GiantPebble", "forest_rock", moss, (1.7, 1.65, 1.55), .8, .01),
    "DF_Leaves": leaves(picture("forest_leaves.png", True), picture("forest_leaves_nor.png", bumps=True)),
    "DF_Roots": roots(moss),
    "DF_Fir": leaves(picture("forest_fir.png", True), picture("forest_fir_nor.png", bumps=True), "M_GiantFir"),
    "DF_Glow": glow(),
    "DF_Shaft": shaft(),
}
mist(), eyes(), floor(moss), stone(moss)
kit = {}
for pack in ("GiantTrees", "HauntedTrees", "ExtraTrees", "Undergrowth"):
    kit.update(bring(pack))
for needed in (*TREES, *(t + s for t in TREES for s in ("_lod1", "_lod2", "_lod3")), *PLANTS):
    if needed not in kit:
        raise RuntimeError("Import lost " + needed)
for mesh in kit.values():
    for index, slot in enumerate(mesh.get_editor_property("static_materials")):
        mesh.set_material(index, materials[str(slot.material_slot_name)])
    # The project draws without Nanite. See prepare_deepwood.py.
    nanite = mesh.get_editor_property("nanite_settings")
    nanite.set_editor_property("enabled", False)
    meshes.set_nanite_settings(mesh, nanite, True)
for name in (*TREES, *PLANTS):
    mesh = kit[name]
    if name in TREES:
        for level in (1, 2, 3):
            if meshes.set_lod_from_static_mesh(mesh, level, kit[f"{name}_lod{level}"], 0, True) != level:
                raise RuntimeError(f"Could not add level {level} to {name}")
        reach = mesh.get_bounds().sphere_radius / 100.
        sizes = [2.] + [1.78 * reach / d for d in STEPS[name.rstrip("0123456789")]]
        if not meshes.set_lod_screen_sizes(mesh, sizes):
            raise RuntimeError("Could not set detail distances for " + name)
    if not lib.save_loaded_asset(mesh, False):
        raise RuntimeError("Cannot save " + name)
    box = mesh.get_bounding_box()
    u.log("GiantTrees %s: %s triangles, sections %s, slots %d, screen %s, z %.0f to %.0f cm" % (
        mesh.get_path_name(), [mesh.get_num_triangles(i) for i in range(meshes.get_lod_count(mesh))],
        [mesh.get_num_sections(i) for i in range(meshes.get_lod_count(mesh))],
        len(mesh.get_editor_property("static_materials")),
        [round(s, 2) for s in meshes.get_lod_screen_sizes(mesh)], box.min.z, box.max.z))
u.log("GiantTrees kit saved: %d meshes" % (len(TREES) + len(PLANTS)))
