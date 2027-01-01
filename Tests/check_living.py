"""Check both directions at each threshold, keyboard travel and scene captures."""
from pathlib import Path
import math
import re

saved = Path(__file__).resolve().parents[1] / "Saved"
log = (saved / "living.log").read_text(encoding="utf8", errors="replace")
assert 'r.ScreenPercentage = "100"' in log
assert "LogExit: Exiting" in log and "Frontier ready:" in log
assert not re.search("Error:|FAIL:|Ensure condition failed|Failed to compile Material|missing usage flag InstancedStaticMeshes", log)
# All three fixed lights must yield to the animated forge, brazier and cook fire.
for pos in ("225494.000 Y=23298.000", "224234.000 Y=22558.000", "225394.000 Y=23598.000"):
    assert "Replaced fixed hearth light at X=" + pos in log, pos
for site in ("Greenvale", "Rivers Bend", "Ironridge", "Shadowfen", "Baywatch", "Frostmere"):
    for side in (-1, 1):
        assert f"jamb {site} {side} wall" in log, (site, side)
    for direction, expected in ((1, 700), (-1, 0)):
        match = re.search(rf"door {site} leg {direction} depth ([-.\d]+) height ([-.\d]+)", log)
        assert match, site
        depth, height = map(float, match.groups())
        assert abs(depth - expected) < 5 and abs(height - (24 if direction == 1 else 0)) < 5, site

assert "guild recovery " in log
assert re.findall(r"orbit pitch ([-.0-9]+)", log) == ["75.0", "-72.0", "-10.5", "4.5", "4.5", "-10.5"]
assert log.count("centred reticle") == 4 and log.count("free pointer") == 3
assert "reticle selected " in log
locations = re.findall(r"DBScript:\s+[.\d]+ X=([-.\d]+) Y=([-.\d]+) Z=([-.\d]+) kills", log)
inside, outside, recovered, night = [tuple(map(float, xyz)) for xyz in locations]
assert "verified night lighting" in log and all(abs(a-b) < 60 for a,b in zip(inside, night)), (inside, night)
assert inside[0] < outside[0] - 800 and inside[2] > outside[2] + 15
assert all(abs(a-b) < 60 for a, b in zip(outside, recovered))
assert "attack cover wall 1 doorway 0" in log
cover = re.search(r"cover oak ([.0-9]+) stake ([.0-9]+) gate ([.0-9]+) above ([.0-9]+)", log)
assert cover
oak, stake, gate, above = map(float, cover.groups())
assert 70 < oak < 76 and 59 < stake < 62 and gate == above == 170, cover.groups()
cameras = re.findall(r"camera wall test ([.0-9]+) cm blocked 0", log)
assert len(cameras) == 4 and 12 < float(cameras[0]) < 85, cameras
for breed in ("Sheep", "Ram", "Stag", "Hind", "Coyote", "Hare", "Squirrel"):
    assert "wildlife in view " + breed in log, breed
smith_frames = ["Smith" + letter for letter in "ABCDEFGHIJKLMNOP"]
assert "visiting Bram / Blacksmith" in log
assert "visiting Edric / Watch captain" in log
assert "visiting Elsbeth / Herbalist" in log
for role, name in (("Smith", "Bram"), ("Guard", "Edric"), ("Healer", "Elsbeth")):
    if f"-{role}Preview" not in log:
        continue
    assert f"{role}Preview: {name} {role}MasterClose idle" in log
    poses = re.findall(rf"resident pose {role} facing ([.\d]+) joints ([-.\d ]+)", log)
    assert len(poses) == 4, (name, poses)
    assert float(poses[-1][0]) < 5, (name, "not facing player", poses)
    joints = [tuple(map(float, xyz.split())) for _, xyz in poses]
    assert all(len(row) == 6 for row in joints)
    motion = max(math.dist(joints[0], row) for row in joints[1:])
    assert motion > .05, (name, "frozen pose", joints)
    print(f"{name} wrist and head motion {motion:.2f} cm, final facing error {poses[-1][0]} degrees")
assert "Animated indoor hearth at " in log
for name in ("Ewe", "Ram", "Stag", "Hind", "BrushCoyote", "Hare", "RedSquirrel", *smith_frames,
             "CaptainA", "CaptainB", "CaptainC", "CaptainD",
             "HerbalistA", "HerbalistB", "HerbalistC", "HerbalistD",
             "Farm", "Inside", "InsideNight", "InsideNightB", "InsideNightC", "InsideNightD", "InsideNightE",
             "InsideNightF", "Flock", "Golden", "Herd", "Squirrel", "Coyote",
             "WallCamera", "WallTilt", "WallSky", "RunningWood", "CookA", "CookB", "FirNight", "FirSky", "FirGround"):
    assert f'Tracing Screenshot "{name}" taken with size: 1280 x 720' in log, name
    assert (saved / "Test" / (name + ".png")).stat().st_size > 10240, name
print("Verified six thresholds, twelve wall slides, Greenvale movement and recovery, seven wildlife portraits, four camera clearances plus guild hall recovery, wall approach and retreat, and three orbit angles.")
