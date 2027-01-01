"""Verify both first-hit captures against live Hollowpine melee contacts."""
from pathlib import Path
import re
from shutil import copyfile

from check_contacts import CONTACT, WINDOWS


def check(log):
    assert 'r.ScreenPercentage = "100"' in log and "LogExit: Exiting" in log
    assert re.search(r"DBScript:\s+[.\d]+ finished", log)
    assert not re.search(r"Error:|FAIL:|Ensure condition failed", log)
    assert "Frontier arrived Hollowpine Road" in log and "pack 26 alive 11 engaged 0" in log
    assert "DBSelection: Ghoul Wolf" in log
    assert re.findall(r"Element selected: (\w+)", log) == [
        "Lightning", "Fire", "Water", "Ice", "Arcane", "Lightning", "Fire"]
    approach, turn, fight = log.partition("> 0 look -68 0")
    assert turn and "> 0 facefoe" in approach and not CONTACT.search(approach)
    assert "> 0 key One" in fight and "> 0 key Two" in fight
    seen, targets = set(), {1: set(), 4: set()}
    for hit in CONTACT.finditer(fight):
        swing, target, move, frame, distance, facing, before, after = hit.groups()
        move = int(move)
        assert (swing, target) not in seen, hit[0]
        seen.add((swing, target))
        start, active, reach = WINDOWS[move]
        assert start <= int(frame) < start + active, hit[0]
        assert 0 < float(distance) <= reach and .35 <= float(facing) <= 1, hit[0]
        assert 0 <= float(after) < float(before), hit[0]
        if move in targets:
            if not targets[move]:
                active = re.findall(r"Element selected: (\w+)", log[:len(approach)+len(turn)+hit.start()])
                assert active[-1] == {1:"Water", 4:"Fire"}[move], (move, active)
                capture = f'Tracing Screenshot "ContactNight{move}" taken with size: 1280 x 720'
                assert capture in fight[hit.end():], hit[0]
            targets[move].add(target)
    assert targets[1] & targets[4], ("Need water and fire on the same monster", targets)


if __name__ == "__main__":
    saved = Path(__file__).resolve().parents[1] / "Saved"
    check((saved / "elemental.log").read_text(encoding="utf8", errors="replace"))
    # Preserve this pair separately from the longer contact regression run.
    for move, name in ((1, "ElementalWater"), (4, "ElementalFire")):
        source = saved / "Test" / f"ContactNight{move}.png"
        assert source.stat().st_size > 10240, source
        copyfile(source, source.with_name(name + ".png"))
    print("Verified both elemental hits on one monster and saved both native impact frames.")
