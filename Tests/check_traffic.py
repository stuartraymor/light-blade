"""Check motion and the delivery/reward loop exercised by field-traffic.txt."""
from pathlib import Path
import math
import re
import sys


def verify(log: Path) -> None:
    text = log.read_text(encoding="utf-8", errors="replace")
    assert "LogExit: Exiting" in text and "-PatrolTest" in text
    assert not re.search(r"Error:|FAIL:|Ensure condition failed", text)
    assert "Caravan routes 10 physical companies 1" in text
    assert "Caravan built 4 walkers and 2 wheels" in text
    if "-StartTraveller" in text:
        assert "KaelenPreview active KaelenTrail bones=53" in text
        assert "Wren: walking StablehandMasterClose bones=53 face=1" in text
        trees = re.findall(r"Field canopy (\w+) ready=1 instances=([1-9]\d*)", text)
        assert {t[0] for t in trees} == {"WindPine","RidgePine","BlackFir","LightningPine","Copse","YoungFir"}
        assert "SpiderVI: damp carapace on slot" in text
    clearance = re.findall(r"RouteClearance stop=(\d+) samples=(\d+) blocked=(\d+) trees=(\d+)", text)
    assert len(clearance) == 10 and len({row[0] for row in clearance}) == 10
    for stop, samples, blocked, trees in clearance:
        assert int(samples) > 50 and blocked == trees == "0", ("blocked cart", stop, blocked, trees)
    grips = [float(value) for value in re.findall(r"peak palm-to-handle ([.\d]+) cm", text)]
    assert grips and max(grips) < 2, ("hands left grips", grips)
    checks = sum(int(row[1]) for row in clearance)
    print(f"Ten cart routes clear at {checks} sampled positions. Worst hand gap {max(grips):.2f} cm.")
    boots = re.findall(r"Caravan boot probes=(\d+) peak air before ([.\d]+) cm after ([.\d]+) cm", text)
    if boots:
        worst = max(float(row[2]) for row in boots)
        assert worst < 4, ("unsupported boot", worst)
        print(f"{boots[-1][0]} walker poses. Peak predicted sole clearance without fitting "
              f"{max(float(row[1]) for row in boots):.2f} cm, fitted {worst:.2f} cm.")
    if "PerfShepherd" in text:
        escorts = re.findall(
            r"EscortClearance stop=(\d+) probes=(\d+) bends=(\d+) diverted=\d+ blocked=(\d+) "
            r"swings=(\d+) hullGap=([-.\d]+) personGap=([-.\d]+)", text)
        assert len(escorts) == 10 and len({row[0] for row in escorts}) == 10
        assert sum(int(row[1]) for row in escorts) == checks*3
        for stop, probes, bends, blocked, swings, hull, person in escorts:
            assert int(bends) > 0 and int(probes) > 100
            assert blocked == swings == "0", ("escort obstruction", stop, blocked, swings)
            assert min(float(hull), float(person)) > 0, ("escort gap", stop, hull, person)
        walkers = re.findall(r"VillageWalk plan local=(\d+) stop=(\d+) span=(\d+)", text)
        assert len({walker[0] for walker in walkers}) == 9, walkers
        assert len({walker[1] for walker in walkers}) == 7, walkers
        assert all(int(walker[2]) >= 350 for walker in walkers)
        assert "VillageWalk moving local=16" in text
        assert "VillageWalk greeting local=16 near=1" in text
        assert "Village conversation Wren / Shepherd" in text
        print(f"All {checks*3} escort stations clear. Nine walking routes in seven settlements. Wren stopped to talk.")
    for approach in ("Golden Vale", "Greenvale", "Lanternwood Trail", "Alder Hollow"):
        assert f"Caravan approach {approach}" in text, approach
    positions = [tuple(map(float, p)) for p in re.findall(
        r"caravan at ([-.\d]+) ([-.\d]+) ([-.\d]+) route (-?\d+) carrying (-?\d+) gold (\d+)", text)]
    assert len(positions) == 7, positions
    start, end, greet, accepted, paused, paid, _ = positions
    travel = math.dist(start[:3], end[:3])
    assert 200 < travel < 600, ("merchant walking distance", travel)
    assert greet[3:] == (22, -1, 0), greet
    assert accepted[3:] == paused[3:] == (22, 22, 0)
    assert math.dist(accepted[:3], paused[:3]) < 6, ("did not pause", positions)
    assert paid[4:] == (-1, 14), paid
    assert text.count("Parcel accepted 22 to 6 for Nessa") == 1
    assert text.count("Parcel delivered 22 to Nessa paid 14 total 14") == 1
    assert text.count("Village gift Nessa total 3") == 1
    if "> 0.1 checktrade" in text:
        assert re.findall(r"verified trade save gold=(\d+) parcel=(-?\d+)", text) == [("0", "22"), ("0", "-1")]
    if "PerfMarket" in text:
        sales = re.findall(r"Provision sale seller=(.+?) item=(\w+) cost=(\d+) count=(\d+) gold=(\d+)", text)
        assert sales == [
            ("Nessa", "Healing", "5", "4", "9"),
            ("Nessa", "Healing", "5", "5", "4"),
            ("Nessa", "Focus", "4", "3", "0"),
        ], ("unexpected purchase or charge", sales)
        assert "panel 1 magic 0 wasd 0 items 5 3 3 1" in text
        print("Market clicks bought two draughts and one focus tonic. Over-cap and over-budget clicks spent nothing.")
    print(f"Convoy walked {travel:.0f} cm, stopped to talk, delivered once and granted one meal.")


if __name__ == "__main__":
    verify(Path(sys.argv[1]))
