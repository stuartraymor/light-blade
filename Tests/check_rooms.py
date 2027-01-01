"""Reads Saved/pictures-rooms.log after take-pictures.bat rooms."""
from pathlib import Path
import re, sys
text = (Path(__file__).resolve().parents[1] / "Saved/pictures-rooms.log").read_text(encoding="utf-8", errors="replace")
bad = []
houses = re.search(r"Town rooms: (\d+) houses can be entered", text)
if not houses or int(houses[1]) < 200: bad.append("too few houses open: " + (houses[1] if houses else "no line"))
walks = re.findall(r"roomwalk in (-?\d+) out (-?\d+)", text)
if len(walks) < 7: bad.append("only %d doorways walked" % len(walks))
bad += re.findall(r"FAIL:.*", text) + re.findall(r".*Failed to compile Material.*", text)[:5]
print("Houses open:", houses and houses[1], " doorways walked:", walks)
print("\n".join(bad) or "Rooms: all good")
sys.exit(bool(bad))
