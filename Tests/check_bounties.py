"""Check a single real victory and the village watch ledger in field-bounty.txt."""
from pathlib import Path
import re
import sys


def verify(path: Path):
    text = path.read_text(encoding="utf-8", errors="replace")
    assert "LogExit: Exiting" in text and "-FreshFrontierTest" in text and "-PatrolTest" in text
    assert not re.search(r"FAIL:|Error:|Ensure condition failed|fight (LOST|TIMED OUT)", text)
    assert "verified night lighting" in text and "panel 5 magic" in text
    assert text.count("fight WON") == 1, "The watch requires a completed encounter"
    if "PerfHuntMap" in text:
        assert "engaged Rootwalker" in text, "The VI encounter changed"
        assert "HunterLOD World/Distance/SK_RootSprigganColonyVI, 3 LODs" in text
        assert "RootVI: Rootwalker, 4 clips, 3 LODs" in text
        assert "RootVI: incomplete" not in text
        assert re.search(r"Hunter eyes: SK_RootSprigganColonyVI on head\b", text, re.I)
    # The monster gives 8 gold plus 1 to 3 materials. Keep that separate
    # from Edric's 8 gold for turning in the notice with G.
    rows = [tuple(map(int, row)) for row in re.findall(
        r"saved bounty stop=(-?\d+) start=(\d+) kills=(\d+) paid=(\d+) gold=(\d+)", text)]
    assert len(rows) == 6, rows
    spoils = rows[1][-1]
    assert 9 <= spoils <= 11, rows
    paid = spoils + 8
    balance = paid
    if "PerfDiscount" in text:
        sales = re.findall(r"Provision sale seller=Mina item=Healing cost=(\d+) count=(\d+) gold=(\d+)", text)
        assert len(sales) == 2, sales
        balance -= 4
        assert sales == [("4", sales[0][1], str(balance)), ("5", str(int(sales[0][1])+1), str(balance-5))], sales
        print("Mina charged 4 gold after the hunt and 5 gold after rest. Both draughts were delivered.")
    assert rows == [
        (0, 0, 0, 0, 0), (0, 0, 1, 0, spoils), (-1, 0, 1, 1, paid),
        (6, 1, 1, 1, balance), (6, 1, 1, 0, balance), (6, 1, 1, 0, balance),
    ], rows
    transactions = re.findall(r"Bounty (accepted|claimed) contact=(\w+) goal=(\d+) kills=(\d+) paid=(\d+) gold=(\d+)", text)
    assert transactions == [
        ("accepted", "Edric", "1", "0", "0", "0"),
        ("claimed", "Edric", "1", "1", "8", str(paid)),
        ("accepted", "Cobb", "2", "1", "0", str(balance)),
    ], transactions
    assert len(re.findall(r"Village conversation Edric /", text)) == 5, "Missed a repeated or conflicting request"
    print(f"One victory gave {spoils} gold. Edric paid 8 once. Cobb's new hunt survived nightfall and a visit to Edric.")


if __name__ == "__main__":
    verify(Path(sys.argv[1]))
