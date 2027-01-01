"""Validate both Unreal runs and reject stale screenshots from previous tests."""
import re
import sys
from pathlib import Path

saved = Path(__file__).resolve().parents[1] / "Saved"
first, tour = [(saved / (name+".log")).read_text(encoding="utf-8",errors="replace")
               for name in ("frontier","tour")]
for log in (first,tour):
    assert 'Set new viewmode:' not in log, 'Debug key altered the viewport'
    problem = re.search(r"Error:|Ensure condition failed|DBScript:.*FAIL:|Missing painted material|Failed to compile Material",log)
    assert not problem, problem.group()
    assert "fight WON" in log and "LogExit: Exiting" in log, "Hunt or shutdown incomplete"
assert "kills 0 edge 0" in first and "Forge edge 1 spent 1" in first, "Fresh profile or forge failed"
assert "kills 1 edge 1" in tour and "kills 2 edge 1" in tour, "Reload or second kill failed"
stops = re.findall(r"Frontier arrived (.+?) X=",tour)
assert len(set(stops)) == 28 and len(stops) == 33, stops
assert "Village service 0 draughts 5" in tour and "Village service 1" in tour, "Village interaction failed"
assert "Frontier Rootcoil:" in first and "Night fixtures " in tour, "Rig or lighting unavailable"
begin = (saved / "trial-build.log").stat().st_mtime
shots = "Start Hunter Portrait Routes Battle Forge Night Reload Dawn Vista Detail Lamps LampTrail NightHollow NightFrost NightQuay Rowan Tide Knight Sorcerer BoarCombat Kaelen Magic Settings NightGate".split()
shots.extend("Site%d" % n for n in range(1,28))
for picture in shots:
    info = (saved/"Test"/(picture+".png")).stat()
    assert info.st_mtime >= begin and info.st_size > 10240, picture
print(f"Passed both hunts, forge, saved progression, all 28 locations and {len(shots)} screenshots.")

if "--adversaries" in sys.argv:
    duel = (saved/"adversaries.log").read_text(encoding="utf-8", errors="replace")
    assert "LogExit: Exiting" in duel and "Error:" not in duel and "FAIL:" not in duel
    assert "engaged Corrupted Knight" in duel and "engaged Dark Forest Sorcerer" in duel
    assert duel.count("fight WON") == 2 and "kills 4 edge 1" in duel, "Duel progression failed"
    for name in ("KnightStrike", "KnightClose", "SorcererStrike", "SorcererClose"):
        shot = (saved/"Test"/(name+".png")).stat()
        assert shot.st_mtime >= (saved/"tour.log").stat().st_mtime and shot.st_size > 10240, name
    print("Passed both additional duels and four combat captures.")
