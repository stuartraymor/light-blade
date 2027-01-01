"""Import the bandits, the fort guard, their weapons and the small things of their camp. Run through build-outlaws.bat.

Needs the finishes that build-heroes.bat made (Content/LightBlade/Heroes/Finish) and uses the functions
of tools/prepare_heroes.py as they are on this PC. Sources: SourceAssets/Outlaws (*.glb, T_*.png, tex/*.png).
Writes Heroes/<name>, Heroes/Finish/MI_<name>_<slot>, new pictures in Heroes/Textures and Outlaws/Camp/<name>.
Finished models are kept, so a stopped run can be started again.
"""
from pathlib import Path
import unreal as u

HERE = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / "tools"
text = (HERE / "prepare_heroes.py").read_text(encoding="utf-8")
split = text.index("\nTILES = {")                     # everything above it only defines things
where = 'f"{ROOT}/{file.stem}/{file.stem}"'
if text[:split].count(where) != 1:
    raise RuntimeError("prepare_heroes.py has changed: cannot find where models are named")
exec(compile(text[:split].replace(where, "home(file.stem)"), "prepare_heroes.py", "exec"))

SOURCE = PROJECT / "SourceAssets/Outlaws"
MEN = ("reaver", "cutthroat", "axeman", "archer", "shieldman", "captain", "guard")
ARMS = ("reaver_sword", "cutthroat_falchion", "axeman_axe", "archer_bow", "archer_bow_drawn", "archer_arrow", "shieldman_mace", "shieldman_shield", "captain_greatsword", "guard_halberd")
CAMP = ("camp_pot", "camp_rack", "camp_bedroll", "camp_strongbox", "camp_banner", "camp_log", "camp_stores")
FIGURES, PROPS = MEN, ARMS + CAMP


def home(name):
    return f"/Game/LightBlade/Outlaws/Camp/{name}" if name.startswith("camp_") else f"{ROOT}/{name}/{name}"


def ready(name, folder="Textures"):
    path = f"{ROOT}/{folder}/{name}"
    found = u.load_asset(path) if lib.does_asset_exist(path) else None
    if not found:
        raise RuntimeError(f"{path} is missing: run build-heroes.bat first")
    return found


TILES = {"wool": 9.0, "linen": 4.5, "leather": 4.0, "steel": 5.0, "hair": 1.0, "mail": 7.0}
weave = {k: ready(k + "_nor") for k in ("wool", "linen", "leather", "steel", "hair")}
tones = {k: ready(k + "_tone") for k in ("wool", "linen", "leather", "steel")}
weave["mail"] = picture(SOURCE / "tex/mail_nor.png", normal=True)
tones["mail"] = picture(SOURCE / "tex/mail_tone.png", data=True)
wool, locks, ribbons, lamp, skin = (ready(n, "Finish") for n in ("M_HeroCloth", "M_HeroHair", "M_HeroStrand", "M_HeroGlow", "M_HeroFace"))
WEAVE = {**WEAVE, "mail": ("mail", .9), **dict.fromkeys(("worn", "edge", "rust", "bronze", "soot", "brass"), ("steel", .4)),
         **dict.fromkeys(("wood", "wood2", "plank", "yew", "paint", "feather", "fur", "fur2", "bone", "log", "cut", "stone", "char"), ("hair", .8)),
         **dict.fromkeys(("cloth", "string", "thread", "stitch", "sack"), ("linen", .7)), **dict.fromkeys(("hide",), ("leather", .8)),
         **dict.fromkeys(("blanket", "blanket2", "flag"), ("wool", .8))}
LEATHER_DARK = {**LEATHER_DARK, **{who: ("dark",) for who in MEN}}

wrong = []
for name in PROPS + FIGURES:
    try:
        file = SOURCE / f"{name}.glb"
        (figure if name in FIGURES else prop)(file)
        if name in MEN:                               # weathered skin, like Kaelen's
            face_ = u.load_asset(f"{ROOT}/Finish/MI_{name}_face")
            edit.set_material_instance_scalar_parameter_value(face_, "Pores", .45)
            edit.update_material_instance(face_)
            if not lib.save_loaded_asset(face_, False):
                raise RuntimeError("Cannot save the face")
    except Exception as error:
        wrong.append(name)
        u.log_warning(f"Outlaws {name}: {error}")
    u.SystemLibrary.collect_garbage()
u.log(f"Outlaws import finished, {len(wrong)} problems {wrong}")
if wrong:
    raise RuntimeError("Not everything was imported")
