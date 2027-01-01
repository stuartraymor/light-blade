"""Refresh the gameplay review from two completed test-native logs."""
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
LABELS = ("360° turn", "Vale sprint", "Granary entry", "Group fight")


def samples(path):
    log = path.read_text(encoding="utf-8", errors="replace")
    if not all(s in log for s in ('r.ScreenPercentage = "100"', "fight WON", "LogExit: Exiting")) or "FAIL:" in log:
        raise ValueError(f"Unverified or incomplete native run in {path}")
    windows = re.findall(r"DBScript:\s+[\d.]+ > [\d.]+ fps (\d+)", log)
    summary = re.findall(r"average ([\d.]+) frames a second, slowest frame (\d+) ms, p95 ([\d.]+) ms, p99 ([\d.]+) ms \((\d+) frames\)", log)
    stages = re.findall(r"stage averages ms game ([\d.]+) render ([\d.]+) RHI ([\d.]+) GPU ([\d.]+)", log)
    pacing = re.findall(r"pacing (\d+) frames over 40ms, (\d+) over 50ms, longest over 50ms streak (\d+) of (\d+) frames", log)
    if windows != ["6", "8", "2", "3"] or any(len(rows) != 4 for rows in (summary, stages, pacing)):
        raise ValueError(f"Unexpected benchmark sequence in {path}")
    if any(row[-1] != pace[-1] for row, pace in zip(summary, pacing)):
        raise ValueError(f"Frame counts disagree in {path}")
    return [(fps, p95, p99, peak) for fps, peak, p95, p99, _ in summary], stages, pacing


def refresh(old, new):
    board = ROOT / "Previews" / "FieldReview.html"
    html = board.read_text(encoding="utf-8")
    previous = samples(old)[0]
    current, stages, pacing = samples(new)
    tables = [[a + b for a, b in zip(previous, current)], stages, pacing]
    start = html.index("<h2>Frame times</h2>")
    end = html.index("</table>", html.index("<h3>Frame pacing</h3>", start))
    section = html[start:end]
    for name, values in zip(LABELS, zip(*tables)):
        rows = iter(values)
        def replace(match):
            return match[1] + "".join(f"<td>{v}</td>" for v in next(rows)) + "</tr>"
        section, count = re.subn(r"(<tr><td>" + re.escape(name) + r"</td>)(?:<td>[\d.]+</td>)+</tr>", replace, section)
        if count != len(tables):
            raise ValueError(f"Unexpected table layout for {name}")
    board.write_text(html[:start] + section + html[end:], encoding="utf-8")


if __name__ == "__main__":
    before, after = sys.argv[1:]
    refresh(Path(before), Path(after))
