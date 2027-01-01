from pathlib import Path
import re

saved = Path(__file__).resolve().parents[1] / "Saved"
log = (saved / "first-hit.log").read_text(encoding="utf8",errors="replace")
assert "LogExit: Exiting" in log and "Element selected: Water" in log
assert not re.search("FAIL:|Error:|Ensure condition failed",log)
shots = re.findall(r"DBScript:\s+([.\d]+) > 0.032 shot FirstHit(\d+)",log)
assert len(shots)==13
for i,(stamp,number) in enumerate(shots):
    assert int(number)==i+1 and abs(float(stamp)-float(shots[0][0])-i/30)<.011
    assert f'Screenshot "FirstHit{number}" taken with size: 1280 x 720' in log
    assert (saved/"Test"/f"FirstHit{number}.png").stat().st_size>10240
assert re.search(r"Attacking/Light1.*?foe 71/71.*?foe 6[0-9]/71",log,re.S)
print("Captured 13 first-swing frames at 30 Hz with confirmed wolf damage.")
