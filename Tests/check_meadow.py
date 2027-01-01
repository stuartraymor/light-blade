"""Compare three identical Vale runs and isolate meadow tile replacement costs."""
from pathlib import Path
import re
from statistics import median

log = (Path(__file__).resolve().parents[1]/"Saved/meadow.log").read_text(encoding="utf8",errors="replace")
assert "LogExit: Exiting" in log and 'r.ScreenPercentage = "100"' in log
assert not re.search("FAIL:|Error:|Ensure condition failed", log)
samples = re.findall(r"average ([.\d]+) frames a second, slowest frame (\d+) ms, p95 ([.\d]+) ms, p99 ([.\d]+) ms", log)
stages = re.findall(r"stage averages ms game ([.\d]+) render ([.\d]+) RHI ([.\d]+) GPU ([.\d]+)", log)
assert len(samples) == len(stages) == 12
print("Median across 3 runs: FPS, max, p95, p99, game, render, RHI, GPU (ms)")
for i, label in enumerate(("start", "sprint", "end", "midway")):
    rows = [samples[j]+stages[j] for j in range(i,12,4)]
    print(label, *(median(map(float,col)) for col in zip(*rows)))
swaps = []
for chunk in log.split("> 0 fps 8 42")[1:]:
    window = chunk.split("average ",1)[0]
    swaps.extend(re.findall(r"MeadowTiming frame=.*?initial=0 .*? ms (.*)",window))
assert swaps
counts = [dict(re.findall(r"(\w+)=([.\d]+)",line)) for line in swaps]
print(len(swaps), "sprint swaps, CPU submission median / peak (ms)")
for key in counts[0]:
    series = [float(row[key]) for row in counts]
    print(key, median(series), max(series))
