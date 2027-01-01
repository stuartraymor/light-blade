"""Verify the default element, four live switches and ten attack captures."""
from pathlib import Path
import re


ELEMENTS = ("Arcane", "Lightning", "Fire", "Water", "Ice")
MOVES = (("One", "Light1", "Slash"), ("Six", "LightLance", "Lance"))


def check(log):
    assert "LogExit: Exiting" in log and 'r.ScreenPercentage = "100"' in log
    assert "Frontier arrived Golden Vale" in log and re.search(r"DBScript:\s+[.\d]+ finished", log)
    assert not re.search(r"FAIL:|Error:|Ensure condition failed|Failed to compile Material", log)
    # Arcane is the fresh profile default. A held Nine must advance only once.
    sections = re.split(r"DBScript:\s+[.\d]+ > [\d.]+ key Nine\b", log)
    assert len(sections) == len(ELEMENTS), len(sections)
    for index, (element, section) in enumerate(zip(ELEMENTS, sections)):
        switches = re.findall(r"Element selected:\s*(\w+)", section)
        assert switches == ([element] if index else []), (element, switches)
        if index:
            assert section.index("Element selected:") < section.index("key One"), element
            assert section.count("release Nine") == 1, element
        if index == 0:
            # Warm up the trail mesh before the matched sequence.
            section = section.split("> 1.3 set 100 100", 1)[1]
        actions = re.findall(r"DBScript:\s+[.\d]+ Attacking/(\w+)", section)
        assert actions == ["Light1", "LightLance"], (element, actions)
        for key, move, suffix in MOVES:
            name = element + suffix
            _, pressed, section = section.partition(f"key {key}")
            assert pressed, (element, key)
            cast, captured, section = section.partition(f'Screenshot "{name}" taken with size: 1280 x 720')
            assert captured and f"release {key}" in cast, name
            _, started, active = cast.partition(f"Attacking/{move}")
            assert started and "Ready/-" not in active and f"shot {name}" in active, name
            if key == "Six":
                assert re.search(r"\bfo 50\b", active), (name, "expected 50 Focus after lance")


if __name__ == "__main__":
    saved = Path(__file__).resolve().parents[1] / "Saved"
    check((saved / "elements.log").read_text(encoding="utf8", errors="replace"))
    for element in ELEMENTS:
        for _, _, suffix in MOVES:
            image = saved / "Test" / f"{element}{suffix}.png"
            assert image.stat().st_size > 10240, image
    print("Verified five elements, four switches and ten native 720p attack captures.")
