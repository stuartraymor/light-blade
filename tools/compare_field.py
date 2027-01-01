"""Build Saved/FieldRuns/index.html from two Measure-Field.ps1 captures.

Run with the engine's Python or Python 3.10+. No external dependencies.
Example: python tools/compare_field.py --after AfterPerf2
"""
import argparse
from html import escape
import os
from pathlib import Path
import re
from urllib.parse import quote


ROOT = Path(__file__).resolve().parents[1]
RUNS = ROOT / "Saved/FieldRuns"
ART = ROOT / "Reference Art"
STAGES = ("Golden Vale pan", "Golden Vale sprint", "Greenvale entry",
          "Hollowpine at night", "Hollowpine combat")
SCENES = (
    ("Vale", "Golden Vale", "Interface/Kaelen Controls.png",
     "Compare the horizon, grass, hero scale and HUD before the camera pan."),
    ("Road", "Hollowpine Road", "Environments/Hostile Lantern Road.jpg",
     "Compare canopy depth, the hanging plants and the amber pools along the trail."),
    ("Inside", "Greenvale interior", "Characters/Potion Merchant.jpeg",
     "The shop reference guides timber, shelves and hanging herbs. No matching interior was supplied."),
    ("Windup", "Hollowpine combat", "Monsters/Whisperfang Horde.jpg",
     "Compare the antlered silhouette and nearby enemies. Combat poses can differ between runs."),
)


def read_run(label):
    folder = RUNS / label
    log = (folder / "field.log").read_text(encoding="utf-8", errors="replace")
    if "LogExit: Exiting" not in log or re.search(r"FAIL:|Error:|Ensure condition failed", log):
        raise ValueError(f"{label} did not exit cleanly")
    commands = re.findall(r"DBScript:\s+[\d.]+ > [\d.]+ (fps .+|shot .+)", log)
    expected = [line.split(" ", 1)[1].replace("shot Perf", f"shot {label}Perf")
                for line in (ROOT / "Tests/field-perf.txt").read_text().splitlines()
                if " fps " in line or " shot " in line]
    if commands != expected or not all(token in log for token in (
            "-ResX=1280", "-ResY=720", "r.ScreenPercentage 100")):
        raise ValueError(f"{label} differs from the native field route")
    averages = re.findall(
        r"DBScript:\s+[\d.]+ average ([\d.]+) frames a second, .*?p95 ([\d.]+) ms, .*?\((\d+) frames\)", log)
    costs = re.findall(
        r"DBScript:\s+[\d.]+ stage averages ms game ([\d.]+) .*? GPU ([\d.]+) \((\d+) GPU samples\)", log)
    hitches = re.findall(r"DBScript:\s+[\d.]+ pacing (\d+) frames over 40ms, (\d+) over 50ms, .*? of (\d+) frames", log)
    if not len(averages) == len(costs) == len(hitches) == len(STAGES):
        raise ValueError(f"{label} has incomplete timing samples")
    for key, *_ in SCENES:
        if not (folder / f"{key}.png").is_file():
            raise ValueError(f"{label} is missing {key}.png")
    stages = []
    for (fps, p95, frames), (game, gpu, samples), (late, slow, measured) in zip(averages, costs, hitches):
        if frames != measured or not 0 <= int(slow) <= int(late) <= int(frames) or not int(frames):
            raise ValueError(f"{label} has inconsistent pacing counts")
        on_time = 1.0 - int(late) / int(frames)
        stages.append((fps, p95, game, gpu if int(samples) else "—", f"{on_time:.0%}", slow, frames))
    return stages


def url(path):
    if not path.is_file():
        raise FileNotFoundError(path)
    return escape(quote(Path(os.path.relpath(path, RUNS)).as_posix()))


def timing_table(runs):
    rows = []
    for i, stage in enumerate(STAGES):
        cells = f'<th scope="rowgroup" rowspan="{len(runs)}">{stage}</th>'
        group = []
        for role, label, data in runs:
            values = "".join(f"<td>{value}</td>" for value in data[i])
            group.append(f'<tr>{cells}<td><a href="{url(RUNS / label / "field.log")}">{role}</a></td>{values}</tr>')
            cells = ""
        rows.append("<tbody>" + "".join(group) + "</tbody>")
    return "".join(rows)


def gallery(runs):
    for key, title, source, note in SCENES:
        if key == "Windup" and len(runs) == 2:
            grounded = ["trail height " in (RUNS / name / "field.log").read_text(encoding="utf-8", errors="replace")
                        for _, name, _ in runs]
            if grounded[0] != grounded[1]:
                note += (" Horizontal position and lens match. One run uses the corrected terrain height. "
                         "The earlier script placed Kaelen at a fixed elevation.")
        entries = [("Reference", ART / source)]
        entries.extend((role, RUNS / label / f"{key}.png") for role, label, _ in runs)
        pictures = []
        for role, path in entries:
            src = url(path)
            text = escape(f"{title} · {role}")
            pictures.append(f"""<figure><figcaption>{role} <span>↗</span></figcaption>
<a href="{src}" target="_blank" rel="noopener" aria-label="Open {text} at full size">
<img src="{src}" alt="{text}" loading="lazy"></a></figure>""")
        yield f"""<section id="{key}"><h2>{title}</h2><p>{note}</p>
<div class="images">{''.join(pictures)}</div></section>"""


def image_row(items):
    yield '<div class="images">'
    for caption, path in items:
        src = url(path)
        yield f'''<figure><figcaption>{caption}</figcaption><a href="{src}" target="_blank" rel="noopener">
<img src="{src}" alt="{caption}" loading="lazy"></a></figure>'''
    yield '</div>'


def wildlife_gallery(label, prior=None):
    folder = RUNS / label
    log = (folder / "field.log").read_text(encoding="utf-8", errors="replace")
    if ("LogExit: Exiting" not in log or re.search(r"FAIL:|Error:|Ensure condition failed", log)
            or not all(key in log for key in ("-ResX=1280", "-ResY=720", "r.ScreenPercentage 100"))):
        raise ValueError(f"{label} needs a completed native wildlife route")
    seed, = re.findall(r"Wildlife seed=(-?\d+)", log)
    groups = log.count("Wildlife band=")
    flights = re.findall(r"Wildlife flight band=\d+ .*?source=(\w+)", log)
    if not groups or not flights:
        raise ValueError(f"{label} needs wildlife and at least one alarm")
    summary = ", ".join(f"{flights.count(key)} from {key}" for key in ("player", "cart", "monster"))
    yield f'''<section id="wildlife"><h2>Wildlife and livestock</h2>
<p><a href="{url(folder / 'field.log')}">{label}</a> · Seed {seed} · {groups} wild groups across the world.
Group alarms during the route · {summary}.</p>
<h3>Gameplay camera</h3>'''
    for row in ((("Golden Vale", "Vale"), ("After sprint", "Grass")), (("Moor", "Night"), ("Vale at night", "Lanterns"))):
        yield from image_row((caption, folder / f"{key}.png") for caption, key in row)
    yield '<h3>Animal inspection camera</h3><p>These close views use a separate lens to check fur, anatomy and footing.</p>'
    if prior:
        old = RUNS / prior
        previous = (old / "field.log").read_text(encoding="utf-8", errors="replace")
        def setup(text):
            return re.findall(r"DBScript:\s+[\d.]+ > [\d.]+ (animal [^\r\n]+)", text)
        if ("LogExit: Exiting" not in previous or re.search(r"FAIL:|Error:|Ensure condition failed", previous)
                or re.findall(r"Wildlife seed=(-?\d+)", previous) != [seed]
                or len(setup(log)) != 8 or setup(log) != setup(previous)):
            raise ValueError("Use completed runs with the same seed and animal camera offsets")
        yield '<p>Matching seed and camera offsets. The lens follows live animals, so the background and poses can vary.</p>'
        for key in ("Stag", "Hind"):
            yield from image_row(((f"{key} before · {prior}", old / f"{key}.png"),
                                  (f"{key} after · {label}", folder / f"{key}.png")))
    for row in (("Stag", "Hind", "Hare"), ("Squirrel", "Coyote", "Pack"), ("Ewe", "Ram")):
        yield from image_row((key, folder / f"{key}.png") for key in row)
    yield '</section>'


def antler_gallery(prior, label):
    yield '<section id="antler"><h2>Hollowpine Road · Antlered forest horror</h2>'
    yield '<p>Arrival and windup use the player camera. The other views move the lens up to the live character for inspection. Animation timing can differ.</p>'
    baseline = None
    for run in (prior, label):
        folder = RUNS / run
        text = (folder / "field.log").read_text(encoding="utf-8", errors="replace")
        commands = [step.replace(f"shot {run}Perf", "shot Perf")
                    for step in re.findall(r"DBScript:\s+[\d.]+ > ([^\r\n]+)", text)]
        if baseline is not None and baseline != commands:
            raise ValueError("Antlered horror cameras require the same capture route")
        baseline = commands
        counts = re.findall(r"pack 26 alive (\d+) engaged (\d+)", text)
        frames = re.findall(r"DBScript:\s+[\d.]+ average ([\d.]+) frames a second, .*?p95 ([\d.]+) ms", text)
        if (not commands or len(frames) != 1 or len(counts) != 2 or int(counts[0][1]) < 1
                or re.search(r"FAIL:|Error:|Ensure condition failed", text)
                or not all(tag in text for tag in ("LogExit: Exiting", "verified night lighting",
                    "engaged Antlered Wendigo", "AntlerVI: Hollowpine forest horror, 7 clips",
                    "SK_AntleredForestHorrorHauntVI, 3 LODs"))):
            raise ValueError(f"{run} needs a complete encounter with the VI antlered horror")
        yield (f'<p><a href="{url(folder / "field.log")}">{run}</a> · {frames[0][0]} FPS, '
               f'p95 {frames[0][1]} ms · {counts[0][1]} of {counts[0][0]} engaged at sample start.</p>')
    yield from image_row((("Forest reference", ART / "Monsters/Antlered Forest Horror.jpg"),
                          ("Horde reference", ART / "Monsters/Moonlit Antlered Horde.jpg")))
    for title, key in (("Arrival", "Road"), ("Crown", "Crown"), ("Face", "Face"), ("Windup", "Windup")):
        yield from image_row((f"{title} · {run}", RUNS / run / f"{key}.png") for run in (prior, label))
    yield '</section>'


def survey_gallery(label):
    folder = RUNS / label
    log = (folder / "field.log").read_text(encoding="utf-8", errors="replace")
    animals = re.findall(r"Wren sighting (deer|hare|squirrel|coyote) kinds=", log)
    if ("LogExit: Exiting" not in log or re.search(r"FAIL:|Error:|Ensure condition failed", log)
            or len(set(animals)) != 3 or log.count("Wren survey paid gold=9") != 1
            or log.count("survey save active=0 kinds=0 paid=1 gold=9") != 2):
        raise ValueError(f"{label} needs three distinct sightings and one survey payment")
    yield f'<section id="survey"><h2>Wren&apos;s field notes</h2>'
    yield (f'<p><a href="{url(folder / "field.log")}">{label}</a> recorded {", ".join(animals)} '
           'through the gameplay camera. No sightings counted while the journal was open. '
           'Wren paid nine gold once and the job reopened after rest.</p>')
    for row in ((("Talk to Wren", "Wren"), ("Field notes", "Journal")),
                (("Meadow verge", "Meadow"), ("Looking across the valley", "Deer")),
                (("Return route", "Report"), ("Survey reward", "Paid"))):
        yield from image_row((title, folder / f"{key}.png") for title, key in row)
    yield '</section>'


def guild_gallery(label):
    folder = RUNS / label
    log = (folder / "field.log").read_text(encoding="utf-8", errors="replace")
    receipts = re.findall(r"Parcel delivered (\d+) to \w+ paid (\d+) total \d+", log)
    bonuses = re.findall(r"Guild bonus receipts=(\d+) paid=(\d+) total=(\d+)", log)
    if (len(receipts) != 10 or len({origin for origin, _ in receipts}) != 10
            or bonuses != [("3", "12", "53")] or "verified night lighting" not in log
            or "LogExit: Exiting" not in log or re.search(r"FAIL:|Error:|Ensure condition failed", log)):
        raise ValueError(f"{label} needs ten different hand-ins and a single guild bonus")
    fares = sum(int(fare) for _, fare in receipts)
    if log.count(f"verified trade save gold={fares + 12} parcel=-1") != 3:
        raise ValueError(f"{label} needs the same saved balance after repeat visits and rest")
    yield f'''<section id="guild"><h2>Orren’s guild ledger</h2>
<p>Ten deliveries paid {fares} gold. Orren handed over the extra 12 gold once after three routes.
The <a href="{url(folder / 'field.log')}">saved balance</a> stayed at {fares + 12} after rest.
The test moves between contacts and uses G for each conversation.</p>'''
    yield from image_row((caption, folder / f"{shot}.png") for caption, shot in (
        ("First visit", "Ledger"), ("Guild payment", "Guild"), ("After rest", "NewWatch")))
    yield '</section>'


def escort_gallery(label):
    folder = RUNS / label
    log = (folder / "field.log").read_text(encoding="utf-8", errors="replace")
    if ("LogExit: Exiting" not in log or re.search(r"FAIL:|Error:|Ensure condition failed", log)
            or log.count("Escort completed route=22 cm=1000 gold=0") != 1
            or log.count("Parcel delivered 22 to Nessa paid 19 total 19") != 1
            or "pace route=-1 cm=0 gold=19" not in log):
        raise ValueError(f"{label} needs a complete Vale escort and a single payment")
    yield f'''<section id="escort"><h2>Escorting a merchant</h2>
<p>The test places Kaelen beside the merchant. He waits, then moves with short Up presses.
The <a href="{url(folder / 'field.log')}">walk log</a> records each step. Nessa paid 14 gold for the parcel
and 5 for walking ten metres beside the moving cart.</p>'''
    for row in ((("Accept with G", "Offer"), ("On the road", "Walk"), ("Escort complete", "Escort")),
                (("Deliver in Greenvale", "Due"), ("Collect the fee", "Paid"))):
        yield from image_row((caption, folder / f"{key}.png") for caption, key in row)
    yield '</section>'


def native_approach(name, route):
    """Match every step of a scripted inspection, including the portrait cameras."""
    log = (RUNS / name / "field.log").read_text(encoding="utf-8", errors="replace")
    if (not all(s in log for s in ("LogExit: Exiting", "-ResX=1280", "-ResY=720", "r.ScreenPercentage 100"))
            or re.search(r"FAIL:|Error:|Ensure condition failed", log)):
        raise ValueError(f"{name} needs a completed native game capture")
    expected = (ROOT / "Tests" / f"field-{route}.txt").read_text().splitlines()
    actions = re.findall(r"DBScript:\s+[\d.]+ > (.+?)\r?\n", log)
    observed = [line.replace(f"shot {name}Perf", "shot Perf") for line in actions]
    if route == "crossroads":
        # Earlier runs quit after the last wolf portrait. Keep all camera
        # commands through that portrait identical for the comparison.
        end = expected.index("0.65 shot PerfFangsNight") + 2
        if observed == expected[:end] + ["0.3 quit"]:
            return log
        contacts = re.findall(r"Village conversation (\w+) /", log)
        if contacts != ["Edric", "Cal"]:
            raise ValueError(f"{name} missed the captain or the outrider")
    if observed != expected:
        raise ValueError(f"{name} did not follow the {route} route")
    return log


def recovery_gallery(label):
    log = native_approach(label, "recovery")
    if not all(tag in log for tag in ("-FreshFrontierTest", "-PatrolTest", "verified night lighting",
                                      "verified returning patrol, repeat exit and fresh watch rewards")):
        raise ValueError(f"Missing interrupted encounter checks in {label}")
    yield f'''<section id="recovery"><h2>Returning to a saved fight</h2>
<p>The isolated test read the saved position and retreat state of a displaced patrol.
A repeated exit in the same fight kept its penalty. Rest cleared the penalty and the first interruption
of the new watch kept reward eligibility. <a href="{url(RUNS / label / 'field.log')}">Read the recovery log</a>.</p>'''
    yield from image_row((("Road reference", ART / "Environments/Hostile Lantern Road.jpg"),
                          ("Hollowpine after recovery", RUNS / label / "Recovered.png")))
    yield "</section>"


def spider_gallery(prior, label):
    for name in (prior, label):
        log = native_approach(name, "spider")
        required = ["Hollowpine lead spider, 4 clips", "Webspinner Orb, 4 clips", "verified night lighting"]
        if name == label:
            required.extend(["Spiked shell pigment on 3 LODs", "Orb shell pigment on 3 LODs",
                             "SpiderVI: eight iris caps on Head"])
        if not all(tag in log for tag in required):
            raise ValueError(f"Missing VI spider or finish in {name}")
    yield f'''<section id="spiders"><h2>Hollowpine and Blackthorn spiders</h2>
<p>The first and last views use the gameplay camera. Three close views inspect the moving Spiked Spider
with the same camera commands. The Orb in the meadow has amber eyes.
<a href="{url(RUNS / label / 'field.log')}">Open the test log</a>.</p>'''
    for key, title, art in (
            ("Horde", "Lantern road", "Environments/Hostile Lantern Road.jpg"),
            ("Day", "Face in daylight", "Monsters/Spiders and Centipedes.jpeg"),
            ("Shell", "Carapace", "Monsters/Antlered Forest Horror.jpg"),
            ("Night", "Face at night", "Monsters/Moonlit Antlered Horde.jpg"),
            ("Moor", "Moor at night", "Monsters/Individual Portraits/Crawlers/OrbSpider.png")):
        yield from image_row((("Reference", ART / art),
                              (f"{title} before · {prior}", RUNS / prior / f"{key}.png"),
                              (f"{title} after · {label}", RUNS / label / f"{key}.png")))
    yield "</section>"


def crossroads_gallery(prior, label):
    for name in (prior, label):
        log = native_approach(name, "crossroads")
        if not all(s in log for s in ("talking distance Mina", "talking distance Orren",
                                       "verified night lighting", "WolfVI: enamel across 3 LODs")):
            raise ValueError(f"{name} needs a visit to both traders and the VI wolf")
    yield f'''<section id="crossroads"><h2>The market and the wolf</h2>
<p>Same visits and camera commands in both builds. The camera follows each speaker’s position.
The street and trail shots use the player camera. Portraits inspect the live idle animation up close.
<a href="{url(RUNS / label / 'field.log')}">Open the test log</a>.</p>'''
    for key, title, art in (
            ("Clerk", "Guild clerk", "Characters/Hearthhaven Villagers.jpeg"),
            ("Bakery", "Baker", "Characters/Hearthhaven Villagers.jpeg"),
            ("BakeryNight", "After dusk", "Environments/Hearthhaven at Night.jpeg"),
            ("Trail", "Daylight on the road", "Environments/Sunlit Lanternwood Checkpoint.jpg"),
            ("Horde", "Night patrol", "Environments/Hostile Lantern Road.jpg"),
            ("Wolf", "Daylight portrait", "Monsters/Individual Portraits/Legends/Wolf Demon.png"),
            ("WolfTeeth", "Face in daylight", "Combat/Water Sword against the Wolf Demon.jpg"),
            ("WolfNight", "Night portrait", "Monsters/Individual Portraits/Legends/Wolf Demon.png"),
            ("FangsNight", "Face at night", "Combat/Fire Sword against the Wolf Demon.jpg")):
        yield from image_row((("Reference", ART / art),
                              (f"{title} before · {prior}", RUNS / prior / f"{key}.png"),
                              (f"{title} after · {label}", RUNS / label / f"{key}.png")))
    if f"shot {label}PerfWatchPrompt" in log:
        yield "<h3>Market conversations</h3><p>After the matched visits, G reached Edric from the west and Cal beside the square.</p>"
        yield from image_row((("Captain from the west", RUNS / label / "WatchPrompt.png"),
                              ("Outrider", RUNS / label / "Outrider.png")))
    yield '</section>'


def watch_gallery(prior, label):
    shots = []
    counts = []
    for name in (prior, label):
        folder = RUNS / name
        log = native_approach(name, "lanterns")
        cycle = re.findall(r"PatrolPopulation night=(\d).*?roaming=(\d+) total=(\d+)", log)
        locations = re.findall(r"Frontier arrived Hollowpine Road (X=.+?)\r?\n", log)
        if ([step[0] for step in cycle] != ["0", "1", "0"]
                or len(locations) != 3 or len(set(locations)) != 1):
            raise ValueError(f"Missing matched road visits for {name}")
        counts.append(cycle)
        shots.append(locations[0])
    if shots[0] != shots[1] or counts[0] != counts[1]:
        raise ValueError("Use the same Hollowpine route, population and camera for both captures")
    day, night, dawn = counts[-1]
    yield f'''<section id="watch"><h2>Hollowpine through a full watch</h2>
<p>The same road at three visits. Across the world, {day[1]} roaming monsters by day grew to
{night[1]} at night and returned to {dawn[1]} after rest. Open the
<a href="{url(folder / 'field.log')}">run log</a> for the population counts.</p>'''
    for key, title, art in (("Day", "Daylight", "Sunlit Lanternwood Checkpoint.jpg"),
                            ("Night", "Night", "Hostile Lantern Road.jpg")):
        yield from image_row(((f"{title} reference", ART / "Environments" / art),
                              (f"{title} before · {prior}", RUNS / prior / f"{key}.png"),
                              (f"{title} after · {label}", folder / f"{key}.png")))
    yield from image_row((caption, folder / f"{key}.png") for caption, key in (
        ("Lanterns at night", "Night"), ("0.45 seconds later", "Flicker"), ("After sunrise", "Morning")))
    yield from image_row((caption, folder / f"{key}.png") for caption, key in (
        ("Golden Vale · Traveller", "Mantle"), ("T · Armour", "Armour"), ("T · Traveller restored", "Reequip")))
    yield '</section>'


def bounty_gallery(label, prior=None):
    folder = RUNS / label
    log = (folder / "field.log").read_text(encoding="utf-8", errors="replace")
    if ("LogExit: Exiting" not in log or re.search(r"FAIL:|Error:|Ensure condition failed", log)
            or log.count("fight WON") != 1 or log.count("Bounty claimed") != 1
            or "Bounty claimed contact=Edric goal=1 kills=1 paid=8" not in log
            or log.count("saved bounty stop=6 start=1 kills=1 paid=0") != 2):
        raise ValueError(f"{label} needs one victory, one payment and a second open job after nightfall")
    yield f'''<section id="bounties"><h2>Watch bounties</h2>
<p>Talk to Edric in Hearthhaven with G. F1 shows the target and the reward.
In this <a href="{url(folder / 'field.log')}">playthrough</a>, he paid eight gold for one victory.
The farmer's new contract stayed active overnight.</p>'''
    if prior:
        old = RUNS / prior
        previous = (old / "field.log").read_text(encoding="utf-8", errors="replace")
        def approach(text):
            actions = re.findall(r"DBScript:\s+[\d.]+ > ([\d.]+) (.+?)(?:\r?\n|$)", text)
            path = []
            for delay, action in actions:
                if action.endswith("PerfBattle"):
                    return path + [(delay, "shot Battle")]
                if not action.startswith("shot "):
                    path.append((delay, action))
            return []
        if ("LogExit: Exiting" not in previous or re.search(r"FAIL:|Error:|Ensure condition failed", previous)
                or not approach(previous) or approach(previous) != approach(log)
                or any("r.ScreenPercentage 100" not in text for text in (previous, log))):
            raise ValueError("Use completed native bounty runs with matching approaches")
        yield '<p>Same approach and controls. The script positions Kaelen near Edric and at the hunt. Combat poses may vary.</p>'
        for key, subject, art in (
                ("Captain", "Guard", "Environments/Sunlit Lanternwood Checkpoint.jpg"),
                ("Battle", "Root Spriggan", "Monsters/Individual Portraits/Woodland/Root Spriggan.png")):
            yield from image_row(((f"{subject} reference", ART / art),
                                  (f"{key} before · {prior}", old / f"{key}.png"),
                                  (f"{key} after · {label}", folder / f"{key}.png")))
    if "PerfDiscount" in log:
        costs = re.findall(r"Provision sale seller=Mina item=Healing cost=(\d+)", log)
        if costs != ["4", "5"]:
            raise ValueError(f"{label} is missing the discount or the reset to regular prices")
        yield '<p>Claiming the bounty reduced the price of a healing draught by one gold at Mina’s stall. Rest ended the discount.</p>'
        for state, when in (("Discount", "After Edric paid"), ("Regular", "After rest")):
            yield from image_row(((when, folder / f"{state}.png"), ("Purchase", folder / f"{state}Paid.png")))
    if (folder / "HuntMap.png").is_file():
        yield from image_row([("Map after the hunt", folder / "HuntMap.png")])
    if (folder / "Slam.png").is_file():
        yield from image_row([("Rootwalker encounter", folder / "Slam.png")])
    for row in ((("Watch captain", "Captain"), ("Accept", "Notice"), ("F1 progress", "Journal")),
                (("Hunt", "Battle"), ("Return to Edric", "Claim"), ("Payment", "Reward")),
                (("Cobb in Greenvale", "Farmer"),)):
        yield from image_row((caption, folder / f"{key}.png") for caption, key in row)
    yield '</section>'


def workshop_gallery(label, prior=None):
    folder = RUNS / label
    log = (folder / "field.log").read_text(encoding="utf-8", errors="replace")
    if ("LogExit: Exiting" not in log or re.search(r"FAIL:|Error:|Ensure condition failed", log)
            or log.count("Workshop artisan=") != 5 or "verified trade save gold=10 parcel=-1 materials=1 silk=0" not in log):
        raise ValueError(f"{label} is missing a verified workshop trade")
    yield f'''<section id="workshops"><h2>Village workshops</h2>
<p>Visit a craftsperson and press F3. Each button shows what a single item costs.
The <a href="{url(folder / 'field.log')}">test pouch</a> started empty, then received six hunting materials, three silk and ten gold.
Five items used five materials and all three silk. The ten gold stayed in the pouch.</p>'''
    if prior:
        old = RUNS / prior
        previous = (old / "field.log").read_text(encoding="utf-8", errors="replace")
        def visits(text):
            return re.findall(r"residents \d+, visiting (.+?)\s*\n", text)
        if ("LogExit: Exiting" not in previous or re.search(r"FAIL:|Error:|Ensure condition failed", previous)
                or len(visits(previous)) != 2 or visits(previous) != visits(log)):
            raise ValueError(f"{prior} is missing one or more matching artisan visits")
        yield '<p>Same interaction positions. Eye line, turn and idle timing can vary between runs.</p>'
        for title, key in (("Wren", "Gear"), ("Elsbeth", "Brewed")):
            yield f'<h3>{title}</h3>'
            yield from image_row(((f"Before · {prior}", old / f"{key}.png"), (f"After · {label}", folder / f"{key}.png")))
    for entries in ((("Wren in Greenvale", "Wren"), ("Empty pouch", "NoSilk"), ("Trail supplies", "Gear")),
                    (("Elsbeth in Hearthhaven", "Herbalist"), ("Remedies", "Remedies"), ("After crafting", "Brewed"))):
        yield from image_row((title, folder / f"{key}.png") for title, key in entries)
    yield '</section>'


def moor_gallery(label, prior=None):
    """The diagnostic lens shows the rig. Arrival and combat keep the player camera."""
    folder = RUNS / label
    log = (folder / "field.log").read_text(encoding="utf-8", errors="replace")
    if "LogExit: Exiting" not in log or re.search(r"FAIL:|Error:|Ensure condition failed", log):
        raise ValueError(f"{label} did not exit cleanly")
    if "engaged Ossuary Hound" not in log or "OssuaryVI: Blackthorn hound, 6 clips, 3 LODs" not in log:
        raise ValueError(f"{label} is missing the VI hound")
    ticks = re.findall(r"DBScript:\s+[\d.]+ average ([\d.]+) frames a second, .*?p95 ([\d.]+) ms", log)
    first, battle = ticks
    yield f'''<section id="moor"><h2>Blackthorn Moor · Ossuary Hound</h2>
<p><a href="{url(folder / 'field.log')}">{label}</a> · Arrival {first[0]} FPS, p95 {first[1]} ms · Group combat {battle[0]} FPS, p95 {battle[1]} ms.</p>
<p>The portrait camera moves close to the model for inspection. Arrival and combat use the gameplay camera.</p>'''
    if prior:
        old = RUNS / prior
        previous = (old / "field.log").read_text(encoding="utf-8", errors="replace")
        if ("LogExit: Exiting" not in previous or "engaged Ossuary Hound" not in previous
                or re.search(r"FAIL:|Error:|Ensure condition failed", previous)):
            raise ValueError(f"{prior} is missing a completed encounter")
        def commands(text, run):
            steps = re.findall(r"DBScript:\s+[\d.]+ > ([^\r\n]+)", text)
            return [step.replace(f"shot {run}Perf", "shot Perf") for step in steps]
        if not commands(log, label) or commands(log, label) != commands(previous, prior):
            raise ValueError("Blackthorn comparisons require the same capture route")
        yield f'<p>Same route · <a href="{url(old / "field.log")}">{prior}</a> → {label}. Animation timing can differ.</p>'
        prior_ticks = re.findall(r"DBScript:\s+[\d.]+ average ([\d.]+) frames a second, .*?p95 ([\d.]+) ms", previous)
        if len(prior_ticks) != 2:
            raise ValueError(f"{prior} needs both moor timings")
        yield '<table><thead><tr><th>View</th><th>Before</th><th>After</th></tr></thead><tbody>'
        for scene, before, after in zip(("Arrival", "Fighting"), prior_ticks, ticks):
            cells = "".join(f"<td>{fps} FPS &middot; p95 {p95} ms</td>" for fps, p95 in (before, after))
            yield f'<tr><th scope="row">{scene}</th>{cells}</tr>'
        yield '</tbody></table>'
        for title, key in (("Road and fences", "Moor"), ("Portrait camera", "Hound"),
                           ("Eyes and jaw", "HoundFace"), ("Sword range", "Clash")):
            yield f'<h3>{title}</h3>'
            yield from image_row(((f"Before · {prior}", old / f"{key}.png"), (f"After · {label}", folder / f"{key}.png")))
    for items in (
        (("Night reference", ART / "Monsters/Moonlit Antlered Horde.jpg"), ("Arrival", folder / "Moor.png")),
        (("Hound reference", ART / "Monsters/Individual Portraits/Pack/OssuaryHound.png"),
         ("Portrait camera", folder / "Hound.png"), ("Head detail", folder / "HoundFace.png")),
        (("Approach", folder / "FirstContact.png"), ("Sword range", folder / "Clash.png"), ("Group", folder / "Group.png")),
    ):
        yield from image_row(items)
    yield '</section>'


def patrol_seed(log):
    values = set(re.findall(r"PatrolSeed offset=(\d+) outing=", log))
    if len(values) > 1:
        raise ValueError("Patrol seed changed during the trip")
    return int(next(iter(values), "0"))


def patrol_gallery(label, alternate):
    """Separate random variation from like-for-like art comparisons."""
    runs = []
    for name in (label, alternate):
        path = RUNS / name / "field.log"
        text = path.read_text(encoding="utf-8", errors="replace")
        if ("LogExit: Exiting" not in text or "Parcel delivered" not in text or
                re.search(r"FAIL:|Error:|Ensure condition failed", text)):
            raise ValueError(f"Incomplete village trip in {name}")
        watches = re.findall(r"PatrolPopulation night=(\d) outing=\d+ hero=(\d+) regular=\d+ roaming=(\d+)", text)
        if [d for d, _, _ in watches] != ["0", "1"]:
            raise ValueError(f"Missing patrol cycle in {name}")
        rows = []
        for dark, hero, count in watches:
            scouts = re.findall(rf"PatrolSpawn night={dark} .*?kind=(\d+) level=(\d+) arrival=([\d.]+) .*?road=([\d.]+)", text)
            if not scouts or len(scouts) != int(count):
                raise ValueError(f"Missing patrol clearance records in {name}")
            kinds, levels, arrivals, roads = zip(*scouts)
            ranks = list(map(int, levels))
            rows.append((hero, count, f"{min(ranks)}–{max(ranks)}", len(set(kinds)),
                         f"{min(map(float, arrivals))/100:.1f} m", f"{min(map(float, roads))/100:.1f} m"))
        runs.append((name, patrol_seed(text), rows))
    if runs[0][1] == runs[1][1] or [row[0] for row in runs[0][2]] != [row[0] for row in runs[1][2]]:
        raise ValueError("Use different patrol seeds with the same player level")
    yield '''<section id="patrols"><h2>Roaming monsters across two outings</h2>
<p>The table counts extra roamers worldwide. Each distance measures the nearest spawn to an arrival point or cart road.
The two trips use different encounters, so compare the artwork in the matched views above.</p>
<div class="metrics"><table><thead><tr><th>Watch</th><th>Patrol seed</th><th>Hero level</th>
<th>Roamers</th><th>Levels</th><th>Species</th><th>Arrival clearance</th><th>Road clearance</th></tr></thead>'''
    for i, watch in enumerate(("Day", "Night")):
        yield "<tbody>"
        for name, seed, rows in runs:
            cells = "".join(f"<td>{value}</td>" for value in rows[i])
            yield f'<tr><th scope="row">{watch}</th><td><a href="{url(RUNS / name / "field.log")}">{seed}</a></td>{cells}</tr>'
        yield "</tbody>"
    yield "</table></div>"
    yield from image_row((f"Night road · seed {seed}", RUNS / name / "Road.png") for name, seed, _ in runs)
    yield "</section>"


def traffic_gallery(label, prior=None):
    """Keep the populated trial separate from the fixed-roster benchmark."""
    folder = RUNS / label
    log = (folder / "field.log").read_text(encoding="utf-8", errors="replace")
    if "LogExit: Exiting" not in log or re.search(r"FAIL:|Error:|Ensure condition failed", log):
        raise ValueError(f"{label} did not exit cleanly")
    populations = re.findall(r"PatrolPopulation night=(\d) outing=\d+ hero=(\d+) regular=\d+ roaming=(\d+) total=(\d+)", log)
    if len(populations) != 2 or "Parcel delivered" not in log:
        raise ValueError("Expected a complete field-traffic.txt run")
    counts = " ".join(f"{'Night' if dark == '1' else 'Day'} had {total} enemies worldwide, "
                      f"including {extra} roaming enemies, at player level {level}."
                      for dark, level, extra, total in populations)
    timings = re.findall(r"DBScript:\s+[\d.]+ average ([\d.]+) frames a second, .*?p95 ([\d.]+) ms", log)
    if len(timings) != 2:
        raise ValueError("Missing one or more traffic timings")
    stats = " · ".join(f"{scene} {fps} FPS, 95th percentile {p95} ms"
                       for scene, (fps, p95) in zip(("Daytime cart", "Night road"), timings))
    links = [
        ("Golden Vale", "Environments/Rolling Meadow and Distant Ruins.jpg", "Vale", "Company"),
        ("Lanternwood", "Environments/Sunlit Lanternwood Checkpoint.jpg", "Forest", "Lantern"),
        ("Alder Hollow", "Environments/Lanternwood Palisade at Night.jpg", "Alder", "AlderNight"),
        ("Hollowpine Road", "Environments/Hostile Lantern Road.jpg", "Road"),
        ("Blackthorn Moor", "Environments/Night March across the Meadow.jpg", "Moor"),
    ]
    if (folder / "Recipient.png").is_file():
        links.extend([("Taking a parcel", None, "Parcel", "Map"),
                      ("Finding the miller", None, "Recipient", "Receipt")])
    else:
        links.append(("Courier job", None, "Parcel", "Map", "Receipt"))
    if (folder / "Market.png").is_file():
        links.append(("Buying provisions", None, "EmptyPurse", "Market", "Bought"))
    if (folder / "Shepherd.png").is_file():
        links.append(("Meeting Wren on the mill road", None, "Shepherd", "Greeting"))
    yield f'''<section id="roads"><h2>Village roads</h2>
<p>Separate populated run · <a href="{url(folder / 'field.log')}">{label}</a>. {counts}
The original references guide the mood and composition. The caravan and courier job are new.</p>
<p>{stats}</p>'''
    if prior:
        old = RUNS / prior
        previous = (old / "field.log").read_text(encoding="utf-8", errors="replace")
        if "LogExit: Exiting" not in previous or re.search(r"FAIL:|Error:|Ensure condition failed", previous):
            raise ValueError(f"{prior} did not exit cleanly")
        if patrol_seed(previous) != patrol_seed(log):
            raise ValueError("Use --alternate-traffic for a different patrol seed")
        if re.findall(r"PatrolPopulation night=(\d) outing=\d+ hero=(\d+) regular=\d+ roaming=(\d+) total=(\d+)", previous) != populations:
            raise ValueError("Traffic runs need the same population and hero level")
        yield f'<p>Same scripted viewpoints · <a href="{url(old / "field.log")}">{prior}</a> → {label}. Moving actors can be at different points in their stride.</p>'
        for title, shot in (("Caravan approach", "Company"), ("Greenvale pasture", "Shepherd"),
                            ("Lanternwood escort", "Lantern"), ("Night watch", "Road")):
            yield f'<h3>{title}</h3><div class="images">'
            for role, folder_path in (("Before", old), ("After", folder)):
                path = folder_path / f"{shot}.png"
                if not path.is_file():
                    raise FileNotFoundError(path)
                src = url(path)
                yield f'''<figure><figcaption>{role} · {folder_path.name}</figcaption><a href="{src}" target="_blank" rel="noopener">
<img src="{src}" alt="{title} · {role}" loading="lazy"></a></figure>'''
            yield '</div>'
    for title, reference, *captures in links:
        entries = [("Reference", ART / reference)] if reference else []
        entries.extend((key, folder / f"{key}.png") for key in captures)
        yield f'<h3>{title}</h3><div class="images">'
        for caption, path in entries:
            src = url(path)
            yield f'''<figure><figcaption>{caption}</figcaption><a href="{src}" target="_blank" rel="noopener">
<img src="{src}" alt="{title} · {caption}" loading="lazy"></a></figure>'''
        yield "</div>"
    yield "</section>"


STYLE = """
:root{color-scheme:dark;--ink:#f2ebd9;--gold:#e6bc7d;--line:#3d433f}
*{box-sizing:border-box}
body{margin:0 auto;padding:24px clamp(14px,3vw,56px) 60px;max-width:2310px;
     font:15px/1.45 "Segoe UI",sans-serif;background:#101615;color:var(--ink)}
h1,h2{font:normal 34px/1.2 Georgia,serif;margin:0}h2{font-size:25px}
p{margin:6px 0 14px;color:#c0c7c2}
nav,figcaption{display:flex;align-items:center;gap:18px;flex-wrap:wrap}
nav{padding:14px 0}figcaption{justify-content:space-between;color:var(--gold);font-weight:600}
a{color:var(--gold);text-underline-offset:3px}a:hover,a:focus-visible{color:white}
.metrics{overflow-x:auto}table{border-collapse:collapse;width:100%;font-variant-numeric:tabular-nums}
th,td{text-align:right;white-space:nowrap;padding:5px 12px}
th,td:first-of-type{text-align:left}thead{color:#d3d8d4;background:#26312f}
thead th:nth-child(n+3){text-align:right}tbody{border-top:1px solid var(--line)}
tbody:nth-of-type(odd){background:#171f1e}tbody a{font-size:14px}
section{padding-top:22px;margin-top:12px;border-top:1px solid var(--line)}
.images{display:grid;grid-auto-columns:minmax(0,1fr);grid-auto-flow:column;gap:16px}
figure{margin:0}figure a{display:block;cursor:zoom-in;margin-top:6px}
figure a:hover{outline:1px solid var(--gold)}img{display:block;width:100%;aspect-ratio:16/9;object-fit:contain}
@media(max-width:900px){.images{grid-auto-flow:row}th,td{padding:5px 7px}}
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--before", default="BeforePerf")
    parser.add_argument("--after", default="AfterPerf")
    parser.add_argument("--traffic", help="Optional separate populated traffic run label")
    parser.add_argument("--prior-traffic", help="Compare the cart, pasture and night road with an earlier traffic run")
    parser.add_argument("--alternate-traffic", help="Compare patrol placements on another seed")
    parser.add_argument("--motion", help="Optional Capture-Motion folder for the native frame viewer")
    parser.add_argument("--prior-motion", help="Compare the earlier 30 Hz run frame by frame")
    parser.add_argument("--moor", help="Completed Blackthorn encounter with VI hound")
    parser.add_argument("--antler", nargs=2, metavar=("BEFORE", "AFTER"), help="Two matched Hollowpine antler encounters")
    parser.add_argument("--spiders", nargs=2, metavar=("BEFORE", "AFTER"), help="Matched daylight and nighttime spider inspections")
    parser.add_argument("--watch", nargs=2, metavar=("BEFORE", "AFTER"), help="Matched Hollowpine day and night visits")
    parser.add_argument("--crossroads", nargs=2, metavar=("BEFORE", "AFTER"), help="Matched merchant and wolf portraits")
    parser.add_argument("--prior-moor", help="Earlier encounter using the same route")
    parser.add_argument("--craft", help="Completed Greenvale and Hearthhaven workshop run")
    parser.add_argument("--bounty", help="Completed watch bounty run")
    parser.add_argument("--survey", help="Completed field survey for Wren in Greenvale")
    parser.add_argument("--escort", help="Completed parcel and merchant escort")
    parser.add_argument("--guild", help="Completed delivery circuit with the guild bonus")
    parser.add_argument("--recovery", help="Interrupted patrol and watch transition test")
    parser.add_argument("--prior-bounty", help="Earlier bounty run with matching approach")
    parser.add_argument("--wildlife", help="Completed wildlife route including the animal inspection cameras")
    parser.add_argument("--prior-wildlife", help="Earlier wildlife camera run with the same herd seed")
    parser.add_argument("--prior-craft", help="Earlier workshop run for comparison")
    parser.add_argument("--report", default="index", help="Output file stem in Saved/FieldRuns")
    args = parser.parse_args()
    if not all(re.fullmatch(r"[A-Za-z0-9_-]+", s) for s in
               (args.before, args.after, args.traffic or "none", args.prior_traffic or "none", args.alternate_traffic or "none",
                args.motion or "none", args.prior_motion or "none", args.moor or "none", args.prior_moor or "none",
                args.craft or "none", args.prior_craft or "none", args.wildlife or "none",
                args.prior_wildlife or "none", args.bounty or "none", args.prior_bounty or "none",
                args.survey or "none", args.escort or "none", args.guild or "none", args.recovery or "none",
                args.report, *(args.antler or ()),
                *(args.watch or ()), *(args.crossroads or ()), *(args.spiders or ()))):
        parser.error("Use a run label containing letters, digits, underscores or hyphens.")
    if args.prior_traffic and (not args.traffic or args.prior_traffic.lower() == args.traffic.lower()):
        parser.error("Choose two different traffic runs to compare.")
    if args.alternate_traffic and not args.traffic:
        parser.error("A second patrol seed needs --traffic")
    if args.prior_bounty and (not args.bounty or args.prior_bounty.lower() == args.bounty.lower()):
        parser.error("Choose two different bounty runs to compare.")
    if args.prior_wildlife and (not args.wildlife or args.prior_wildlife.lower() == args.wildlife.lower()):
        parser.error("Choose two different wildlife runs to compare.")
    if args.prior_motion and (not args.motion or args.prior_motion.lower() == args.motion.lower()):
        parser.error("Choose two different motion runs to compare.")
    if args.antler and args.antler[0].lower() == args.antler[1].lower():
        parser.error("Choose different antler encounters.")
    if args.spiders and args.spiders[0].lower() == args.spiders[1].lower():
        parser.error("Choose different spider visits.")
    if args.watch and args.watch[0].lower() == args.watch[1].lower():
        parser.error("Choose different Hollowpine cycles.")
    if args.crossroads and args.crossroads[0].lower() == args.crossroads[1].lower():
        parser.error("Choose different market visits.")
    if args.prior_moor and (not args.moor or args.prior_moor.lower() == args.moor.lower()):
        parser.error("Choose two different Blackthorn runs to compare.")
    if args.prior_craft and (not args.craft or args.prior_craft.lower() == args.craft.lower()):
        parser.error("Choose two different workshop runs to compare.")
    if args.before.lower() == args.after.lower():
        parser.error("Choose two different runs.")
    runs = [("Before", args.before, read_run(args.before))]
    status = f"{args.before} · {args.after} pending"
    if (RUNS / args.after).exists():
        try:
            runs.append(("After", args.after, read_run(args.after)))
            status = f"{args.before} → {args.after}"
        except (ValueError, OSError) as issue:
            status = f"{args.before} only · {args.after} incomplete"
            print(issue)
    nav = "".join(f'<a href="#{key}">{title}</a>' for key, title, *_ in SCENES)
    if args.traffic:
        nav += '<a href="#roads">Village roads</a>'
    if args.alternate_traffic:
        nav += '<a href="#patrols">Patrol variation</a>'
    if args.moor:
        nav += '<a href="#moor">Ossuary Hound</a>'
    if args.spiders:
        nav += '<a href="#spiders">Spiders</a>'
    if args.antler:
        nav += '<a href="#antler">Antlered horror</a>'
    if args.watch:
        nav += '<a href="#watch">Day and night</a>'
    if args.crossroads:
        nav += '<a href="#crossroads">Market and wolf</a>'
    if args.craft:
        nav += '<a href="#workshops">Workshops</a>'
    if args.wildlife:
        nav += '<a href="#wildlife">Wildlife</a>'
    if args.bounty:
        nav += '<a href="#bounties">Bounties</a>'
    if args.survey:
        nav += '<a href="#survey">Field notes</a>'
    if args.escort:
        nav += '<a href="#escort">Escort</a>'
    if args.guild:
        nav += '<a href="#guild">Guild ledger</a>'
    if args.recovery:
        nav += '<a href="#recovery">Encounter recovery</a>'
    if args.motion:
        viewer = RUNS / args.motion / "index.html"
        if not viewer.is_file():
            parser.error(f"Missing motion viewer in {args.motion}")
        link, title = url(viewer), args.motion
        if args.prior_motion:
            for run in (args.prior_motion, args.motion):
                for scene in ("Step", "Road"):
                    for i in range(1,46):
                        if not (RUNS / run / f"{scene}{i:03}.png").is_file():
                            parser.error(f"Incomplete {scene} frames in {run}")
            link += "?before=" + args.prior_motion
            title = f"{args.prior_motion} → {args.motion}"
        nav += f'<a href="{link}">Motion review · {title}</a>'
    contexts = []
    for _, label, _ in runs:
        text = (RUNS / label / "field.log").read_text(encoding="utf-8", errors="replace")
        population = re.findall(r"PatrolPopulation night=(\d).*?total=(\d+)", text)
        pack = re.findall(r"DBScript:.*?pack 26 alive (\d+) engaged (\d+)", text)
        contexts.append((population, pack))
    if any(context[0] != contexts[0][0] for context in contexts[1:]):
        parser.error("Compare runs with matching populations. Use --traffic for a separate populated trial.")
    population = contexts[0][0]
    details = ("Populated run · " + " · ".join(f"{n} enemies {'at night' if dark == '1' else 'by day'}"
               for dark, n in population)) if population else "Fixed encounter roster"
    for (_, label, _), (_, pack) in zip(runs, contexts):
        if pack:
            details += f" · {label} began combat with {pack[0][1]} engaged out of {pack[0][0]} nearby enemies"
    output = RUNS / f"{args.report}.html"
    other = RUNS / ("index.html" if population else "population.html")
    related = ""
    if other.is_file() and other != output:
        title = "Fixed roster benchmark" if population else "Patrols and caravans benchmark"
        related = f'<a href="{url(other)}">{title}</a>'
    output.write_text(f"""<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Light Blade · Field comparison</title><style>{STYLE}</style></head>
<body><header><h1>Light Blade · Field comparison</h1>
<p>Native 1280 × 720 · {status} &nbsp; {related}</p><p>{details}</p></header>
<div class="metrics"><table aria-label="Measured performance by route stage">
<thead><tr><th>Stage</th><th>Run log</th><th>FPS</th><th>p95 ms</th><th>Game ms</th>
<th>GPU ms</th><th>Within 40 ms</th><th>Over 50 ms</th><th>Frames</th></tr></thead>{timing_table(runs)}</table></div>
<p>Higher FPS and lower times are better. The p95 is the frame time that 95% of frames met or beat.
Game and GPU averages overlap. A steady 25 FPS gives each frame 40 ms. The percentage shows how often
the game met that target. Select an image to open the original.</p>
<nav>{nav}</nav>{''.join(gallery(runs))}{''.join(traffic_gallery(args.traffic, args.prior_traffic)) if args.traffic else ''}
{''.join(patrol_gallery(args.traffic, args.alternate_traffic)) if args.alternate_traffic else ''}
{''.join(moor_gallery(args.moor, args.prior_moor)) if args.moor else ''}
{''.join(antler_gallery(*args.antler)) if args.antler else ''}
{''.join(spider_gallery(*args.spiders)) if args.spiders else ''}
{''.join(watch_gallery(*args.watch)) if args.watch else ''}
{''.join(crossroads_gallery(*args.crossroads)) if args.crossroads else ''}
{''.join(workshop_gallery(args.craft, args.prior_craft)) if args.craft else ''}
{''.join(bounty_gallery(args.bounty,args.prior_bounty)) if args.bounty else ''}
{''.join(survey_gallery(args.survey)) if args.survey else ''}
{''.join(escort_gallery(args.escort)) if args.escort else ''}
{''.join(guild_gallery(args.guild)) if args.guild else ''}
{''.join(recovery_gallery(args.recovery)) if args.recovery else ''}
{''.join(wildlife_gallery(args.wildlife, args.prior_wildlife)) if args.wildlife else ''}</body></html>""", encoding="utf-8")
    print(f"{output} ({len(runs)} completed run(s))")


if __name__ == "__main__":
    main()
