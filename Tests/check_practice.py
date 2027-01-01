"""No spawned target, stat injection, inventory use or developer shortcuts."""
from pathlib import Path
import re

saved = Path(__file__).resolve().parents[1] / "Saved"
log = (saved / "practice.log").read_text(encoding="utf8", errors="replace")
assert "LogExit: Exiting" in log and 'r.ScreenPercentage = "100"' in log
assert "Frontier arrived Golden Vale" in log
assert not re.search(r"DBSelection:|FAIL:|Error:|Ensure condition failed|> [\d.]+ (set|practice) ", log)
moves = re.findall(r"DBScript:\s+[.\d]+ Attacking/(\w+)",log)
assert moves == "Light1 Heavy Kick Palm Crescent LightLance Mend DawnSurge".split(), moves
assert "Radiant Shield cast" in log
checks = re.findall(r"> [\d.]+ say[^\n]*\n[^\n]*? hp (\d+) st \d+ fo (\d+)", log)
assert len(checks)==3 and checks[:2]==[("124","100")]*2 and checks[2][0]=="124",checks
for name in "Blade Heavy Wave Gather Focus Beam Tail Heal Surge Ward".split():
    assert f'Screenshot "Practice{name}" taken with size: 1280 x 720' in log, name
    assert (saved/"Test"/f"Practice{name}.png").stat().st_size>10240
print("Verified all eight moves, full-health healing, shield and passive Focus without a target.")
