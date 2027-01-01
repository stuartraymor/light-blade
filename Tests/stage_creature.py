"""Review Handoff-05 package names or stage one rig without checking out the library.

The default reads only Git tree and roster metadata. With Unreal closed use
--stage "Spiked Spider" to verify and copy that subject and missing dependencies.
Already installed game packages (including custom LODs) always take precedence.
"""
import argparse
import csv
import hashlib
import io
from pathlib import Path
import re
import shutil
import subprocess

from check_art_preview import ART, CONTENT, references

PROJECT = CONTENT.parent
REVISION = "9e1a961cef70c06f283afa5141682a66337b3f54"


def git(*args):
    return subprocess.check_output(["git", *args], cwd=PROJECT)


def package(path):
    if not path.startswith("/Game/"):
        raise ValueError(f"Unexpected mount {path}")
    name = path[6:].split(".", 1)[0]
    if not re.fullmatch(ART + r"/[\w/-]+", name):
        raise ValueError(f"Invalid path {path}")
    return name


def inventory():
    data = git("show", REVISION + ":SourceAssets/ArtExpansion/Documentation/CurrentMonsters.csv")
    listing = git("ls-tree", "-rz", REVISION, "Content/" + ART)
    blobs = {}
    for entry in listing.split(b"\0"):
        if entry.endswith(b".uasset"):
            meta, path = entry.decode().split("\t", 1)
            blobs[path[8:-7]] = meta.split()[2]
    roster = {}
    for row in csv.DictReader(io.StringIO(data.decode("utf-8-sig"))):
        subject = row["Subject"]
        clips = row["Animation packages"].split("|")
        roots = [package(row[key]) for key in ("Mesh", "Skeleton", "Physics assets")]
        roots.extend(map(package, clips))
        if subject in roster or len(set(clips)) != int(row["Animation count"]):
            raise ValueError(f"Duplicate subject or mismatched clips for {subject}")
        missing = set(roots) - blobs.keys()
        if missing:
            raise ValueError(f"{subject} missing {missing}")
        roster[subject] = roots
    return roster, blobs


def require_idle():
    # The project this script belongs to, and not a linked art worktree, where .git is a file.
    if PROJECT != Path(__file__).resolve().parents[1] or not (PROJECT / ".git").is_dir():
        raise SystemExit("Staging requires the main C drive project")
    running = subprocess.check_output([
        "powershell.exe", "-NoProfile", "-Command",
        "Get-Process | Where-Object ProcessName -Match '^(UnrealEditor|LightBlade)' | Select-Object -ExpandProperty Id",
    ])
    if running.strip():
        raise SystemExit("Leave Unreal and Light Blade undisturbed. Stage later.")


def source(blob):
    pointer = git("cat-file", "blob", blob).decode("ascii")
    oid = re.search(r"^oid sha256:([a-f0-9]{64})$", pointer, re.M)[1]
    path = PROJECT / ".git/lfs/objects" / oid[:2] / oid[2:4] / oid
    if not path.resolve().is_relative_to(PROJECT):
        raise ValueError("Nonlocal LFS object")
    with path.open("rb") as stream:
        if hashlib.file_digest(stream, "sha256").hexdigest() != oid:
            raise ValueError(f"Invalid LFS object {oid}")
    return path


def stage(roots, blobs):
    require_idle()
    pending = list(roots)
    checked = set()
    copies = {}
    while pending:
        name = pending.pop()
        if name in checked:
            continue
        checked.add(name)
        if name not in blobs:
            raise ValueError(f"Missing package {name}")
        dest = CONTENT / (name + ".uasset")
        if not dest.resolve().is_relative_to(PROJECT / "Content" / ART):
            raise ValueError(f"External package {dest}")
        path = dest
        if not dest.exists():
            path = copies[dest] = source(blobs[name])
        deps = set(references(path))
        if name not in deps:
            raise ValueError(f"Internal name mismatch for {name}")
        pending.extend(d for d in deps if d and not name.startswith(d + "/"))

    size = sum(p.stat().st_size for p in copies.values())
    if size + 4 * 1024**3 > shutil.disk_usage(PROJECT).free:
        raise SystemExit("Insufficient room for the creature and build headroom")
    require_idle()
    for dest, path in copies.items():
        dest.parent.mkdir(parents=True, exist_ok=True)
        with path.open("rb") as src, dest.open("xb") as out:
            shutil.copyfileobj(src, out)
    print(f"Verified {len(checked)} packages, added {len(copies)} ({size / 1024**2:.1f} MiB)")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--stage", metavar="SUBJECT")
    args = parser.parse_args()
    roster, blobs = inventory()
    print(f"{len(roster)} creatures and {sum(len(r)-3 for r in roster.values())} clips in {len(blobs)} packages")
    if args.stage:
        if args.stage not in roster:
            parser.error("Unknown subject. Choose from " + ", ".join(roster))
        stage(roster[args.stage], blobs)
