"""Enable UE's foliage shader permutation on the game copy of the new fern."""
from pathlib import Path
import unreal

project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
# The project this script belongs to, and not a linked art worktree, where .git is a file.
if project != Path(__file__).resolve().parents[1] or not (project / ".git").is_dir():
    raise RuntimeError("Run only in the game integration project")
name = "LightBlade/ArtExpansion/Forest/Distance/Understory/Understory/Materials/WF_Blade"
file = project / "Content" / (name + ".uasset")
if file.stat().st_nlink != 1:
    raise RuntimeError("Refusing to modify linked art")
material = unreal.load_asset("/Game/" + name)
instances = []
while isinstance(material, unreal.MaterialInstanceConstant):
    instances.append(material)
    material = material.get_editor_property("parent")
if not isinstance(material, unreal.Material):
    raise RuntimeError("Expected the Bracken9 base material")
library = unreal.EditorAssetLibrary
folder = "/Game/" + name.rsplit("/", 1)[0]


def local_copy(asset, label):
    dest = folder + "/" + label
    if library.does_asset_exist(dest):
        return unreal.load_asset(dest)
    return library.duplicate_loaded_asset(asset, dest)


material = local_copy(material, "M_BrackenInstanced")
# This GLB stores the blade gradient in COLOR_0. The Interchange parent
# returned its white baseColorFactor instead. Keep the source variation,
# limiting unpainted vertices to the lightest olive tip colour.
graph = unreal.MaterialEditingLibrary
graph.delete_all_material_expressions(material)
material.set_editor_property("used_with_instanced_static_meshes", True)
material.set_editor_property("two_sided", True)
vertex = graph.create_material_expression(material, unreal.MaterialExpressionVertexColor, -620, 0)
tip = graph.create_material_expression(material, unreal.MaterialExpressionConstant3Vector, -620, 170)
tip.set_editor_property("constant", unreal.LinearColor(.18, .275, .045, 1))
leaf = graph.create_material_expression(material, unreal.MaterialExpressionMin, -320, 0)
rough = graph.create_material_expression(material, unreal.MaterialExpressionConstant, -320, 240)
rough.set_editor_property("r", .83)
if not all((
    graph.connect_material_expressions(vertex, "", leaf, "A"),
    graph.connect_material_expressions(tip, "", leaf, "B"),
    graph.connect_material_property(leaf, "", unreal.MaterialProperty.MP_BASE_COLOR),
    graph.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS),
)):
    raise RuntimeError("Invalid fern shader graph")
graph.recompile_material(material)
if not library.save_loaded_asset(material, only_if_is_dirty=False):
    raise RuntimeError("Could not save fern material")
for index, source in reversed(list(enumerate(instances))):
    instance = local_copy(source, f"MI_BrackenParent{index}") if index else source
    unreal.MaterialEditingLibrary.set_material_instance_parent(instance, material)
    if not library.save_loaded_asset(instance, only_if_is_dirty=False):
        raise RuntimeError("Could not save bracken parent chain")
    material = instance
unreal.log("Bracken instancing enabled")
