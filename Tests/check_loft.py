"""Check the rendered portrait views and the complete Frostmere round trip."""
from pathlib import Path
import re
from math import dist

saved = Path(__file__).resolve().parents[1] / "Saved"
log = (saved / "loft.log").read_text(encoding="utf8", errors="replace")
assert "LogExit: Exiting" in log and 'r.ScreenPercentage = "100"' in log
assert not re.search("Error:|FAIL:|Ensure condition failed|Failed to compile Material", log)
for place, frame in (("Golden Vale", "ValeLoft"), ("Mountain Shrine", "WolfQuarter"),
                     ("Lanternwood Trail", "SpiderQuarter"), ("Hollowpine Road", "PineNoon"),
                     ("Frostmere", "FrostArch"), ("Hollowpine Road", "PineMidnight")):
    previous = log.split("shot " + frame, 1)[0].rsplit("Frontier arrived ", 1)[-1]
    assert previous.startswith(place + " "), (frame, previous[:40])
for name in ("ValeLoft", "WolfQuarter", "WolfWide", "SpiderQuarter", "PineNoon",
             "FrostArch", "FrostApproach", "FrostReturn", "FrostBack", "PineMidnight"):
    assert f'Tracing Screenshot "{name}" taken with size: 1280 x 720' in log, name
    assert (saved / "Test" / (name + ".png")).stat().st_size > 10240, name
route = log.split("Frontier arrived Frostmere", 1)[1]
points = [tuple(map(float, xyz)) for xyz in
          re.findall(r"DBScript:\s+[.\d]+ X=([-.\d]+) Y=([-.\d]+) Z=([-.\d]+)", route)]
start, out, turn, back, end = points
# The gate is 46 m east of the market. Test both crossings and the camera.
assert min(out[0], back[0]) - start[0] > 4600 and turn[0] - start[0] > 7200, points
assert max(abs(p[2]-start[2]) for p in points) < 240, points
assert dist(start, end) < 350, points
assert route.count("camera wall test") == route.count("cm blocked 0") == 2
print(f"Frostmere reached {(turn[0]-start[0])/100:.1f} m, elevation change {(turn[2]-start[2])/100:.2f} m, returned within {dist(start,end):.0f} cm.")
