"""Check the selected hound and the VI spiders in the same encounter."""
from pathlib import Path
import re
import sys


def verify(log):
    text = log.read_text(encoding="utf-8", errors="replace")
    for needle in (
        "LogExit: Exiting", "verified night lighting", "Frontier arrived Blackthorn Moor",
        "HunterLOD World/Distance/SK_OssuaryHoundBeastVI, 3 LODs",
        "OssuaryVI pose Idle from SK_OssuaryHoundBeastVIIdle",
        "OssuaryVI: Blackthorn hound, 6 clips, 3 LODs",
        "OssuaryFinish: hide slot",
        "HunterLOD World/Distance/SK_OrbSpiderColonyVI, 3 LODs",
        "SpiderVI: Webspinner Orb, 4 clips",
        "SpiderVI: eight iris caps on Head",
        "engaged Ossuary Hound",
    ):
        assert needle in text, needle
    # FName preserves the spelling used when a bone name was first registered.
    assert re.search(r"Hunter eyes: SK_OssuaryHoundBeastVI on head, skinned irises across "
                     r"3 LODs, bone \d+ hide \d+", text, re.I), "Missing skinned iris or jaw paint"
    rails = re.findall(r"Blackthorn split rail triangles=(\d+)", text)
    assert len(rails) == 1 and 0 < int(rails[0]) <= 10000, ("Fence budget", rails)
    assert "Hunt rig spotted_webspinner" not in text and "SpiderVI: incomplete assets" not in text
    assert not re.search("FAIL:|Error:|Ensure condition failed", text)
    counts = re.findall(r"pack 27 alive (\d+) engaged (\d+)", text)
    assert len(counts) == 2 and int(counts[0][1]) > 0, counts
    assert int(counts[0][0]) >= int(counts[-1][0]), counts
    print(f"VI Ossuary Hound and Orb Spider loaded with three mesh levels and six/four clips. Group activity {counts}.")


if __name__ == "__main__":
    verify(Path(sys.argv[1]))
