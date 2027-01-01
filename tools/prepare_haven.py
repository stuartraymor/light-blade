"""Import the new Hearthhaven square and make its four extra materials. Run through build-haven.bat with Unreal closed.

Sources: SourceAssets/HavenSquare/*.glb. Writes /Game/LightBlade/Towns/Haven, and M_town_sett, M_town_earth,
M_town_grass, M_town_wax next to the towns' own materials, which it only reads. Needs build-towns.bat to have run.
Finished pieces are kept; -FreshHaven imports every piece again.
"""
from pathlib import Path
import unreal as u

HERE = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
# The importer and material helpers are the ones of the towns; only the work at the end of that script is left out.
code, _, rest = (HERE / "tools/prepare_towns.py").read_text(encoding="utf-8").partition("\ntable = picture(")
if not rest:
    raise RuntimeError("tools/prepare_towns.py has changed: no line starts with 'table = picture('")
T = {"__name__": "towns", "__file__": str(HERE / "tools/prepare_towns.py")}
exec(compile(code, "prepare_towns.py", "exec"), T)
Graph, lib, texture, tint, plain = T["Graph"], T["lib"], T["texture"], T["tint"], T["plain"]
TOWN = T["ROOT"]
T["table"] = texture(TOWN + "/Textures/T_TownTint")
T["ageing"] = ageing = texture(TOWN + "/Textures/T_TownWear")


def broad(g, metres):
    """Slow change over the whole square, so no two stretches of ground match. 0 to 1."""
    place = g.node("ComponentMask", {"": g.node("WorldPosition")}, r=True, g=True, b=False, a=False)
    return (g.node("TextureSample", {"UVs": g.times(place, .01 / metres)}, texture=ageing, sampler_type=g.kind(TOWN + "/Textures/T_TownWear")), "R")


def ground(name, scan, gain, rough, dark, light):
    """Scan times the piece's own colour, darker and glossier where the damp lies."""
    g = Graph("M_" + name, root=TOWN + "/Materials")
    uv = g.node("TextureCoordinate")
    look = lambda end, kind=None: g.node("TextureSample", {"UVs": uv}, texture=texture(scan + end), sampler_type=kind or g.kind(scan + end))
    dry = T["custom"](g, "Dry", "return saturate((A * .6 + B * .4 - .28) * 2.2);", 1, {"A": broad(g, 11.), "B": broad(g, 3.1)})
    shade = g.node("LinearInterpolate", {"Alpha": dry}, const_a=dark, const_b=light)
    g.out(g.times(g.times(g.times((look("_diff"), "RGB"), tint(g)), g.rgb(*gain)), shade), "BASE_COLOR")
    gloss = g.node("LinearInterpolate", {"Alpha": dry}, const_a=rough[0], const_b=rough[1])
    if lib.does_asset_exist(scan + "_arm"):
        arm = look("_arm")
        g.out(g.times((arm, "G"), gloss), "ROUGHNESS")
        g.out((arm, "R"), "AMBIENT_OCCLUSION")
    else:
        g.out(gloss, "ROUGHNESS")
    g.out((look("_nor_gl", u.MaterialSamplerType.SAMPLERTYPE_NORMAL), "RGB"), "NORMAL")
    g.out(.34, "SPECULAR")
    return g.finish()


def blades():
    g = Graph("M_town_grass", True, root=TOWN + "/Materials")
    g.out(tint(g), "BASE_COLOR")
    g.out(.78, "ROUGHNESS")
    g.out(.18, "SPECULAR")
    g.soft_normal(.7)                                                      # thin blades shade as one soft tuft
    return g.finish()


def timber():
    """Old oak gone grey: most of the scan's orange is taken out, then rain streaks and a damp foot as on the other walls."""
    g = Graph("M_town_oak", root=TOWN + "/Materials")
    scan, uv = OWN + "rough_wood", g.node("TextureCoordinate")
    look = lambda end, kind=None: g.node("TextureSample", {"UVs": uv}, texture=texture(scan + end), sampler_type=kind or g.kind(scan + end))
    grey = g.node("Desaturation", {"": (look("_diff"), "RGB"), "Fraction": g.node("Constant", r=.72)})
    colour = g.times(g.times(grey, tint(g)), g.rgb(8.2, 8.0, 7.8))
    g.out(T["wear"](g, colour, (.45, .30, .25, .12, 0.)), "BASE_COLOR")
    arm = look("_arm")
    g.out((arm, "G"), "ROUGHNESS")
    g.out((arm, "R"), "AMBIENT_OCCLUSION")
    g.out((look("_nor_gl", u.MaterialSamplerType.SAMPLERTYPE_NORMAL), "RGB"), "NORMAL")
    g.out(.2, "SPECULAR")
    return g.finish()


def hillside(name, scan, gain):
    """Grass or rock of the hill behind the town: the scan, laid twice so that no pattern shows from the square."""
    g = Graph("M_" + name, root=TOWN + "/Materials")
    uv = g.node("TextureCoordinate")
    look = lambda end, size, kind=None: (g.node("TextureSample", {"UVs": g.times(uv, size)}, texture=texture(scan + end), sampler_type=kind or g.kind(scan + end)), "RGB")
    both = g.node("LinearInterpolate", {"A": look("_diff", 1.), "B": look("_diff", .17)}, const_alpha=.5)
    g.out(g.times(g.times(both, tint(g)), g.rgb(*gain)), "BASE_COLOR")
    if lib.does_asset_exist(scan + "_nor_gl"):
        g.out(look("_nor_gl", 1., u.MaterialSamplerType.SAMPLERTYPE_NORMAL), "NORMAL")
    g.out(.9, "ROUGHNESS")
    g.out(.15, "SPECULAR")
    return g.finish()


OWN, TEX = T["OWN"], T["TEX"]
made = {
    "town_sett": ground("town_sett", OWN + "medieval_wall_01", (1.698 * 1.12, 2.26 * 1.12, 3.446 * 1.12), (.50, .92), .70, 1.10),
    "town_earth": ground("town_earth", TEX + "rocky_trail", (3.324, 4.438, 6.541), (.62, 1.), .66, 1.08),
    "town_grass": blades(),
    "town_wax": plain("town_wax", .42, 0.),
    "town_oak": timber(),
    "town_turf": hillside("town_turf", TEX + "leafy_grass", (3.13, 4.24, 9.42)),
    "town_crag": hillside("town_crag", "/Game/LightBlade/World/Gorge/Textures/rock_face_03", (4.30, 6.87, 11.94))}


class Slots(dict):
    def __missing__(self, key):
        found = u.load_asset(f"{TOWN}/Materials/M_{key}")
        if not found:
            raise RuntimeError("No material for slot " + key + ": run build-towns.bat first")
        self[key] = found
        return found


T["materials"] = Slots(made)
T["ROOT"] = ROOT = "/Game/LightBlade/Towns/Haven"
T["SOURCE"] = SOURCE = HERE / "SourceAssets/HavenSquare"
T["FRESH"] = "-freshhaven" in u.SystemLibrary.get_command_line().lower()
T["OPENED"], T["REOPEN"] = set(), False
(SOURCE / "models").mkdir(exist_ok=True)                                   # where bring() looks
names = sorted(p.stem for p in (SOURCE / "models").glob("*.glb"))
if not names:
    raise RuntimeError("No models in " + str(SOURCE / "models"))
fresh = 0
# The ground goes last: the game changes over only once it is there, so a stopped run leaves the old square whole.
for number, name in enumerate(sorted(names, key=lambda n: "ground_" in n)):
    if T["finish"](name):
        fresh += 1
        if number % 6 == 5:
            u.SystemLibrary.collect_garbage()
u.log("Hearthhaven square ready: %d pieces, %d imported now" % (len(names), fresh))
