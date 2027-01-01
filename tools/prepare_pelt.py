"""Build mip-filtered coat density masks for the pasture meshes."""
import math
from pathlib import Path
import random
import struct
import zlib

import unreal as u

folder = "/Game/LightBlade/World"
lib = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
edit = u.MaterialEditingLibrary


def density_masks():
    # Periodic, warped noise at the scales of strands, locks and clumps.
    rng = random.Random(85239)
    side = 512
    field = [rng.uniform(-1., 1.) for _ in range(side**2)]

    def noise(x, y, w, h):
        x, y = x*w, y*h
        i, j = math.floor(x), math.floor(y)
        a, b = x-i, y-j
        i0, i1 = i%w, (i+1)%w
        j0, j1 = (j%h)*side, ((j+1)%h)*side
        return ((1.-a)*field[j0+i0]+a*field[j0+i1])*(1.-b) + ((1.-a)*field[j1+i0]+a*field[j1+i1])*b

    buf = bytearray()
    for j in range(side):
        buf.append(0)
        for i in range(side):
            x, y = i/side, j/side
            clump = noise(x, y, 9, 11)
            v = y+.012*clump+.003*noise(x, y, 23, 27)
            lock = noise(x, v, 16, 61)
            hair = noise(x, v, 45, 392)
            wool = noise(x+.011*lock, v, 38, 38)
            nap = noise(x, v+.012*wool, 193, 181)
            buf.extend((126+int(27*clump+41*lock+57*hair),
                        126+int(27*clump+54*wool+44*nap), 126+int(62*hair+62*nap)))

    def block(tag, data):
        return struct.pack(">I", len(data))+tag+data+struct.pack(">I", zlib.crc32(tag+data))

    header = struct.pack(">2I5B", side, side, 8, 2, 0, 0, 0)
    path = Path(u.Paths.project_saved_dir()).resolve()/"T_CoatDensity.png"
    path.write_bytes(b"\x89PNG\r\n\x1a\n"+block(b"IHDR", header)+block(b"IDAT", zlib.compress(buf))+block(b"IEND", b""))
    task = u.AssetImportTask()
    for prop, value in dict(filename=str(path), destination_path=folder, automated=True,
                            replace_existing=True, save=False).items():
        task.set_editor_property(prop, value)
    tools.import_asset_tasks([task])
    tex = u.load_asset(folder+"/T_CoatDensity")
    assert tex
    tex.set_editor_property("srgb", False)
    tex.set_editor_property("compression_settings", u.TextureCompressionSettings.TC_MASKS)
    assert lib.save_loaded_asset(tex, False)
    return tex


def node(kind, x, y, **args):
    n = edit.create_material_expression(mat, getattr(u, "MaterialExpression"+kind), x, y)
    for key, value in args.items():
        n.set_editor_property(key, value)
    return n


def link(a, b, pin, channel=""):
    assert edit.connect_material_expressions(a, channel, b, pin)


def out(n, pin):
    assert edit.connect_material_property(n, "", getattr(u.MaterialProperty, "MP_"+pin))


mask = density_masks()
for name, channel in (("M_FieldFur", "R"), ("M_FieldFleece", "G")):
    if lib.does_asset_exist(folder+"/"+name):
        mat = u.load_asset(folder+"/"+name)
        edit.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(name, folder, u.Material, u.MaterialFactoryNew())
    mat.set_editor_property("two_sided", True)
    sample = node("TextureSample", -1080, 0, texture=mask, sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
    locks = node("LinearInterpolate", -760, 0, const_a=.15, const_b=1.67)
    link(sample, locks, "Alpha", channel)
    dye = node("Multiply", -500, 0)
    link(locks, dye, "A")
    link(node("VertexColor", -750, -210), dye, "B")
    edge = node("Fresnel", -810, 460, exponent=3.6, base_reflect_fraction=0.)
    pile = node("LinearInterpolate", -520, 420, const_a=.84, const_b=1.52)
    link(edge, pile, "Alpha")
    coat = node("Multiply", -235, 0)
    link(dye, coat, "A")
    link(pile, coat, "B")
    out(coat, "BASE_COLOR")
    rough = node("LinearInterpolate", -230, 240, const_a=.69, const_b=.99)
    link(sample, rough, "Alpha", "B")
    out(rough, "ROUGHNESS")
    out(node("Constant", -210, 480, r=.21), "SPECULAR")
    edit.recompile_material(mat)
    assert lib.save_loaded_asset(mat, False)
