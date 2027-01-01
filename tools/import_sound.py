"""Bring SourceAssets/sound into /Game/LightBlade/Sound. Replaces what is there."""
import os, unreal as u
folder = os.path.join(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()), "SourceAssets", "sound"); dest = "/Game/LightBlade/Sound"
tasks = []
for f in sorted(os.listdir(folder)):
    if not f.endswith(".ogg"): continue
    t = u.AssetImportTask()
    for k, v in dict(filename=os.path.join(folder, f), destination_path=dest, destination_name=f[:-4], automated=True, replace_existing=True, save=False).items(): t.set_editor_property(k, v)
    tasks.append(t)
u.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks); good = 0
for t in tasks:
    name = t.get_editor_property("destination_name"); wave = u.load_asset(f"{dest}/{name}.{name}")
    if not isinstance(wave, u.SoundWave): u.log_error("Sound missing: " + name); continue
    wave.set_editor_property("looping", name.startswith(("amb_", "mus_", "dread_")))
    if u.EditorAssetLibrary.save_loaded_asset(wave, False): good += 1
u.log(f"Imported sounds {good} of {len(tasks)}")
