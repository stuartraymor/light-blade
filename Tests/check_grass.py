"""Report submitted grass runs per camera in test-gpu-pass.bat.
These are CPU instance runs, before GPU occlusion and material rejection.
"""
from pathlib import Path
import re
from collections import Counter

path = Path(__file__).resolve().parents[1] / "Saved/gpu-pass.log"
views = ["Vale", "Sprint", "Hollowpine", "Pack"]
pattern = re.compile(r"lod:(\d+)/(\d+).*?inst:\s*(\d+)\s+tris:\s*(\d+).*?\bshadow:0\s+.*/(grass2|grass0|grass1|grass_dry0)\.")
groups = re.split(r"DBScript: +[\d.]+ > [\d.]+ gpupass", path.read_text(encoding="utf8", errors="replace"))[1:]
assert len(groups) == len(views), "Run test-gpu-pass.bat to completion"
for view, group in zip(views, groups):
    counts = Counter()
    triangles = full_detail = 0
    for lod, levels, instances, tris, asset in pattern.findall(group):
        counts[asset, int(lod)] += int(instances)
        blades = 26 if asset == "grass_dry0" else 34
        assert int(levels) == 2 and int(lod) in (0, 1), (asset, levels, lod)
        assert int(tris) == int(instances) * blades * (7 if lod == "0" else 3)
        full_detail += int(instances) * blades * 7
        triangles += int(tris)
    print(view, triangles, "submitted triangles vs", full_detail, "at full detail")
    for mesh in sorted({key[0] for key in counts}):
        assert counts[mesh, 1] > 0, (view, mesh)
        print(f"  {mesh}: {counts[mesh, 0]} full, {counts[mesh, 1]} reduced")
    assert counts, f"No HISM grass runs for {view}"
