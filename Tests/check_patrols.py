"""Check a FrontierTest + FreshFrontierTest + PatrolTest log.

Visit the Vale in daylight and Hollowpine at night. Wait a few seconds
at each, resting at Hearthhaven between visits. Pass a second log to
verify variation across two different patrol seeds on the same route.
"""
from pathlib import Path
import re
import sys


def verify(log):
    def events(tag):
        rows = []
        for line in log.splitlines():
            if f"LogTemp: Display: {tag} " not in line and f"LogTemp: {tag} " not in line:
                continue
            values = re.findall(r"(\w+)=([-\d.]+)", line)
            rows.append({name: float(v) if "." in v else int(v) for name, v in values})
        return rows

    assert not re.search(r"PatrolSolo no clear flank|Fatal error:|Ensure condition failed|FAIL:", log)
    population = events("PatrolPopulation")
    spawns = events("PatrolSpawn")
    singles = events("PatrolSolo")
    movement = events("PatrolMotion")
    seeds = events("PatrolSeed")
    assert population and spawns and singles and movement, "Missing isolated patrol diagnostics"
    assert len({p["outing"] for p in population}) == len(population), "Outing was repopulated on restore"
    if seeds:
        assert [s["outing"] for s in seeds] == [p["outing"] for p in population]
        assert len({s["offset"] for s in seeds}) == 1
        assert all(s["seed"] == 4217 + 137 * s["outing"] + s["offset"] for s in seeds)
    for p in population:
        dark = p["night"]
        assert dark in (0, 1)
        scouts = [s for s in spawns if s["outing"] == p["outing"]]
        solos = [s for s in singles if s["outing"] == p["outing"]]
        assert p["regular"] == 43 and p["total"] == 43 + len(scouts)
        assert p["roaming"] == len(scouts)
        assert len(solos) == 8 and {s["site"] for s in solos} == {1, 2, 3, 6, 7, 8, 9, 10}, solos
        for s in scouts + solos:
            assert s["night"] == dark and s["arrival"] >= 2750 and s["player"] >= 2750, s
            assert s["village"] >= 10000 and s["road"] >= (1300 if "kind" in s else 2400), s
        assert all(s["site"] in {1, 2, 9, 10, 22, 23, 25, 26, 27} for s in scouts)
        assert len({s["kind"] for s in scouts}) >= 2, "No species variation"
        lo, hi = (1, 4) if dark else (-2, 0)
        limits = [max(1, min(30, p["hero"] + delta)) for delta in (lo, hi)]
        assert all(limits[0] <= s["level"] <= limits[1] for s in scouts)
        if dark:
            assert 20 <= len(scouts) <= 30, scouts
            for site in (26, 27):
                assert sum(s["site"] == site for s in scouts) >= 2, f"Missing night flank at {site}"
        else:
            assert 4 <= len(scouts) <= 6 and any(s["site"] == 22 for s in scouts), scouts
            assert not any(s["site"] in (26, 27) for s in scouts)
        levels = [s["level"] for s in scouts]
        print("Night" if dark else "Day", p["total"], "monsters including", len(scouts),
              "roamers, levels", min(levels), "to", max(levels), "and 8 clear convoy routes")
    assert {p["night"] for p in population} == {0, 1}, "Rest to compare day and night"
    assert {(0, 22), (1, 26)} <= {(m["night"], m["site"]) for m in movement}, movement
    assert all(m["index"] >= 43 and 0 < m["step"] <= 3. for m in movement), movement
    print("Verified day and night patrol movement at gameplay speed.")
    return (seeds[0]["offset"] if seeds else 0), population, spawns, singles


def compare(first, second):
    offset, population, scouts, solos = first
    other, alternate, new_scouts, new_solos = second
    assert offset != other, "Use different -PatrolSeed values"
    def settings(groups):
        return [(p["outing"], p["hero"], p["night"]) for p in groups]
    assert settings(population) == settings(alternate), "Compare the same outing and hero level"
    for dark in (0, 1):
        def sample(rows, field):
            return [(s["site"], s[field]) for s in rows if s["night"] == dark]
        for field in ("kind", "level", "road"):
            assert sample(scouts, field) != sample(new_scouts, field), f"Unchanged {field}, night={dark}"
        assert sample(solos, "road") != sample(new_solos, "road"), f"Fixed hunt positions, night={dark}"
    print(f"Seeds {offset} and {other} varied species, levels, patrols and roadside hunts on both watches.")


if __name__ == "__main__":
    paths = list(map(Path, sys.argv[1:])) or [Path(__file__).resolve().parents[1] / "Saved/patrols.log"]
    runs = [verify(path.read_text(encoding="utf-8", errors="replace")) for path in paths]
    for run in runs[1:]:
        compare(runs[0], run)
