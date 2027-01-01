"""Import the painted effect sheets and build their one shared material.

Run through build-magic.bat with no other project editor open. Source is
SourceAssets/Magic/T_FX_*.png (painted by make_fx_textures.py). Only assets
under /Game/LightBlade/FX are written.
"""
from pathlib import Path
import unreal as u

ROOT = "/Game/LightBlade/FX"
SOURCE = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / "SourceAssets/Magic"
SHEETS = ("Shell", "Fire", "Water", "Arcane", "Lightning", "Ice", "Light", "Runes", "Seals", "Sprites")
lib = u.EditorAssetLibrary
edit = u.MaterialEditingLibrary
tools = u.AssetToolsHelpers.get_asset_tools()


def sheet(name):
    task = u.AssetImportTask()
    task.filename = str(SOURCE / f"T_FX_{name}.png")
    task.destination_path = ROOT
    task.automated = task.save = task.replace_existing = True
    tools.import_asset_tasks([task])
    tex = u.load_asset(f"{ROOT}/T_FX_{name}")
    if not tex:
        raise RuntimeError("Import lost T_FX_" + name)
    tex.set_editor_property("srgb", True)
    tex.set_editor_property("compression_settings", u.TextureCompressionSettings.TC_BC7)
    tex.set_editor_property("address_x", u.TextureAddress.TA_WRAP if name not in ("Seals", "Sprites") else u.TextureAddress.TA_CLAMP)
    tex.set_editor_property("address_y", u.TextureAddress.TA_WRAP if name == "Shell" else u.TextureAddress.TA_CLAMP)
    # Effects appear for a fraction of a second. Never show a blurred first frame.
    tex.set_editor_property("never_stream", True)
    lib.save_loaded_asset(tex, False)
    return tex


def fresh(name, kind, factory):
    path = f"{ROOT}/{name}"
    return u.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name, ROOT, kind, factory)


def paint(default):
    """Painted colour x vertex tint. UV1 = strength, cover. UV2.x = wear."""
    mat = fresh("M_FX", u.Material, u.MaterialFactoryNew())
    edit.delete_all_material_expressions(mat)
    mat.set_editor_property("shading_model", u.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("blend_mode", u.BlendMode.BLEND_ALPHA_COMPOSITE)
    mat.set_editor_property("two_sided", True)
    for prop, value in (("use_translucency_vertex_fog", False), ("enable_responsive_aa", True)):
        try:
            mat.set_editor_property(prop, value)
        except Exception as problem:
            u.log_warning(f"M_FX: {prop}: {problem}")
    at = [0]

    def node(kind, inputs=None, **props):
        at[0] += 1
        expr = edit.create_material_expression(mat, getattr(u, "MaterialExpression" + kind), -1900 + 240 * (at[0] % 8), 200 * (at[0] // 8))
        for key, value in props.items():
            expr.set_editor_property(key, value)
        for pin, source in (inputs or {}).items():
            origin, channel = source if isinstance(source, tuple) else (source, "")
            if not any(edit.connect_material_expressions(origin, channel, expr, p) for p in pin.split("|")):
                raise RuntimeError(f"M_FX: cannot connect {kind}.{pin}")
        return expr

    tex = node("TextureSampleParameter2D", parameter_name="Sheet", texture=default)
    tint = node("VertexColor")
    mix = node("TextureCoordinate", coordinate_index=1)
    strength = node("ComponentMask", {"": mix}, r=True, g=False, b=False, a=False)
    cover = node("ComponentMask", {"": mix}, r=False, g=True, b=False, a=False)
    wear = node("ComponentMask", {"": node("TextureCoordinate", coordinate_index=2)}, r=True, g=False, b=False, a=False)
    kept = node("Divide", {"A": node("Subtract", {"A": (tex, "A"), "B": wear}), "B": node("Subtract", {"B": wear}, const_a=1.001)})
    shape = node("Multiply", {"A": node("Saturate", {"": kept}), "B": (tint, "A")})
    # Melt into the ground and into bodies instead of ending on a hard line.
    soft = node("DepthFade", {"InOpacity|Opacity": shape}, fade_distance_default=9.)
    colour = node("Multiply", {"A": (tex, "RGB"), "B": tint})
    light = node("Multiply", {"A": node("Multiply", {"A": colour, "B": strength}), "B": soft})
    hide = node("Saturate", {"": node("Multiply", {"A": soft, "B": cover})})
    for value, pin in ((light, "EMISSIVE_COLOR"), (hide, "OPACITY")):
        if not edit.connect_material_property(value, "", getattr(u.MaterialProperty, "MP_" + pin)):
            raise RuntimeError("M_FX: cannot connect " + pin)
    edit.recompile_material(mat)
    if not lib.save_loaded_asset(mat, False):
        raise RuntimeError("Cannot save M_FX")
    return mat


textures = {name: sheet(name) for name in SHEETS}
parent = paint(textures["Light"])
for name, tex in textures.items():
    inst = fresh("MI_FX_" + name, u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew())
    edit.set_material_instance_parent(inst, parent)
    edit.set_material_instance_texture_parameter_value(inst, "Sheet", tex)
    if edit.get_material_instance_texture_parameter_value(inst, "Sheet") != tex or not lib.save_loaded_asset(inst, False):
        raise RuntimeError("Could not finish MI_FX_" + name)
u.log(f"Light Blade magic: {len(SHEETS)} sheets and M_FX ready")
