"""Verify the optional escort is earned by walking and paid only at handoff."""
from pathlib import Path
import re
import sys


def verify(path: Path):
    log = path.read_text(encoding="utf-8", errors="replace")
    assert "LogExit: Exiting" in log and "-FreshFrontierTest" in log and "-PatrolTest" in log
    assert not re.search(r"FAIL:|Error:|Ensure condition failed", log)
    steps = [tuple(map(float, row)) for row in re.findall(
        r"pace route=(-?\d+) cm=(\d+) gold=(\d+) gap=([\d.]+)", log)]
    assert len(steps) == 15, steps
    assert steps[0][:3] == steps[1][:3] == (22, 0, 0), "Waiting must not earn an escort"
    assert all(route == 22 and gold == 0 and gap < 790 for route, _, gold, gap in steps[:-1]), steps
    assert all(a[1] <= b[1] for a, b in zip(steps, steps[1:-1]))
    assert any(0 < cm < 1000 for _, cm, _, _ in steps)
    assert steps[-2][1] == 1000 and steps[-1][:3] == (-1, 0, 19), steps
    assert log.count("Escort completed route=22 cm=1000 gold=0") == 1
    assert log.count("Parcel accepted ") == log.count("Parcel delivered ") == 1
    assert "Parcel delivered 22 to Nessa paid 19 total 19" in log
    saves = re.findall(r"verified trade save gold=(\d+) parcel=(-?\d+)", log)
    assert saves == [("0", "22")] * 2 + [("19", "-1")] * 3, saves
    print(f"Vale escort verified. Peak gap {max(row[3] for row in steps[:-1]):.0f} cm. "
          "Ten metres walked, 14 + 5 gold on delivery, repeat collection refused.")


if __name__ == "__main__":
    verify(Path(sys.argv[1]))
