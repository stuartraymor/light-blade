"""Material graph helper shared by the deep-forest importers (Unreal Python)."""
import unreal as u

ROOT = "/Game/LightBlade/World/Deepwood"
lib = u.EditorAssetLibrary
edit = u.MaterialEditingLibrary


class Graph:
    """Small helper so a missing pin fails the build instead of shipping grey."""

    def __init__(self, name, two_sided=False, masked=None, root=ROOT):
        path = f"{root}/{name}"
        if lib.does_asset_exist(path):
            self.mat = u.load_asset(path)
            edit.delete_all_material_expressions(self.mat)
        else:
            self.mat = u.AssetToolsHelpers.get_asset_tools().create_asset(name, root, u.Material, u.MaterialFactoryNew())
        self.mat.set_editor_property("two_sided", two_sided)
        if masked:
            self.mat.set_editor_property("blend_mode", u.BlendMode.BLEND_MASKED)
            self.mat.set_editor_property("opacity_mask_clip_value", masked)
        self.at = 0

    def node(self, kind, inputs=None, /, **props):
        self.at += 1
        expr = edit.create_material_expression(self.mat, getattr(u, "MaterialExpression" + kind),
                                               -2400 + 260 * (self.at % 8), 210 * (self.at // 8))
        for key, value in props.items():
            expr.set_editor_property(key, value)
        for pin, source in (inputs or {}).items():
            expr_in, channel = source if isinstance(source, tuple) else (source, "")
            if not edit.connect_material_expressions(expr_in, channel, expr, pin):
                raise RuntimeError(f"{self.mat.get_name()}: cannot connect {kind}.{pin}")
        return expr

    def kind(self, path):
        """The sampler that suits a texture's own compression."""
        s, c = u.MaterialSamplerType, texture(path).get_editor_property("compression_settings")
        t = u.TextureCompressionSettings
        if c == t.TC_MASKS:
            return s.SAMPLERTYPE_MASKS
        if c == t.TC_GRAYSCALE:
            return s.SAMPLERTYPE_GRAYSCALE if texture(path).get_editor_property("srgb") else s.SAMPLERTYPE_LINEAR_GRAYSCALE
        return s.SAMPLERTYPE_COLOR if texture(path).get_editor_property("srgb") else s.SAMPLERTYPE_LINEAR_COLOR

    def rgb(self, r, g, b):
        return self.node("Constant3Vector", constant=u.LinearColor(r, g, b, 1.))

    def times(self, a, b):
        return self.node("Multiply", {"A": a}, const_b=b) if isinstance(b, float) else self.node("Multiply", {"A": a, "B": b})

    def out(self, source, pin):
        expr, channel = source if isinstance(source, tuple) else (source, "")
        if isinstance(expr, float):
            expr = self.node("Constant", r=expr)
        if not edit.connect_material_property(expr, channel, getattr(u.MaterialProperty, "MP_" + pin)):
            raise RuntimeError(f"{self.mat.get_name()}: cannot connect {pin}")

    def soft_normal(self, up):
        """Light thin leaves as one rounded mass. Stops single cards flashing pale."""
        self.mat.set_editor_property("tangent_space_normal", False)
        blend = self.node("LinearInterpolate", {"A": self.node("VertexNormalWS"), "B": self.rgb(0, 0, 1)}, const_alpha=up)
        self.out(self.node("Normalize", {"": blend}), "NORMAL")

    def sway(self, paint, amount):
        where = self.node("WorldPosition")
        phase = self.node("DotProduct", {"A": where, "B": self.rgb(.011, .007, .002)})
        clock = self.node("Multiply", {"A": self.node("Time")}, const_b=1.15)
        wave = self.node("Sine", {"": self.node("Add", {"A": phase, "B": clock})}, period=6.283)
        self.out(self.times(self.times(wave, (paint, "A")), self.rgb(amount, amount * .55, 0)), "WORLD_POSITION_OFFSET")

    def finish(self):
        self.mat.set_editor_property("used_with_instanced_static_meshes", True)
        edit.recompile_material(self.mat)
        if not lib.save_loaded_asset(self.mat, False):
            raise RuntimeError("Cannot save " + self.mat.get_name())
        return self.mat


def texture(path):
    found = u.load_asset(path)
    if not found:
        raise RuntimeError("Missing texture " + path)
    return found
