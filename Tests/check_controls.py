"""Check real viewport events, not just the rendered menu captions."""
from pathlib import Path
import re

saved = Path(__file__).resolve().parents[1] / "Saved"
log = (saved/"controls.log").read_text(encoding="utf-8", errors="replace")
assert "LogExit: Exiting" in log
assert not re.search("Set new viewmode|Ensure condition failed|Error:|FAIL:", log)
states = re.findall(r"panel (-?\d+) magic (\d) wasd (\d) items (\d+ \d+ \d+ \d+)", log)
assert [int(row[0]) for row in states] == [-1, 5, 0, -1, -1, 1, 4, 6, -1], states
assert states[3][1] == "1" and states[4][1] == "0", states
assert states[-1][2] == "1" and states[5][3] == "2 1 1 0", states
for name in "FieldControls StatsClick SkillKeys SpellFocus Recovery Stock AtlasMap Layout WoodlandHud".split():
    shot = (saved/"Test"/(name+".png")).stat()
    assert shot.st_size > 10240 and f'Screenshot "{name}" taken with size:' in log, name
print("Verified all five panels, both focus indicators, four consumables, WASD preference and nine HUD captures.")
