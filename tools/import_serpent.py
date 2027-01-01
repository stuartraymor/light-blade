"""Import the full Rootcoil rig, preserving the supplied vertex colours."""
import sys
from pathlib import Path
import unreal as u
sys.path.insert(0,str(Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/"tools"))
from import_trial import bring
rig=bring("Serpent","rootcoil-serpent/rootcoil_serpent",u.SkeletalMesh)
u.log("Serpent rig "+rig.get_path_name()+" "+str([str(s.material_slot_name) for s in rig.get_editor_property("materials")]))
