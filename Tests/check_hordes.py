"""Verify the two horde encounters and settlement interactions in a live run."""
from pathlib import Path
import re
from math import hypot

saved = Path(__file__).resolve().parents[1] / "Saved"
log = (saved / "hordes.log").read_text(encoding="utf8", errors="replace")
assert 'r.ScreenPercentage = "100"' in log
assert "Frontier ready: 28 stops" in log and "LogExit: Exiting" in log
assert not re.search("Error:|FAIL:|Ensure condition failed|Failed to compile Material", log)
for line in ("approached Corrupted Knight", "approached Ghoul Wolf", "approached Bark Spider", "residents 33", "Village conversation Bram / Blacksmith",
             "Village conversation Maret / Ferry clerk", "Village service 0",
             "Village service 1", "pack 26 alive 11 engaged 0", "pack 27 alive 11 engaged 0"):
    assert line in log, line
# Check at press time. A successful hit can kill the target before button release.
remaining = log
for event in ("DBSelection:", "pack 26 alive 11 engaged 2", "fight WON", "pack 26 alive 10",
              "DBSelection:", "fight WON", "pack 26 alive 9"):
    _, found, remaining = remaining.partition(event)
    assert found, event
# Include time spent gathering frames before the script waits for the kill.
elapsed = re.findall(r"fight WON after ([.0-9]+) seconds", log)
assert len(elapsed) == 2 and all(float(t) > 0 for t in elapsed), elapsed
# The gatehouse sits 155 m ahead and 40.5 m right of the Vale arrival.
# Forward and reverse movement must cross the arch and return to the verge.
gate = log.split("shot Gatehouse", 1)[1].split("travel 26", 1)[0]
start, far, back = [tuple(map(float, xy)) for xy in
                    re.findall(r"DBScript:\s+[.\d]+ X=([-.\d]+) Y=([-.\d]+)", gate)]
assert start[0] < 190300 and far[0] > 191200 and far[1] < 53600, (start, far)
assert hypot(back[0]-start[0], back[1]-start[1]) < 110, (start, back)
for name in ("Gatehouse", "Resident", "Watch", "Ferry", "Market", "Trail", "ValeDay",
             "HornedKnight", "Wolf", "BarkSpider", "HollowpineDay", "MoorDay", "MoorNight", "MoorLantern", "HollowpineNight", "PackFight"):
    assert f'Tracing Screenshot "{name}" taken with size: 1280 x 720' in log, name
    assert (saved / "Test" / (name + ".png")).stat().st_size > 10240, name
print("Verified gatehouse traversal, conversations, services, two 11-enemy packs and two kills.")
