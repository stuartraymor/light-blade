"""Validate viewport arrow events using world displacement, including release with Shift held."""
import math
from pathlib import Path
import re
import sys

path = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parents[1] / "Saved/steering.log"
log = path.read_text(encoding="utf-8", errors="replace")
assert "LogExit: Exiting" in log and "Hollowpine night arrival: night=1, in combat=0" in log
assert "Frontier arrived Golden Vale" in log
assert not re.search(r"Ensure condition failed|Error:|FAIL:", log)
samples = [tuple(map(float, row)) for row in re.findall(
    r"DBScript:\s+([\d.]+) X=([-\d.]+) Y=([-\d.]+) Z=[-\d.]+ kills", log)]
assert len(samples) == 28, samples

# A pair of late position samples alone can miss a short coast after key-up.
releases = re.findall(r"\[\s*(\d+)\]LogTemp: Display: DBScript: .* release (?:Up|Down|Left|Right)\b", log)
halts = re.findall(r"\[\s*(\d+)\]LogTemp: Display: HeroMove stop speed=0\.0 requested=0\.0 .* approach=0 ", log)
assert len(releases) == len(halts) == log.count("HeroMove start") == 9, (releases, halts)
assert "Movement stopped: direction no longer repeating" not in log
for released, halted in zip(releases, halts):
    assert (int(halted) - int(released)) % 1000 <= 1, ("late stop", released, halted)


def distance(i, j):
    return math.dist(samples[i][1:], samples[j][1:])


def stopped(label, i, j):
    drift = distance(i, j)
    assert drift < 0.1, (label, drift, samples[i], samples[j])
    print(f"{label} drift {drift:.2f} cm")


stopped("Hollowpine spawn", 0, 1)
# Hollowpine starts with zero yaw. Orbit mode prevents scripted side keys turning the camera.
for i, (key, axis, sign) in enumerate([("Up", 1, 1), ("Down", 1, -1), ("Left", 2, -1), ("Right", 2, 1)]):
    j = 1 + i * 2
    travel = sign * (samples[j + 1][axis] - samples[j][axis])
    assert 95 < travel < 160 and abs(distance(j, j + 1) - travel) < 1, (key, samples[j:j+2])
    print(f"{key} travel {travel:.1f} cm")
    stopped(f"{key} released", j + 1, j + 2)

stopped("Shift alone", 10, 11)
speed = distance(12, 13) / (samples[13][0] - samples[12][0])
assert 970 < speed < 1190, speed
assert distance(13, 14) < 72, ("sprint overrun", samples[13:15])
stopped("Up released while holding Shift", 14, 15)
stopped("Shift released", 15, 16)
assert 95 < distance(16, 17) < 160, ("regular pace after Shift", samples[16:18])
stopped("Final release", 17, 18)
# Replay the observed holds without auto-repeat. Neither a delayed repeat
# nor a diagonal keyboard rollover should be needed for continuous motion.
for i, j, seconds in [(19, 20, 1), (20, 21, 3), (21, 22, 1.85), (23, 24, 2.16)]:
    travel = distance(i, j)
    assert abs(travel - 420 * seconds) < 38, ("interrupted hold", samples[i:j+1], travel)
    print(f"{seconds:.2f} s held without repeats, travelled {travel:.1f} cm")
stopped("Long Up hold released", 22, 23)
stopped("Long Right hold released", 24, 25)
assert 0 < distance(25, 26) < 55, ("short tap", samples[25:27])
stopped("Short tap released", 26, 27)
print(f"Verified arrows, stops, Shift sprint {speed:.0f} cm/s and return to regular pace.")
