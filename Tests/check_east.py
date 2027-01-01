"""Check the 29 m East Lantern gate from both directions and after dark."""
from pathlib import Path
import re

saved = Path(__file__).resolve().parents[1] / "Saved"
for name, shots in (("east", ("EastArrival", "EastGallery", "EastReturn")),
                    ("east-night", ("EastNight", "EastFlame"))):
    log = (saved / (name + ".log")).read_text(encoding="utf8", errors="replace")
    assert 'r.ScreenPercentage = "100"' in log and "LogExit: Exiting" in log
    assert not re.search("Error:|FAIL:|Ensure condition failed|Failed to compile Material|Dead/-", log)
    assert "cover oak" in log and "gate 170.0 above 170.0" in log
    for shot in shots:
        assert f'Tracing Screenshot "{shot}" taken with size: 1280 x 720' in log, shot
        assert (saved / "Test" / (shot + ".png")).stat().st_size > 10240
    positions = [(float(x), float(y)) for x, y in re.findall(r"DBScript: +[.\d]+ X=([.\d]+) Y=([-.\d]+)", log)]
    print(name, positions)
    assert all(abs(y + 3953) < 100 for x, y in positions)
    if name == "east":
        arrival, approach, inside, returned = (x for x, y in positions)
        assert abs(arrival - 128387) < 10 and 129700 < approach < 130500
        assert inside > 131550 and returned < 129200
    else:
        assert "> 1 key B" in log and 129500 < positions[0][0] < 130550
