"""One small unlit material for the monsters' eyes in the dark, see Creatures/DBNightEyes.cpp. Close the game first."""
from pathlib import Path
import sys
import unreal as u

sys.path.insert(0, str(Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / "tools"))
from deepwood_graph import Graph

g = Graph("M_NightEyes", root="/Game/LightBlade/Trial")
g.mat.set_editor_property("shading_model", u.MaterialShadingModel.MSM_UNLIT)
glow = g.node("VectorParameter", parameter_name="Glow", default_value=u.LinearColor(.3, .14, .022, 1.))
g.out(glow, "EMISSIVE_COLOR")
g.finish()
u.log("Night eyes: M_NightEyes ready")
