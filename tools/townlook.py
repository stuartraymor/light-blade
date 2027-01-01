"""Materials for previews, matching tools/prepare_towns.py in Unreal, plus the preview camera."""
import math, os
import numpy as np
import bpy
from townkit import lut_image

# name: (scan, texture gain follows its own colour this much, roughness scale)
SCANS = {"town_rubble": ("castle_wall_slates", .30, 1.), "town_block": ("medieval_blocks_05", .22, 1.), "town_ashlar": ("medieval_blocks_03", .12, 1.), "town_stone": ("medieval_wall_01", 0., 1.), "town_brick": ("medieval_red_brick", .15, 1.),
         "town_plaster": ("plastered_wall", 0., 1.), "town_wood": ("rough_wood", .4, 1.), "town_slate": ("lb_slate", .2, 1.), "town_shingle": ("roof_slates_02", .1, 1.), "town_thatch": ("reed_roof_03", .3, 1.)}
# Laid courses: how many times the scan repeats per texture unit. Every repeat is slid sideways so no wall shows a pattern.
COURSES = {"town_ashlar": 2., "town_brick": 1.}
PLAIN = {"town_glass": (.10, .3), "town_pane": (.10, .3), "town_iron": (.5, .85), "town_metal": (.34, .9), "town_copper": (.52, .25), "town_shade": (.95, 0.), "town_cloth": (.92, 0.), "town_snow": (.62, 0.), "town_ice": (.12, 0.), "town_flame": (.6, 0.), "town_water": (.05, 0.), "town_dome_glow": (.12, .1)}


# How each surface ages: damp foot, rain streaks, moss where it faces up, pale lichen spots, fallen plaster. prepare_towns.py uses the same numbers.
WEAR = {"town_rubble": (.75, .30, .8, .35, 0.), "town_block": (.75, .35, .8, .35, 0.), "town_ashlar": (.8, .55, .8, .30, 0.), "town_stone": (.6, .45, .9, .40, 0.), "town_brick": (.7, .40, .5, .20, 0.),
        "town_plaster": (.9, .55, 0., 0., 1.), "town_wood": (.55, .35, .35, 0., 0.), "town_slate": (0., .30, .38, .55, 0.), "town_shingle": (0., .30, .38, .55, 0.), "town_thatch": (0., .45, .55, 0., 0.)}
MOSS, LICHEN, LATHE = (.052, .066, .020), (.30, .29, .21), (.150, .105, .070)


def wear(N, L, colour, how, tex):
    """The ageing, as Blender nodes. x + y across, height up, in metres."""
    damp, rain, moss, lichen, bare = how
    def m(op, a, b=None, c=None):
        n = N.new("ShaderNodeMath"); n.operation = op
        for i, v in enumerate((a, b, c)):
            if v is None: continue
            if isinstance(v, (int, float)): n.inputs[i].default_value = v
            else: L.new(v, n.inputs[i])
        return n.outputs[0]
    sat = lambda v: m("MINIMUM", m("MAXIMUM", v, 0.), 1.)
    def mix(a, b, t):
        n = N.new("ShaderNodeMix"); n.data_type = "RGBA"; L.new(t, n.inputs[0]); L.new(a, n.inputs[6])
        if isinstance(b, tuple): n.inputs[7].default_value = (*b, 1)
        else: L.new(b, n.inputs[7])
        return n.outputs[2]
    def dark(a, k): n = N.new("ShaderNodeMix"); n.data_type = "RGBA"; n.blend_type = "MULTIPLY"; n.inputs[0].default_value = 1; L.new(a, n.inputs[6]); n.inputs[7].default_value = (*k, 1); return n.outputs[2]
    g = N.new("ShaderNodeNewGeometry"); p = N.new("ShaderNodeSeparateXYZ"); L.new(g.outputs["Position"], p.inputs[0]); q = N.new("ShaderNodeSeparateXYZ"); L.new(g.outputs["True Normal"], q.inputs[0]); o = N.new("ShaderNodeTexCoord"); h = N.new("ShaderNodeSeparateXYZ"); L.new(o.outputs["Object"], h.inputs[0])
    across = m("ADD", p.outputs[0], m("MULTIPLY", p.outputs[1], .87))
    def look(w, t):
        c = N.new("ShaderNodeCombineXYZ"); L.new(m("DIVIDE", across, w), c.inputs[0]); L.new(m("DIVIDE", p.outputs[2], t), c.inputs[1]); i = N.new("ShaderNodeTexImage"); i.image = bpy.data.images.load(f"{tex}/T_TownWear.png", check_existing=True); i.image.colorspace_settings.name = "Non-Color"; L.new(c.outputs[0], i.inputs[0]); s = N.new("ShaderNodeSeparateColor"); L.new(i.outputs[0], s.inputs[0]); return s.outputs
    wide, near = look(13., 13.), look(5.2, 5.2)
    cloud = m("ADD", m("MULTIPLY", wide[0], .6), m("MULTIPLY", near[0], .4))
    if bare:                                                              # brick shows where the plaster has fallen
        c = N.new("ShaderNodeCombineXYZ"); L.new(m("DIVIDE", across, 2.), c.inputs[0]); L.new(m("DIVIDE", p.outputs[2], 2.), c.inputs[1]); i = N.new("ShaderNodeTexImage"); i.image = bpy.data.images.load(f"{tex}/medieval_red_brick_diff.jpg", check_existing=True); L.new(c.outputs[0], i.inputs[0])
        colour = mix(colour, dark(i.outputs[0], (1.05, 1.0, .92)), sat(m("MULTIPLY", m("SUBTRACT", m("ADD", m("MULTIPLY", near[0], .94), m("MULTIPLY", near[2], .06)), .87), 16.)))
    colour = mix(colour, dark(colour, (.52, .47, .40)), m("MULTIPLY", sat(m("MULTIPLY", m("SUBTRACT", m("MULTIPLY", near[1], m("ADD", wide[0], .55)), .52), 1.5)), rain))
    if damp: colour = mix(colour, dark(colour, (.42, .43, .30)), m("MULTIPLY", sat(m("SUBTRACT", m("ADD", cloud, .75), m("MULTIPLY", h.outputs[2], .85))), damp))
    up = sat(m("MULTIPLY", m("SUBTRACT", q.outputs[2], .12), 3.))
    if lichen: colour = mix(colour, LICHEN, m("MULTIPLY", m("MULTIPLY", sat(m("MULTIPLY", m("SUBTRACT", near[2], .86), 12.)), sat(m("MULTIPLY", m("SUBTRACT", wide[0], .35), 2.5))), lichen))
    if moss: colour = mix(colour, MOSS, m("MULTIPLY", m("MULTIPLY", sat(m("MULTIPLY", m("SUBTRACT", m("ADD", m("MULTIPLY", cloud, .75), m("MULTIPLY", near[2], .3)), .56), 4.)), up), moss))
    return colour


def gains(path, own):
    """What to multiply a scan by so that its average becomes 1, keeping some of its own hue."""
    from PIL import Image
    a = np.asarray(Image.open(path).convert("RGB").resize((256, 256)), float) / 255
    if "reed_roof" in path: a = a[70:]
    m = (np.where(a <= .04045, a / 12.92, ((a + .055) / 1.055) ** 2.4)).reshape(-1, 3).mean(0); y = m.mean()
    return 1 / (m * (1 - own) + y * own)


def materials(tex, night=False):
    import os; table = f"/tmp/T_TownTint_{os.getpid()}.png"; lut_image(table); out = {}
    def tint(N, L):
        u = N.new("ShaderNodeUVMap"); u.uv_map = "Tint"; t = N.new("ShaderNodeTexImage"); t.image = bpy.data.images.load(table, check_existing=True); t.interpolation = "Closest"; L.new(u.outputs[0], t.inputs[0]); return t.outputs[0]
    def times(N, L, a, b):
        m = N.new("ShaderNodeMix"); m.data_type = "RGBA"; m.blend_type = "MULTIPLY"; m.inputs[0].default_value = 1; m.clamp_result = False; L.new(a, m.inputs[6])
        if isinstance(b, tuple): m.inputs[7].default_value = b
        else: L.new(b, m.inputs[7])
        return m.outputs[2]
    for name, (scan, own, rough) in SCANS.items():
        m = bpy.data.materials.new(name); m.use_nodes = True; N, L = m.node_tree.nodes, m.node_tree.links; B = N["Principled BSDF"]; base = f"{tex}/{scan}"
        def img(s):
            t = N.new("ShaderNodeTexImage"); t.image = bpy.data.images.load(f"{base}_{s}.jpg", check_existing=True)
            if s != "diff": t.image.colorspace_settings.name = "Non-Color"
            uv = N.new("ShaderNodeUVMap"); uv.uv_map = "UVMap"
            if scan == "reed_roof_03":                                    # use the reed below the ridge rolls only
                x = N.new("ShaderNodeSeparateXYZ"); L.new(uv.outputs[0], x.inputs[0]); p = N.new("ShaderNodeMath"); p.operation = "PINGPONG"; p.inputs[1].default_value = .72; L.new(x.outputs[1], p.inputs[0]); c = N.new("ShaderNodeCombineXYZ"); L.new(x.outputs[0], c.inputs[0]); L.new(p.outputs[0], c.inputs[1]); L.new(c.outputs[0], t.inputs[0])
            elif name in COURSES:
                k = COURSES[name]; x = N.new("ShaderNodeSeparateXYZ"); L.new(uv.outputs[0], x.inputs[0])
                def m2(op, a, b=0., c=0.):
                    q = N.new("ShaderNodeMath"); q.operation = op
                    for i, v in enumerate((a, b, c)):
                        if isinstance(v, float): q.inputs[i].default_value = v
                        else: L.new(v, q.inputs[i])
                    return q.outputs[0]
                v = m2("MULTIPLY", x.outputs[1], k); c = N.new("ShaderNodeCombineXYZ"); L.new(m2("MULTIPLY_ADD", x.outputs[0], k, m2("MULTIPLY", m2("FLOOR", v), .382)), c.inputs[0]); L.new(v, c.inputs[1]); L.new(c.outputs[0], t.inputs[0])
            else: L.new(uv.outputs[0], t.inputs[0])
            return t.outputs[0]
        L.new(wear(N, L, times(N, L, times(N, L, img("diff"), tint(N, L)), (*gains(f"{base}_diff.jpg", own), 1)), WEAR[name], tex), B.inputs["Base Color"])
        s = N.new("ShaderNodeSeparateColor"); L.new(img("arm"), s.inputs[0]); L.new(s.outputs[1], B.inputs["Roughness"]); n = N.new("ShaderNodeNormalMap"); L.new(img("nor_gl"), n.inputs[1]); L.new(n.outputs[0], B.inputs["Normal"]); out[name] = m
    for name, (rough, metal) in PLAIN.items():
        m = bpy.data.materials.new(name); m.use_nodes = True; N, L = m.node_tree.nodes, m.node_tree.links; B = N["Principled BSDF"]; c = tint(N, L); L.new(c, B.inputs["Base Color"]); B.inputs["Roughness"].default_value = rough; B.inputs["Metallic"].default_value = metal
        if name == "town_flame" or name == "town_dome_glow" or (night and name == "town_glass"):
            if name == "town_glass": B.inputs["Emission Color"].default_value = (1, .40, .09, 1)
            else: L.new(c, B.inputs["Emission Color"])
            B.inputs["Emission Strength"].default_value = {"town_flame": 9., "town_dome_glow": 2.5 if night else .7, "town_glass": 1.5}[name]
        if name == "town_snow":
            uv = N.new("ShaderNodeUVMap"); uv.uv_map = "UVMap"
            for s in ("diff", "nor_gl"):
                t = N.new("ShaderNodeTexImage"); t.image = bpy.data.images.load(f"{tex}/snow_02_{s}.jpg", check_existing=True); L.new(uv.outputs[0], t.inputs[0])
                if s == "diff": L.new(times(N, L, times(N, L, t.outputs[0], c), (*gains(f"{tex}/snow_02_diff.jpg", 1.), 1)), B.inputs["Base Color"])
                else: t.image.colorspace_settings.name = "Non-Color"; n = N.new("ShaderNodeNormalMap"); L.new(t.outputs[0], n.inputs[1]); L.new(n.outputs[0], B.inputs["Normal"])
        out[name] = m
    m = bpy.data.materials.new("town_leaf"); m.use_nodes = True; N, L = m.node_tree.nodes, m.node_tree.links; B = N["Principled BSDF"]; t = N.new("ShaderNodeTexImage"); t.image = bpy.data.images.load(f"{tex}/card_leaf.png"); u = N.new("ShaderNodeUVMap"); u.uv_map = "UVMap"; L.new(u.outputs[0], t.inputs[0]); L.new(t.outputs[1], B.inputs["Alpha"]); L.new(times(N, L, times(N, L, t.outputs[0], tint(N, L)), (7., 5., 11., 1)), B.inputs["Base Color"]); B.inputs["Roughness"].default_value = .7; out["town_leaf"] = m
    return out


def ground(tex, z=0., size=200., scan="cobblestone_floor_08", scale=3., tint=(1, 1, 1)):
    bpy.ops.mesh.primitive_plane_add(size=size, location=(0, 0, z)); o = bpy.context.object; m = bpy.data.materials.new("g"); m.use_nodes = True; N, L = m.node_tree.nodes, m.node_tree.links
    c = N.new("ShaderNodeTexCoord"); s = N.new("ShaderNodeMapping"); s.inputs[3].default_value = (1 / scale,) * 3; L.new(c.outputs[3], s.inputs[0]); t = N.new("ShaderNodeTexImage"); t.image = bpy.data.images.load(f"{tex}/{scan}_diff.jpg"); L.new(s.outputs[0], t.inputs[0]); x = N.new("ShaderNodeMix"); x.data_type = "RGBA"; x.blend_type = "MULTIPLY"; x.inputs[0].default_value = 1; x.inputs[7].default_value = (*tint, 1); L.new(t.outputs[0], x.inputs[6]); L.new(x.outputs[2], N["Principled BSDF"].inputs[0]); N["Principled BSDF"].inputs["Roughness"].default_value = .85; o.data.materials.append(m); return o


def shoot(path, eye, target, lens=35, size=(1200, 675), samples=24, sun=(50, 0, 38), power=4.2, sky=(.42, .55, .75), sky_power=.8, sun_colour=(1, .90, .76), exposure=0.):
    from mathutils import Vector
    S = bpy.context.scene; S.render.engine = "CYCLES"; S.cycles.samples = samples; S.cycles.use_denoising = True; S.cycles.max_bounces = 4; S.render.resolution_x, S.render.resolution_y = size; S.render.filepath = path; S.render.image_settings.file_format = "JPEG"
    S.view_settings.view_transform = "AgX"; S.view_settings.look = "AgX - Medium High Contrast"; S.view_settings.exposure = exposure
    w = S.world or bpy.data.worlds.new("w"); S.world = w; w.use_nodes = True; b = w.node_tree.nodes["Background"]; b.inputs[0].default_value = (*sky, 1); b.inputs[1].default_value = sky_power
    if "Sun" not in bpy.data.objects:
        bpy.context.collection.objects.link(bpy.data.objects.new("Sun", bpy.data.lights.new("Sun", "SUN"))); bpy.context.collection.objects.link(bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam")))
    s = bpy.data.objects["Sun"]; s.data.energy = power; s.data.angle = .01; s.data.color = sun_colour; s.rotation_euler = [math.radians(a) for a in sun]
    c = bpy.data.objects["Cam"]; c.data.clip_end = 5000; c.data.lens = lens; c.location = eye; c.rotation_euler = (Vector(target) - Vector(eye)).to_track_quat("-Z", "Y").to_euler(); S.camera = c
    bpy.ops.render.render(write_still=True)
