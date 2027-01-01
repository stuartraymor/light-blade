"""Check the two solo duels and confirm live input reaches each encounter."""
from pathlib import Path
import re

saved = Path(__file__).resolve().parents[1] / "Saved"
log = (saved / "adversaries.log").read_text(encoding="utf8", errors="replace")
assert 'r.ScreenPercentage = "100"' in log and "LogExit: Exiting" in log
assert not re.search("Error:|FAIL:|Ensure condition failed|Failed to compile Material", log)
for kind, site in (("open", -1), ("closed", 26), ("closed", 27)):
    assert f"Knight helmet {kind} site {site}" in log
for name in ("KnightPortrait", "KnightProfile"):
    assert f'Tracing Screenshot "{name}" taken with size: 1280 x 720' in log
    assert (saved / "Test" / (name + ".png")).stat().st_size > 10240
heavy_hits = 0
for enemy, prefix in (("Corrupted Knight", "Knight"), ("Dark Forest Sorcerer", "Sorcerer")):
    _, click, log = log.partition("clickfoe")
    assert click
    selection, start, tail = log.partition("engaged " + enemy)
    assert start, enemy
    duel, finish, log = tail.partition("fight WON after ")
    assert finish and float(log.split()[0]) > 0, enemy
    closing, reached, opening = duel.partition("approach ")
    assert reached and "Attacking/" not in selection + closing, enemy
    distance = float(opening.split()[0])
    assert 0 < distance <= 360, (enemy, distance)
    assert "Attacking/Heavy" in opening and "Attacking/Light" in opening, enemy
    # The first light swing has not connected on its startup frame.
    before_light = opening.split("Attacking/Light", 1)[0] + opening.split("Attacking/Light", 1)[1].splitlines()[0]
    health = [int(n) for n in re.findall(r"foe (\d+)/", before_light)]
    if health[-1] < health[0]:
        heavy_hits += 1
        print(enemy, "opening heavy damage", health[0] - health[-1])
    else:
        # A live counter can interrupt startup. A silent miss still fails.
        player_hp = [int(n) for n in re.findall(r"hp (\d+)", before_light)]
        assert "Flinching/- vs Strike/" in before_light and min(player_hp) < player_hp[0], (enemy, health)
        print(enemy, "opening heavy interrupted, incoming damage", player_hp[0] - min(player_hp))
    for pose in ("Strike", "Close"):
        name = prefix + pose
        assert f'Tracing Screenshot "{name}" taken with size: 1280 x 720' in duel, name
        assert (saved / "Test" / (name + ".png")).stat().st_size > 10240
    print(enemy, log.split()[0], "seconds")
assert heavy_hits, "No opening heavy connected in either encounter"
