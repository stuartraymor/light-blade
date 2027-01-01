"""Generate distance models without touching the imported close-up or art worktree."""
from pathlib import Path
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
# The project this script belongs to, and not a linked art worktree, where .git is a file.
if root != Path(__file__).resolve().parents[1] or not (root / ".git").is_dir():
    raise RuntimeError("Run in the game integration project only")
wolf = "SK_WolfDemonBeastVI"
name = f"LightBlade/ArtExpansion/Creatures/Beasts/{wolf}/{wolf}/SkeletalMeshes/{wolf}"
if (root / "Content" / (name + ".uasset")).stat().st_nlink != 1:
    raise RuntimeError("Refusing to change linked art")
mesh = unreal.load_asset("/Game/" + name)
editor = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
original = editor.get_num_verts(mesh, 0)
count = 4
if not unreal.SkeletalMeshEditorSubsystem.regenerate_lod(mesh, count, False, False):
    raise RuntimeError("Skeletal reduction failed")
verts = [editor.get_num_verts(mesh, i) for i in range(count)]
sections = [editor.get_num_sections(mesh, i) for i in range(count)]
unreal.log(f"Diremaw LOD vertices {verts}, sections {sections}")
if original != verts[0] or not all(a > b > 0 for a, b in zip(verts, verts[1:])):
    raise RuntimeError("Invalid reduction chain")
if min(sections) <= 0 or len(set(sections)) != 1:
    raise RuntimeError("Lost material sections during reduction")
if not unreal.EditorAssetLibrary.save_loaded_asset(mesh, only_if_is_dirty=False):
    raise RuntimeError("Failed to save distance models")
