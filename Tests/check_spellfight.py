"""Verify two ranged hits and a tonic-funded Mend during the wolf's attack."""
from pathlib import Path
import re


def check(log):
    assert "LogExit: Exiting" in log and 'r.ScreenPercentage = "100"' in log
    assert re.search(r"DBScript:\s+[.\d]+ finished", log)
    assert not re.search(r"FAIL:|Error:|Ensure condition failed", log)
    assert "Frontier arrived Hollowpine Road" in log and "pack 26 alive 11 engaged 0" in log
    preview = "WolfVI: Hollowpine lead wolf" in log
    lead = "Wolf Demon" if preview else "Ghoul Wolf"
    assert log.count("DBSelection:") == 1 and f"DBSelection: {lead}" in log
    assert log.count("Radiant Shield cast") == 1
    arrival = r"Hollowpine night arrival: night=1, in combat=0" if preview else r"key B\b.*?travel 26"
    assert re.search(arrival + r".*?key SpaceBar.*?Radiant Shield cast.*?shot PackShield.*?clickfoe", log, re.S)
    # 'say' reports the selected wolf's health, even when no animation changed.
    steps = re.findall(r"DBScript:\s+[.\d]+ ([^\r\n]+)", log)
    reports = [result for command, result in zip(steps, steps[1:]) if command.endswith(" say")]
    assert len(reports) == 6, reports
    samples = []
    for report in reports[:4]:
        match = re.search(r"fo (\d+) foe (\d+)/(\d+) at (\d+) cm", report)
        assert match, report
        samples.append(tuple(map(int, match.groups())))
    assert len({row[2] for row in samples}) == 1 and samples[0][1] == samples[0][2], samples
    assert samples[0][0] == 75 and samples[1][0] == samples[2][0] == 25, samples
    assert samples[1][1] == samples[2][1], samples
    spell_steps = "\n".join(steps).rsplit("> 0.4 say", 1)[0]
    attacks = re.findall(r"Attacking/(\w+)", spell_steps)
    assert set(attacks) == {"LightLance", "Crescent"}, attacks
    for i, key, move, shot, reach in ((0, "Six", "LightLance", "PackLance", 1280),
                                      (2, "Five", "Crescent", "PackCrescent", 930)):
        start, end = samples[i:i+2]
        assert 340 < start[3] <= reach and end[1] < start[1], (move, start, end)
        section = spell_steps.split(f"> 0 key {key}", 1)[1].split(" say\n", 1)[0]
        assert f"Attacking/{move}" in section and f"shot {shot}" in section, section
        print(f"{move} from {start[3]} cm reduced wolf HP from {start[1]} to {end[1]}.")

    # Measure the same hero before the tonic, after drinking and after Mend.
    # Passive focus recovery below 25 can cross a rounding boundary before W.
    healing = "\n".join(steps).rsplit("> 0.4 say", 1)[1]
    assert re.search(r"> 0 key W\b.*?> 0 key Seven\b.*?Attacking/Mend.*?shot PackMend",
                     healing, re.S), healing
    # W can be used during the final frames of the previous Crescent.
    # Once Mend begins no other attack may interrupt the healing sample.
    assert not re.search(r"> [\d.]+ set ", healing), healing
    assert not re.search(r"Attacking/(?!Mend)", healing[healing.index("Attacking/Mend"):]), healing
    assert re.search(r"vs (Windup|Strike)/", healing), healing
    bags = re.findall(r"panel -1 magic \d wasd 0 items (\d+) (\d+) (\d+) (\d+)", healing)
    assert len(bags) == 2, bags
    before, after = [list(map(int, bag)) for bag in bags]
    before[1] -= 1
    assert after == before, bags
    stats = [tuple(map(int, re.search(r"hp (\d+) st \d+ fo (\d+)", row).groups()))
             for row in reports[3:]]
    (hp, focus), (tonic_hp, funded), (healed, remaining) = stats
    assert focus < 25 and 50 <= funded - focus <= 51, stats
    assert remaining == funded - 25 and hp == tonic_hp < healed, stats
    print(f"Focus {focus} -> {funded} -> {remaining}. Mend raised HP from {hp} to {healed}.")


if __name__ == "__main__":
    saved = Path(__file__).resolve().parents[1] / "Saved"
    log = (saved / "spellfight.log").read_text(encoding="utf8", errors="replace")
    check(log)
    for name in ("PackShield", "PackLance", "PackCrescent", "PackMend"):
        assert f'Tracing Screenshot "{name}" taken with size: 1280 x 720' in log, name
        assert (saved / "Test" / (name + ".png")).stat().st_size > 10240, name
