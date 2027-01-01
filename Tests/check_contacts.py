"""Check actual sword damage and one contact per target per swing."""
from pathlib import Path
import re

CONTACT = re.compile(
    r"DBContact swing=(\d+) target=([A-Fa-f0-9]{32}) move=(\d+) frame=(\d+) "
    r"distance=([\d.]+) facing=(-?[\d.]+) hp=([\d.]+)->([\d.]+)"
)
# CombatCore.cpp startup, active ticks, and range in cm including melee allowance.
WINDOWS = {1: (9, 4, 320), 2: (8, 4, 320), 3: (11, 5, 340), 4: (18, 6, 340)}


def check(log):
    assert "LogExit: Exiting" in log and 'r.ScreenPercentage = "100"' in log
    assert not re.search(r"FAIL:|Error:|Ensure condition failed|fight LOST|fight TIMED OUT", log)
    assert re.search(r"DBScript:\s+[.\d]+ finished", log)
    solo, road, group = log.partition("Frontier arrived Hollowpine Road")
    assert road and "DBSelection: Corrupted Knight" in solo
    lead = "Wolf Demon" if "WolfVI: Hollowpine lead wolf" in log else "Ghoul Wolf"
    assert "pack 26 alive 11 engaged 0" in group and f"DBSelection: {lead}" in group
    assert "pack 26 alive 11 engaged 2" in group and "pack 26 alive 9 " in group
    if "-AntlerVI" in log:
        assert "AntlerVI: Hollowpine forest horror, 7 clips" in log
        for name in ("AntlerStand", "AntlerFace"):
            assert f'Screenshot "{name}" taken with size: 1280 x 720' in group, name
    if "-SpiderVI" in log:
        assert "DBSelection: Spiked Spider" in group, "Expected the new spider to be selected after the wolf"
        assert "SpiderVI: eight iris caps on Head" in log
        for name in ("RoadPack", "SpiderEyes", "SpiderApproach", "SpiderFall"):
            assert f'Screenshot "{name}" taken with size: 1280 x 720' in group, name
    seen = set()
    for label, part, kills in (("Knight", solo, 1), ("Hollowpine", group, 2)):
        assert part.count("fight WON after") == kills, label
        assert re.search(r"> 0 key Two.*?> [\d.]+ key One", part, re.S), label
        hits = CONTACT.findall(part)
        assert len(hits) == part.count("DBContact swing="), (label, "malformed contact")
        targets = set()
        moves = set()
        for swing, target, move, frame, distance, facing, before, after in hits:
            key = int(swing), target.lower()
            assert key[0] > 0 and key not in seen, (label, "duplicate contact", key)
            seen.add(key)
            targets.add(key[1])
            move = int(move)
            moves.add(move)
            start, active, reach = WINDOWS[move]
            assert start <= int(frame) < start + active, (label, move, frame)
            # Threshold values may round to the limit in the trace.
            assert 0 <= float(distance) <= reach and .35 <= float(facing) <= 1, key
            assert 0 <= float(after) < float(before), (label, key, before, after)
        assert {1, 4} <= moves, (label, "missing Light1 or Heavy damage", moves)
        if label == "Knight":
            assert len(targets) == 1, targets
        else:
            assert len(targets) >= 2, targets
        print(f"{label} verified {len(hits)} contacts on {len(targets)} targets.")


if __name__ == "__main__":
    path = Path(__file__).resolve().parents[1] / "Saved" / "contacts.log"
    check(path.read_text(encoding="utf8", errors="replace"))
