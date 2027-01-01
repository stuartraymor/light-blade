"""Verify isolated Hollowpine Road trunk probes at the hero's actual body radius."""
from pathlib import Path
import re

log = (Path(__file__).resolve().parents[1] / "Saved" / "trees.log").read_text(
    encoding="utf8", errors="replace"
)
command = re.search(r"LogInit: Command Line: (.*)", log)[1]
assert {"-FrontierTest", "-FreshFrontierTest"} <= set(command.split())
assert "DBScript trees.txt" in command and "Frontier arrived Hollowpine Road" in log
assert "LogExit: Exiting" in log and re.search(r"DBScript:\s+[\d.]+ finished", log)
assert not re.search(r"FAIL:|Error:|Ensure condition failed|Failed to compile Material", log)
locations = set()
for line in log.splitlines():
    if "tree probe " not in line:
        continue
    fields = line.split("tree probe ", 1)[1].split()
    x, y, gap, sweep, walk, escape, retreat, beside = map(float, fields[:2] + fields[3::2])
    assert gap >= 83 and min(sweep, walk, escape) >= gap - .5, line
    assert walk <= gap + 10.5 and retreat >= 35 and beside >= 139, line
    locations.add((x, y))
assert len(locations) >= 3, locations
print(f"{len(locations)} Hollowpine trunks passed sweep, walk, embedded escape, retreat and bypass.")
