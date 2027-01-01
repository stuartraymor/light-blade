"""Give the first town kit's plain-colour parts a simple material of their own.
Fruit, meat, hoops and torch posts have a colour but no texture. On the importer's general
material they drew pure black. The colours stay in each part's own settings."""
from pathlib import Path
import sys
import unreal as u

sys.path.insert(0, str(Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / "tools"))
from deepwood_graph import Graph, edit, lib

KIT = "/Game/LightBlade/Trial/Town"
g = Graph("M_PlainGoods", root=KIT)
colour = g.node("VectorParameter", parameter_name="BaseColorFactor", default_value=u.LinearColor(.3, .3, .3, 1))
# A little unevenness, so a heap of fruit does not read as one flat lump.
spots = g.node("Noise", {"": g.node("WorldPosition")}, scale=.09, levels=2, output_min=.72, output_max=1.25)
g.out(g.times((colour, ""), spots), "BASE_COLOR")
g.out(g.node("ScalarParameter", parameter_name="MetallicFactor", default_value=0.), "METALLIC")
g.out(g.node("ScalarParameter", parameter_name="RoughnessFactor", default_value=.7), "ROUGHNESS")
plain = g.finish()

done = []
for path in lib.list_assets(KIT, True, False):
    mat = u.load_asset(path) if "/Materials/" in path else None
    if not isinstance(mat, u.MaterialInstanceConstant):
        continue
    vectors = {str(p.parameter_info.name): p.parameter_value for p in mat.get_editor_property("vector_parameter_values")}
    if mat.get_base_material().get_name() not in ("M_Default", "M_PlainGoods"):
        continue  # glass, leaves and flames keep theirs
    if mat.get_editor_property("texture_parameter_values") or "BaseColorFactor" not in vectors or "EmissiveFactor" in vectors:
        continue
    edit.set_material_instance_parent(mat, plain)
    if mat.get_name() == "lb_iron":  # forged iron: dark, but not a mirror with nothing to show
        edit.set_material_instance_vector_parameter_value(mat, "BaseColorFactor", u.LinearColor(.14, .13, .125, 1))
        edit.set_material_instance_scalar_parameter_value(mat, "MetallicFactor", .45)
        edit.set_material_instance_scalar_parameter_value(mat, "RoughnessFactor", .55)
    edit.update_material_instance(mat)
    if not lib.save_loaded_asset(mat, False):
        raise RuntimeError("Cannot save " + path)
    done.append(path.split(".")[0].replace(KIT + "/", ""))
u.log(f"Plain goods ready: {len(done)} materials {done}")
if not done:
    raise RuntimeError("No plain materials found")
