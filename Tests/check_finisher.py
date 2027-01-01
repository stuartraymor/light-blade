"""Verify a fresh selection click triggers a finisher after a natural break."""
from pathlib import Path
import re

saved = Path(__file__).resolve().parents[1] / "Saved"
log = (saved / "finisher.log").read_text(encoding="utf8", errors="replace")
assert "LogExit: Exiting" in log and 'r.ScreenPercentage = "100"' in log
assert not re.search("FAIL:|Error:|Ensure condition failed", log)
for event in ("DBSelection: Corrupted Knight", "finisher opportunity",
              "DBSelection: Corrupted Knight", "Attacking/Finisher"):
    _, found, log = log.partition(event)
    assert found, event
hit = re.search(r"finisher impact tick (\d+) freeze (\d+) damage ([.\d]+)", log)
assert hit
tick, freeze, damage = map(float, hit.groups())
assert 12 <= tick < 20 and freeze > 0 and damage > 0, hit.groups()
for name in ("FinisherImpact", "FinisherFollow"):
    assert f'Screenshot "{name}" taken with size: 1280 x 720' in log
    assert (saved / "Test" / (name + ".png")).stat().st_size > 10240
print(hit[0])
