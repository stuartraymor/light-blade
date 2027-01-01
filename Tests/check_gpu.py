"""Summarize UE's inclusive graphics queue events for five populated viewpoints."""
from csv import DictWriter
from pathlib import Path
import re
import sys


STAGES = ("Golden Vale", "Sprint", "Granary", "Hollowpine", "Combat")


def foliage(chunk, stage):
    # The GPU profiler primitive column alone misses indirect vegetation.
    # Keep sections, shadow views and component cull ranges distinguishable.
    for match in re.finditer(
        r"LogStaticMesh: Display: lod:(\d+)/(\d+) +section:(\d+)/\d+ +runs: +\d+ +"
        r"inst: +(\d+) +tris: +(\d+) +cast shadow:\d +cull: +(\d+) +shadow:(\d+) +(\S+) +(\S+)", chunk
    ):
        lod, total, section, instances, triangles, cull, shadow, mesh, material = match.groups()
        if shadow != "0":
            continue
        yield {"Stage": stage, "Mesh": mesh.rsplit(".", 1)[-1], "Material": material,
               "CullCm": cull, "LOD": lod, "Levels": total, "Section": section,
               "Instances": int(instances), "Triangles": int(triangles)}


def events(chunk):
    # Queue markers in this log can have the same names. Ignore the empty
    # setup event and take the longest occurrence of each inclusive scope.
    costs = {}
    for line in chunk.splitlines():
        if "LogRHI: Display:" not in line or "|" not in line:
            continue
        cells = [s.strip() for s in line.split("|")]
        if len(cells) < 15 or not cells[-3].endswith(" ms"):
            continue
        name = cells[-2].split(" DDM_", 1)[0]
        if name not in {"Scene", "PrePass", "RenderVelocities(Opaque)", "BasePass",
                        "ShadowDepths", "Lights", "PostProcessing"}:
            continue
        ms = float(cells[-3].split()[0])
        if ms > costs.get(name, 0):
            costs[name] = ms
            if name == "BasePass":
                costs["BaseDraws"] = int(cells[-8])
    return costs


def report(log):
    text = log.read_text(encoding="utf8", errors="replace")
    assert "LogExit: Exiting" in text and 'r.ScreenPercentage = "100"' in text
    assert not re.search(r"Error:|FAIL:|Ensure condition failed", text)
    chunks = re.split(r"DBScript:\s+[.\d]+ > [.\d]+ gpupass", text)[1:]
    assert len(chunks) == len(STAGES), len(chunks)
    rows = []
    batches = []
    for stage, chunk in zip(STAGES, chunks):
        data = events(chunk)
        instances = list(foliage(chunk, stage))
        assert instances, f"{stage} has no foliage draw data"
        batches.extend(sorted(instances, key=lambda row: row["Triangles"], reverse=True))
        data["FoliageTriangles"] = sum(row["Triangles"] for row in instances)
        assert data.get("BasePass", 0) > 0 and data.get("Scene", 0) >= data["BasePass"], (stage, data)
        rows.append({"Stage": stage, **data})
        print(f"{stage}: {data['Scene']:.2f} ms scene, {data['BasePass']:.2f} ms base, {data['BaseDraws']} base draws")
    with log.with_name("gpu.csv").open("w", newline="", encoding="utf8") as stream:
        writer = DictWriter(stream, fieldnames=list(dict.fromkeys(key for row in rows for key in row)))
        writer.writeheader()
        writer.writerows(rows)
    with log.with_name("foliage.csv").open("w", newline="", encoding="utf8") as stream:
        writer = DictWriter(stream, fieldnames=list(batches[0]))
        writer.writeheader()
        writer.writerows(batches)


if __name__ == "__main__":
    report(Path(sys.argv[1]))
