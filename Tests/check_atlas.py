"""Exercise map controls, steady arrow movement, sprint and release."""
from pathlib import Path
from math import dist
import re

saved = Path(__file__).resolve().parents[1] / "Saved"
log = (saved/"atlas.log").read_text(encoding="utf8",errors="replace")
assert "LogExit: Exiting" in log and 'r.ScreenPercentage = "100"' in log
assert not re.search("FAIL:|Error:|Ensure condition failed",log)
tabs = re.findall(r"panel (-?\d+) magic",log)
assert tabs == ["4","-1","4","-1","-1"], tabs
assert "Frontier arrived Hollowpine Road" in log
assert "Frontier arrived Alder Hollow" in log
for name in ["MapBadge","RealmAtlas","AtlasChoice"]:
    assert f'Screenshot "{name}" taken with size: 1280 x 720' in log
spawn, waiting, start, mid, run_end, regular, stopped, again, sprint_end, fast, still, jog, boost, eased, steady, idle, right, back = [tuple(map(float, xy)) for xy in
    re.findall(r"DBScript:\s+[.\d]+ X=([-.\d]+) Y=([-.\d]+)", log)]
assert spawn == waiting, ("moved at startup", spawn, waiting)
assert run_end == regular == stopped, ("continued after Up", run_end, regular, stopped)
assert sprint_end == fast == still, ("continued with Shift held", sprint_end, fast, still)
assert dist(start,again)<5, (start,again)
normal, sprint = dist(start, regular)/100, dist(again,fast)/100
assert 16.4 < normal < 17.2 and 41 < sprint < 42.2, (normal, sprint)
assert abs(dist(start, mid) - dist(mid, regular)) < 35
assert 865 < dist(jog, boost) < 970
assert 390 < dist(eased, steady) < 450
assert dist(steady, idle) < 20
assert 865 < dist(idle, right) < 970 and 390 < dist(right, back) < 450
def direction(a, b):
    return [(y-x)/dist(a,b) for x,y in zip(a,b)]
forward = direction(start, regular)
def alignment(a, b):
    return sum(x*y for x, y in zip(forward, direction(a,b)))
assert alignment(again, fast) > .999 and alignment(jog, boost) > .999
assert abs(alignment(idle, right)) < .05 and alignment(right, back) < -.99
print(f"Map and movement passed. Four seconds: {normal:.1f} m with Up, {sprint:.1f} m with Up+Shift.")
