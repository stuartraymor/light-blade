"""Check two artisan inventories, refused clicks and the on-disk pouch."""
from pathlib import Path
import re
import sys


def verify(path):
    text = path.read_text(encoding="utf-8", errors="replace")
    assert "LogExit: Exiting" in text and "-FreshFrontierTest" in text
    assert not re.search(r"Provision sale|FAIL:|Error:|Ensure condition failed", text)
    trades = re.findall(r"Workshop artisan=(\w+) item=(\w+) count=(\d+) materials=(\d+) silk=(\d+) gold=(\d+)", text)
    assert trades == [
        ("Wren", "Ward", "2", "6", "1", "10"),
        ("Wren", "Stamina", "3", "5", "1", "10"),
        ("Elsbeth", "Healing", "4", "3", "1", "10"),
        ("Elsbeth", "Healing", "5", "1", "1", "10"),
        ("Elsbeth", "Focus", "3", "1", "0", "10"),
    ], trades
    files = re.findall(r"verified trade save gold=(\d+) parcel=-1 materials=(\d+) silk=(\d+)", text)
    assert files == [("0", "0", "0"), ("10", "5", "1"), ("10", "1", "0")], files
    assert re.findall(r"panel 1 magic \d wasd \d items ([0-9 ]+)", text) == ["3 2 3 2", "5 3 3 2"]
    print("Five items crafted, four clicks refused. Gold intact, 5 materials and 3 silk consumed. Both pouches match disk.")


if __name__ == "__main__":
    verify(Path(sys.argv[1]))
