"""Verify stock and restoration after viewport key presses and F3 clicks."""
from pathlib import Path
import re

RESULT = re.compile(
    r"supply wasd (\d) ticks (-?\d+) moving (\d) hp ([\d.]+)/([\d.]+) "
    r"focus ([\d.]+) stamina ([\d.]+) items (\d+) (\d+) (\d+) (\d+) ward (\d+)"
)


def cases():
    for layout, keys in enumerate(("QWER", "QZXR")):
        for mode, presses in (("normal", "QWEXZR"), ("full", keys[:3]),
                              ("empty", keys), ("cap", keys[:3]), ("active", "R")):
            for key in presses:
                yield layout, mode, key
    yield 1, "full", "E"
    yield 1, "normal", "EX"


def inventory_cases():
    # Use the same expected effects as the equivalent quick slots.
    for key in "QWER":
        yield 0, "normal", key
    yield 1, "full", "E"
    yield 1, "empty", "E"


def check(log):
    assert "LogExit: Exiting" in log and re.search(r"DBScript:\s+[.\d]+ finished", log)
    assert not re.search(r"Error:|FAIL:|Ensure condition failed", log)
    results = RESULT.findall(log)
    expected = list(cases()) + list(inventory_cases())
    assert len(results) == len(expected), len(results)
    presses = re.findall(r"DBScript:\s+[.\d]+ > 0 key (\w+)", log)
    assert presses == list("".join(keys for _, _, keys in cases())), presses
    _, inventory, closed = log.split("> 0.15 key F3")
    assert re.findall(r"panel (-?\d+) magic", inventory) == ["1", "1", "1"]
    assert "panel -1 magic" in closed
    assert len(RESULT.findall(inventory)) == 6
    assert re.findall(r"> 0 click 1628 (\d+)", inventory) == "201 284 367 450 367 367".split()
    for case, row in zip(expected, results):
        layout, mode, keys = case
        wasd, ticks, moving = map(int, row[:3])
        hp, maximum, focus, stamina = map(float, row[3:7])
        stock, ward = list(map(int, row[7:11])), int(row[11])
        assert wasd == layout and ticks > 0, (case, row)
        assert moving == (layout and keys == "W"), (case, row)
        items = [0 if mode == "empty" else 2] * 4
        health, mana, energy = {"full": (maximum, 100, 100), "cap": (115, 80, 65)}.get(mode, (30, 30, 10))
        # E remains usable with WASD. Pressing E and X together uses one tonic.
        bindings = {"Q": 0, "E": 2, "R": 3, **({"Z": 1, "X": 2} if layout else {"W": 1})}
        slot = bindings.get(keys[0])
        if mode in ("normal", "cap") and slot is not None:
            items[slot] -= 1
            if slot == 0:
                health = min(maximum, health + .35 * maximum)
            elif slot == 1:
                mana = min(100, mana + 50)
            elif slot == 2:
                energy += 60
        assert stock == items, (case, row, items)
        # Ready heroes recover 30 stamina/s at 60 Hz. Use simulation ticks, not wall time.
        assert abs(hp - health) < .02 and focus == mana, (case, row)
        assert stamina == min(100, energy + ticks * .5), (case, row)
        if mode == "active":
            assert ward == max(0, 300 - ticks), (case, row)
        elif slot == 3 and mode == "normal":
            assert 720 - ticks <= ward <= 720, (case, row)
        else:
            assert ward == 0, (case, row)
    return len(results)


if __name__ == "__main__":
    path = Path(__file__).resolve().parents[1] / "Saved" / "supplies.log"
    log = path.read_text(encoding="utf8", errors="replace")
    count = check(log)
    for name in ("StaminaUsed", "StaminaFull", "InventoryStamina"):
        assert f'Tracing Screenshot "{name}" taken with size: 1280 x 720' in log, name
        assert (path.parent / "Test" / (name + ".png")).stat().st_size > 10240, name
    print(f"Verified {count} supply cases including six F3 clicks across arrow and WASD layouts.")
