"""Check that each portrait came from the intended live encounter."""
from pathlib import Path
import re

saved = Path(__file__).resolve().parents[1] / "Saved"
log = (saved / "haunts.log").read_text(encoding="utf8", errors="replace")
assert "Frontier ready: 28 stops" in log and "LogExit: Exiting" in log
assert not re.search("Error:|FAIL:|Ensure condition failed|Failed to compile Material", log)
captures = dict(WendigoJaw="Sorcerer Ruin", SpinebackJaw="Bonewood", Wendigo="Sorcerer Ruin", Spineback="Bonewood", Reaper="Reaper",
                Wraith="Veiled Ruins", Graveyard="Bonewood", NightReaper="Reaper",
                Ghoul="Veiled Ruins", ReaperCombat="Reaper")
species = dict(WendigoJaw="Antlered Wendigo", SpinebackJaw="Spineback Corpse Crawler", Wendigo="Antlered Wendigo", Spineback="Spineback Corpse Crawler",
               Wraith="Veiled Ruin Wraith", Graveyard="Graveyard Revenant",
               Ghoul="Chained Pale Ghoul")
for name, place in captures.items():
    before, found, _ = log.partition(f'Tracing Screenshot "{name}" taken with size: 1600 x 900')
    arrival = before.rsplit("Frontier arrived ", 1)[-1]
    assert found and arrival.startswith(place), name
    assert "approached " + species.get(name, "Scythe Revenant") in arrival, name
    assert (saved / "Test" / (name + ".png")).stat().st_size > 10240, name
assert "engaged Scythe Revenant" in log and "fight WON" in log
print("Verified six monster designs, ten captures, and the Scythe Revenant duel.")
