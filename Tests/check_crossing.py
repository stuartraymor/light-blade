"""Confirm the camera crossed the short meadow cull range in both directions."""
from math import dist
from pathlib import Path
import re

saved = Path(__file__).resolve().parents[1] / "Saved"
log = (saved/"crossing.log").read_text(encoding="utf8",errors="replace")
assert "LogExit: Exiting" in log and 'r.ScreenPercentage = "100"' in log
assert not re.search("FAIL:|Error:|Ensure condition failed|Failed to compile Material",log)
assert "Frontier arrived Golden Vale" in log
start, turn, end = [tuple(map(float, xy)) for xy in
                   re.findall(r"DBScript:\s+[.\d]+ X=([-.\d]+) Y=([-.\d]+)", log)]
outward, inward = dist(start,turn), dist(turn,end)
assert min(outward, inward)>4000 and dist(start,end)<200, (start, turn, end)
for image in "ValeOut1 ValeOut2 ValeOut3 ValeBack3 ValeBack2 ValeBack1 ValeRest".split():
    assert f'Screenshot "{image}" taken with size: 1280 x 720' in log
    assert (saved/"Test"/f"{image}.png").stat().st_size>10240
print(f"Vale crossing {outward/100:.1f} m out, {inward/100:.1f} m back. Return error {dist(start,end):.1f} cm.")
