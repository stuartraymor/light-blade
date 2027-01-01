"""Build a DBScript route from the expected dispatches, or verify the resulting UE log."""
from pathlib import Path
import re
import sys


# Independent of the gameplay table. A change to a recipient or reward must
# intentionally update both the content and this playthrough.
ORDERS = (
    (1, 0, "Mina", 9), (2, 17, "Remy", 14), (3, 0, "Orren", 18),
    (6, 3, "Maret", 16), (7, 8, "Petra", 18), (8, 19, "Una", 18),
    (9, 17, "Bryn", 15), (10, 6, "Nessa", 17), (17, 0, "Elsbeth", 12),
    (22, 6, "Nessa", 14),
)


def route():
    # Allow the level to stream, then use the same key handler as the player
    # twice at both ends. Only move the hero between interactions.
    print("6 travel 0\n0.35 key T\n0.15 release T")
    talk = "0.28 key G\n0.14 release G"
    print("0.6 speaker Orren", talk, "0.4 shot PerfLedger", sep="\n")
    for origin, destination, _, _ in ORDERS:
        print(f"0.35 travel {origin}\n0.7 caravan hail")
        print(talk, talk, sep="\n")
        print(f"0.35 travel {destination}\n0.7 recipient")
        print(talk, talk, sep="\n")
        if origin == 3:
            # The ledger is Orren's own delivery. First G hands it over,
            # the second collects the bonus. A third must not pay again.
            print("0.3 key F1\n0.12 release F1\n0.4 shot PerfGuild\n0.1 checktrade",
                  "0.3 key F1\n0.12 release F1", talk, "0.2 checktrade", sep="\n")
    # Return to the last merchant before the watch changes.
    print(f"0.4 travel {ORDERS[-1][0]}\n0.7 caravan hail")
    print(talk)
    print("0.3 caravan\n0.1 checktrade\n0.4 travel 0\n0.6 speaker Orren", talk, "0.2 checktrade", sep="\n")
    print("0.45 key B\n0.14 release B\n1.4 nightcheck\n0.3 speaker Orren", talk,
          "0.4 shot PerfNewWatch\n0.2 checktrade\n0.4 quit", sep="\n")


def verify(log: Path):
    text = log.read_text(encoding="utf-8", errors="replace")
    assert "LogExit: Exiting" in text and "-PatrolTest" in text
    assert not re.search(r"Error:|FAIL:|Ensure condition failed", text)
    events = re.findall(r"Parcel (accepted [^\r\n]*|delivered [^\r\n]*)", text)
    expected = []
    total = 0
    guild = "PerfLedger" in text
    for origin, destination, name, gold in ORDERS:
        total += gold
        expected.extend([f"accepted {origin} to {destination} for {name}",
                         f"delivered {origin} to {name} paid {gold} total {total}"])
        if origin == 3 and guild:
            total += 12
            assert re.findall(r"Guild bonus receipts=\d+ paid=\d+ total=\d+", text) == [
                f"Guild bonus receipts=3 paid=12 total={total}"]
            assert text.count(f"verified trade save gold={total} parcel=-1") == 2
    assert events == expected, events
    assert f"route {ORDERS[-1][0]} carrying -1 gold {total}" in text
    if "> 0.1 checktrade" in text:
        assert f"verified trade save gold={total} parcel=-1" in text
    if guild:
        assert "verified night lighting" in text
        assert text.count(f"verified trade save gold={total} parcel=-1") == 3
        print("Orren paid the 12 gold guild bonus once. The saved balance survived rest.")
    gifts = re.findall(r"Village gift (\w+) total", text)
    assert len(gifts) == len(set(gifts)), ("duplicate meal", gifts)
    print(f"All {len(ORDERS)} deliveries paid once. Balance {total} gold. No duplicate gifts.")


if __name__ == "__main__":
    if sys.argv[1] == "--route":
        route()
    else:
        verify(Path(sys.argv[1]))
