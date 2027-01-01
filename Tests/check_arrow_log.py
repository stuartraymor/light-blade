"""Check an existing Unreal log. Exit 0 for timely stops, 1 for late or unresolved stops, 2 for insufficient evidence."""
import argparse
import re
from pathlib import Path

EVENT = re.compile(
    r"\[\s*(\d{1,3})\].*?(?:Arrow device ([0-3]) (pressed|released)|HeroMove (start|stop))\b"
)
NAMES = ("Up", "Down", "Left", "Right")


def check(lines):
    held = set()
    solo = pending = prior_stop = None
    moving = False
    matched = late = unresolved = inconclusive = skipped = events = 0
    for line in lines:
        event = EVENT.search(line)
        if not event:
            continue
        frame, key, edge, motion = event.groups()
        frame = int(frame)
        blocked = motion == "stop" and re.search(r"\b(?:requested|approach|state)=(?!0(?:\.0+)?(?:\s|$))", line)
        if pending and (edge == "pressed" or motion):
            name, release = pending
            if motion != "stop":
                print(f"{name} frame {release}: another movement before stop")
                inconclusive += 1
            elif blocked:
                print(f"{name} frame {release}: stop during collision or action")
                inconclusive += 1
            else:
                delay = (frame - release) % 1000
                print(f"{name} frame {release}: stop {frame}, delta {delay} frames (mod 1000)")
                if delay > 1:
                    late += 1
                else:
                    matched += 1
            pending = None
        if motion:
            prior_stop = frame if motion == "stop" and moving and not blocked else None
            moving = motion == "start"
            continue
        events += 1
        if edge == "pressed":
            if key not in held:
                prior_stop = None
                solo = None if held else not moving
                held.add(key)
        elif key not in held:
            inconclusive += 1
        else:
            held.remove(key)
            if held or solo is None:
                # Neither release in a chord is a clean single-key trial.
                skipped += 1
            elif solo and prior_stop == frame:
                # Controller and simulation can log in either order within a frame.
                print(f"{NAMES[int(key)]} frame {frame}: stop {frame}, delta 0 frames")
                matched += 1
            elif not solo or not moving:
                inconclusive += 1
            else:
                pending = NAMES[int(key)], frame
    if pending:
        print(f"{pending[0]} frame {pending[1]}: no subsequent stop recorded")
        unresolved += 1
    if held:
        print("No release recorded for", ", ".join(NAMES[int(k)] for k in sorted(held)))
        inconclusive += len(held)
    if not events:
        print("Inconclusive: no Arrow device events. HeroMove alone cannot verify a physical release.")
    print(f"Device events {events}, matched {matched}, late {late}, unresolved {unresolved}, inconclusive {inconclusive}, skipped {skipped}")
    return 1 if unresolved or late else 2 if not matched or inconclusive else 0


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    with parser.parse_args().log.open(encoding="utf-8", errors="replace") as stream:
        raise SystemExit(check(stream))
