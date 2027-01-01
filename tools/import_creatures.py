"""Import the supplied skeletal meshes and retain their vertex paint in Unreal."""
import sys
from pathlib import Path
import unreal as u
sys.path.insert(0, str(Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / "tools"))
from import_trial import bring, source, root, lib
edit = u.MaterialEditingLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
def painted(part):
    name = "M_Painted_" + part
    if lib.does_asset_exist(root+"/"+name):
        return u.load_asset(root+"/"+name)
    m = tools.create_asset(name, root, u.Material, u.MaterialFactoryNew())
    vertex = edit.create_material_expression(m,u.MaterialExpressionVertexColor,-410,0)
    rough = edit.create_material_expression(m,u.MaterialExpressionConstant,-410,280)
    rough.set_editor_property("r",{"eye":.18,"scale":.32,"wet":.15,"egg":.48,"wing":.62}.get(part,.82))
    edit.connect_material_property(vertex,"",u.MaterialProperty.MP_BASE_COLOR)
    edit.connect_material_property(rough,"",u.MaterialProperty.MP_ROUGHNESS)
    if part in ("eye","rune","glow"):
        edit.connect_material_property(vertex,"",u.MaterialProperty.MP_EMISSIVE_COLOR)
    m.set_editor_property("two_sided",part in ("wing","rag","hair","moss"))
    edit.set_material_usage(m,u.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    edit.recompile_material(m)
    lib.save_loaded_asset(m)
    return m

for model in sorted((Path(source)/"SourceAssets/samples/monsters").glob("*/*.glb")):
    dest = "Boar" if model.stem=="ironhide_boar" else "Creatures/"+model.stem
    mesh = bring(dest, "monsters/"+model.parent.name+"/"+model.stem, u.SkeletalMesh)
    slots = mesh.get_editor_property("materials")
    for slot in slots:
        part = str(slot.material_slot_name).split("_")[-1]
        slot.set_editor_property("material_interface",painted(part))
    mesh.set_editor_property("materials",slots)
    lib.save_loaded_asset(mesh)
    u.log("Painted creature "+mesh.get_path_name())
