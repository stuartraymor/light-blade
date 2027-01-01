"""Validate ranked spell captures and actual healing at three practice levels."""
from pathlib import Path
import re

saved = Path(__file__).resolve().parents[1] / "Saved"
log = (saved / "ranks.log").read_text(encoding="utf8", errors="replace")
assert "LogExit: Exiting" in log and 'r.ScreenPercentage = "100"' in log
assert not re.search("FAIL:|Error:|Ensure condition failed", log)
assert log.count("Radiant Shield cast") == 3
for skill in ("Mend", "DawnSurge"):
    assert log.count("Attacking/" + skill) == 3, skill
for name in ["RankMenu","MendFading"] + [skill + str(rank) for rank in (1,2,3) for skill in ("MendRank","WardRank","SurgeRank")]:
    assert f'Screenshot "{name}" taken with size: 1280 x 720' in log, name
    assert (saved / "Test" / (name + ".png")).stat().st_size > 10240
reports = re.findall(r"> 1.35 say[^\n]*\n[^\n]*? hp (\d+) ",log)
assert len(reports)==3 and list(map(int,reports)) == [98,111,123], reports
print("Three shield casts, three Mend and Dawn Surge ranks. Final HP",reports)
switches = re.findall(r"Element selected: (\w+)",log)
assert switches == ["Water","Ice"], switches
print("F2 selected Water and the HUD button switched to Ice.")
