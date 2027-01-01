"""Validate fixed-step native captures and passage through the Vale arch."""
from math import hypot
from pathlib import Path
import re
import struct

saved = Path(__file__).resolve().parents[1] / "Saved"
log = (saved / "motion.log").read_text(encoding="utf8", errors="replace")
assert "LogExit: Exiting" in log and 'r.ScreenPercentage = "100"' in log
assert not re.search("Error:|FAIL:|Ensure condition failed", log)
for route in ("Step", "Road"):
    shots = re.findall(r"DBScript:\s+([.\d]+) > 0.032 shot " + route + r"(\d+)", log)
    assert len(shots) == 45, route
    for index, (time, number) in enumerate(shots):
        assert int(number) == index + 1
        assert abs(float(time) - float(shots[0][0]) - index/30) < 0.011, (route, number)
        path = saved / "Test" / f"{route}{number}.png"
        with path.open("rb") as stream:
            header = stream.read(24)
        assert header.startswith(b"\x89PNG") and struct.unpack(">II", header[16:]) == (1280, 720), path

assert "approached Spineback Corpse Crawler" in log
assert "Frontier arrived Hollowpine Road" in log
# 5.20 s at the normal 420 cm/s covers the same 21.9 m as the old
# 3.65 s at 600 cm/s. Keep the arch crossing and return criteria fixed.
gate = log.split("shot GateMotion", 1)[1].split("travel 23", 1)[0]
start, far, back = [tuple(map(float, xy)) for xy in
                    re.findall(r"DBScript:\s+[.\d]+ X=([-.\d]+) Y=([-.\d]+)", gate)]
assert start[0] < 190300 and far[0] > 191200 and far[1] < 53600, (start, far)
assert hypot(back[0]-start[0], back[1]-start[1]) < 110, (start, back)
for name in ("GateMotion", "SpineMotion", "JawMotion"):
    assert (saved / "Test" / f"{name}.png").stat().st_size > 10000, name
print("90 native 720p frames at 30 Hz simulation, arch crossing and return passed")
