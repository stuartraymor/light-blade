"""Check the local coat materials and optional -WildlifeTrace or -FrontierTest logs.

Supply two completed runs to compare placement for a repeated -WildlifeSeed=N.
Use --flight with a run that takes the player into a wildlife group.
Use --road to check actual escapes from both carts and monsters across one
or more runs. A quiet route is expected with some seeds.
"""
import argparse
from pathlib import Path
import re

from check_art_preview import CONTENT, references


def check_materials():
    texture = "LightBlade/World/T_CoatDensity"
    for name in ("M_FieldFur", "M_FieldFleece", "T_CoatDensity"):
        package = f"LightBlade/World/{name}"
        deps = set(references(CONTENT / (package + ".uasset")))
        assert package in deps and texture in deps, (package, deps)
    print("Verified both coat materials and their shared density texture.")


def check_log(path, require_flight, escaped=None):
    text = path.read_text(encoding="utf-8", errors="replace")
    assert "LogExit: Exiting" in text and not re.search(r"Error:|FAIL:|Ensure condition failed", text), path
    seeds = re.findall(r"Wildlife seed=(-?\d+)", text)
    assert len(seeds) == 1, f"Expected a single wildlife session in {path}, got {seeds}"
    bands = {}
    for row in re.finditer(r"Wildlife band=(\d+) site=(.+?) size=(\d+) centre=([-.\d]+),([-.\d]+)", text):
        index, site, size, x, y = row.groups()
        assert int(index) == len(bands) and 1 <= int(size) <= 4, row.group()
        bands[int(index)] = (site, int(size), float(x), float(y))
    vale = [size for site, size, *_ in bands.values() if site == "Golden Vale"]
    trail = [size for site, size, *_ in bands.values() if site == "Lanternwood Trail"]
    assert len(vale) in (4, 5) and max(vale) >= 3, ("Vale groups", vale)
    assert sorted(trail) == [1, 2], ("Trail groups", trail)
    flights = re.findall(r"Wildlife flight band=(\d+) size=(\d+) distance=([.\d]+)m(?: source=(\w+))?", text)
    for index, size, distance, cause in flights:
        limit = {"monster": 12.6, "cart": 7.4, "player": 13.3, "": 13.3}[cause]
        assert int(size) == bands[int(index)][1] and 0 <= float(distance) <= limit, (index, size, distance)
    if require_flight:
        assert any(int(size) > 1 and cause in ("", "player") for _, size, _, cause in flights), "No player group alarm in this run"
    alarms = set()
    retreats = set()
    for signal in re.finditer(
        r"Wildlife (flight|retreat|escaped) band=(\d+) [^\r\n]*?source=(cart|monster)"
        r"(?: from=([.\d]+)cm to=([.\d]+)cm| gained=([.\d]+)cm)?", text
    ):
        event, band, cause, start, end, gain = signal.groups()
        assert int(band) in bands
        if event == "flight":
            alarms.add((band, cause))
        elif event == "retreat":
            assert (band, cause) in alarms and float(end) > float(start) + 15, signal.group()
            retreats.add((band, cause))
        else:
            assert (band, cause) in retreats and float(gain) >= 100., signal.group()
            if escaped is not None:
                escaped.add(cause)
            print(f"Band {band} moved {gain} cm farther from the {cause} alarm point.")
    print(f"{path.name} seed {seeds[0]}, {len(bands)} groups, {len(flights)} alarms.")
    return seeds[0], bands


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", type=Path, nargs="*")
    parser.add_argument("--flight", action="store_true")
    parser.add_argument("--road", action="store_true", help="Require cart and monster escapes across the provided logs")
    args = parser.parse_args()
    if (args.flight or args.road) and not args.logs:
        parser.error("--flight and --road require a gameplay log")
    check_materials()
    recorded = {}
    escaped = set()
    for log in args.logs:
        seed, centres = check_log(log, args.flight, escaped)
        assert recorded.setdefault(seed, centres) == centres, f"Placement changed for seed {seed}"
    if args.road:
        assert escaped == {"cart", "monster"}, ("Missing cart or monster escape", escaped)
