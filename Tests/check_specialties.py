"""Check native input, rendered ability frames and actual move order."""
import re
from pathlib import Path

saved = Path(__file__).resolve().parents[1] / "Saved"
log = (saved / "specialties.log").read_text(encoding="utf8", errors="replace")
assert "LogExit: Exiting" in log and 'r.ScreenPercentage = "100"' in log
assert not re.search("FAIL:|Error:|Ensure condition failed", log)
def check_moves(section, keys, moves):
    inputs = re.findall(r"> [\d.]+ key (One|Two|Three|Four|Five|Six|Seven|Eight|Tab)\b", section)
    actions = re.findall(r"DBScript: +[.0-9]+ Attacking/(\w+)", section)
    assert inputs == keys.split(), inputs
    assert actions == moves.split(), actions


day, night = log.split("shot KitSurge")
night, shield = night.split("shot NightClear")
shield, swapped = shield.split("shot SkillsSwapped")
check_moves(day, "One Two Three Four Five Six Seven Eight",
            "Light1 Heavy Kick Palm Crescent LightLance Mend DawnSurge")
check_moves(night, "Tab Eight One Two", "DawnSurge Light1 Heavy")
assert re.search(r"key SpaceBar.*?Radiant Shield cast.*?shot NightShield.*?Ready/-\s+hp 100 st 100 fo 75\b",
                 shield, re.S), "Shield failed to cast or debit 25 focus"
assert log.count("Radiant Shield cast") == 1
assert re.findall(r"> [\d.]+ click 1620 (\d+)", shield) == ["186", "243", "458", "515"]
check_moves(swapped, "One Two Five Six", "Heavy Light1 LightLance Crescent")
frames = ["Kit" + frame for frame in
          "Vale Slash Heavy Kick Palm Crescent Lance MendRelease Mend Surge Smith SmithB".split()]
frames += "NightSurge NightFade NightFixture NightWick HoodFront HoodSide HoodBack ValeClouds".split()
frames += "NightSkills NightWater NightFire NightClear NightShield SkillsSwapped".split()
for name in frames:
    assert f'Screenshot "{name}" taken with size: 1280 x 720' in log, name
    assert (saved / "Test" / (name + ".png")).stat().st_size > 10240
print(f"Verified direct sword and magic keys, Space shield, F2 swaps and {len(frames)} native 720p frames.")
