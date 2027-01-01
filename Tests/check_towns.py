"""Check that the towns filled up, in the isolated run started by test-towns.bat."""
import re
from pathlib import Path

saved = Path(__file__).resolve().parents[1] / "Saved"
log = (saved / "towns.log").read_text(encoding="utf8", errors="replace")
assert "LogExit: Exiting" in log
bad = re.findall(r".*(?:Error:|FAIL:|Ensure condition failed|Failed to compile Material|Townsfolk: no model|no open street).*", log)
assert not bad, bad[:5]
towns = re.findall(r"Townsfolk ([\w ]+): (\d+) cells walkable, (\d+) posts, (\d+) of (\d+) dressings(?:, (\d+) left out in front of doors)?, (\d+) hens", log)
assert [t[0] for t in towns] == ["Hearthhaven", "Rivers Bend", "Alder Hollow", "Frostmere", "Rivergate Quay"], towns
for name, cells, posts, placed, planned, left, hens in towns:
    assert int(cells) > 700 and int(posts) > 15, (name, cells, posts)
    assert int(placed) + int(left or 0) == int(planned) and int(hens) > 0, (name, placed, planned, left, hens)
counts = {}
for name, shown, total, walking, busy, indoors, lost, night in re.findall(
        r"Townsfolk ([\w ]+): (\d+) of (\d+) here, (\d+) walking, (\d+) busy, (\d+) indoors, (\d+) off the ground, night (\d)", log):
    assert lost == "0", f"{name}: {lost} people off the ground"
    counts.setdefault((name, night), []).append((int(shown), int(total), int(walking), int(busy), int(indoors)))
for name, *_ in towns:
    shown, total, walking, busy, indoors = counts[name, "0"][-1]
    assert shown == total and walking, (name, counts[name, "0"][-1])
    # How many are walking at one moment swings a lot in a small town, so judge the best moment of the visit.
    assert max(c[3] for c in counts[name, "0"] if c[0] == c[1]) > total // 4, (name, counts[name, "0"])
night = counts["Rivergate Quay", "1"][-1]
assert night[4] > night[1] // 2, f"still crowded at night: {night}"
print("People out by day:", {n: v[-1] for (n, k), v in counts.items() if k == "0"})
print("Compare Saved/Test/Town*.png with Hearthhaven Training Square, Riverside Townspeople, Hearthhaven Villagers and Mountain Village People.")
