"""Verify Wren's field notes from the player camera and saved snapshots."""
from pathlib import Path
import re
import sys


def verify(path: Path):
    log = path.read_text(encoding="utf8", errors="replace")
    assert "LogExit: Exiting" in log and "-FreshFrontierTest" in log
    assert not re.search(r"FAIL:|Error:|Ensure condition failed", log)
    assert "verified night lighting" in log
    assert "Wren survey accepted gold=0" in log and log.count("Wren survey paid") == 1
    assert not re.search(r"DBScript: .*?> [\d.]+ (animal|portrait|viewpoint)\b", log)
    records = [tuple(map(int, v)) for v in re.findall(
        r"survey save active=(\d+) kinds=(\d+) paid=(\d+) gold=(\d+)", log)]
    assert len(records) == 8, records
    # Same job on repeat G, facing away and after waiting in the stats menu.
    assert records[:4] == [(1, 0, 0, 0)] * 4, records
    sightings = re.findall(r"Wren sighting (\w+) kinds=(\d+)", log)
    assert len(sightings) == len(set(name for name, _ in sightings)) == 3, sightings
    mask = 0
    for name, value in sightings:
        mask |= {"deer": 1, "hare": 2, "squirrel": 4, "coyote": 8}[name]
        assert int(value) == mask, sightings
    assert records[4:] == [(1, mask, 0, 0), (0, 0, 1, 9), (0, 0, 1, 9), (0, 0, 0, 9)], records
    if "speaker Cobb" in log:
        jobs = re.findall(r"saved bounty stop=(\d+) start=0 kills=0 paid=0 gold=(\d+)", log)
        assert jobs == [("6", "0"), ("6", "9"), ("6", "9")], jobs
        print("Cobb's active bounty survived Wren's payment and the change of watch.")
    print("Observed " + ", ".join(name for name, _ in sightings)
          + ". Wren paid nine gold once. No credit facing away or reading the journal. Rest reopened the survey.")


if __name__ == "__main__":
    verify(Path(sys.argv[1]))
