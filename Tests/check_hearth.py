"""Check the Alder Hollow cookfire round trip with isolated Frontier test slots."""
import re
from pathlib import Path

saved = Path(__file__).resolve().parents[1] / "Saved"
log = (saved / "hearth.log").read_text(encoding="utf8", errors="replace")
command = re.search(r"LogInit: Command Line: (.*)", log)[1]
assert {"-FrontierTest", "-FreshFrontierTest"} <= set(command.split())
assert "-FieldPreview" not in command and "DBScript hearth.txt" in command
assert 'r.ScreenPercentage = "100"' in log and "LogExit: Exiting" in log
assert not re.search(r"Error:|FAIL:|Ensure condition failed|Failed to compile Material", log)
assert re.search(r"DBScript:\s+[\d.]+ finished", log)
assert "Frontier arrived Alder Hollow X=222250.000 Y=69250.000" in log
shared = re.search(r"Night fixtures \d+ pools \d+ shared hearths (\d+)", log)
assert shared and int(shared[1]) > 0, "No paired fire lights"
assert log.count("camera wall test ") == log.count("cm blocked 0") == 4
positions = re.findall(r"DBScript:\s+[\d.]+ X=([-\d.]+) Y=([-\d.]+) Z=[-\d.]+ kills", log)
assert len(positions) == 3, positions
# The cookfire is 15 m east of stop 17. Approach 17 backs up another 38 m.
for (x, y), expected in zip(positions, (223400, 218450, 223400)):
    assert abs(float(x) - expected) < 10 and abs(float(y) - (69250 if expected==218450 else 69060)) < 10, positions

shots = re.findall(r'Tracing Screenshot "(Hearth\w+)" taken with size: 1280 x 720', log)
assert shots == ["HearthDay", "HearthNight", "HearthPulse", "HearthDistant",
                 "HearthReturn", "HearthMorning"], shots
frames = [(saved / "Test" / (name + ".png")).read_bytes() for name in shots]
assert min(map(len, frames)) > 10240 and len(set(frames)) == len(shots)
assert len(re.findall(r"DBScript:\s+[\d.]+ > [\d.]+ key B\b", log)) == 2
print(f"{shared[1]} shared lights. Captured Alder Hollow at 4 m, 53 m and back.")
print("Review day, night, pulse, return and morning for brightness and flame motion.")
