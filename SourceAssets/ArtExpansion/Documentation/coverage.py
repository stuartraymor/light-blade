"""Generate per-portrait review notes after building Monsters.csv."""
import csv
from pathlib import Path
from urllib.parse import quote
d=Path(__file__).resolve().parent
rows=list(csv.DictReader((d/'Monsters.csv').open(encoding='utf-8-sig')))
items=[i for i in rows if i['Version']=='Current']
assert len(items)==53
notes="""Crown Spider|Check the symmetry of the eye row and add wear along the shell tips.
Giant Centipede|Compare segment length and the silhouette of the venom hooks. Check leg phase on sloping ground.
Orb Spider|Check the hanging abdomen at rest and in recoil. Add a web-supported pose.
Stalking Spider|Inspect foreleg articulation in low stance and vary the bristles around the mouth.
Fungal Prowler|Separate the shelf edges visually against wet bark and inspect the forward feelers.
Mossbound Elk Horror|Review moss density along the antlers, skull length and hoof shape.
Vesper Flight|Check wing membrane stretching through extension and the flight pose.
Bramble Hound|Check the transition from short facial hair to mane and the brow outline.
Forest Sorcerer|Review forehead proportions, staff grip, robe clearance and opacity of the luminous hand.
Golden Rootcoil|Check the angle of the jaw and the width of the chest shields in the sunlit pose.
Mire Widow|Refine the moss breakup across the abdomen and the apparent length of the feeding limbs.
Moss Spiderling|Compare leg-to-body ratio and preserve fine hairs at small screen sizes.
Pearlback Larva|Inspect the transition from the egg nodules to shell and the contact of the rear legs.
Antlered Forest Horror|Check secondary arms against ribs and the scale of the antler rack.
Spineback Corpse Crawler|Review shoulder clearance beneath spine plates during supported crawling.
Ashen Ridgeback|Compare flank mass and raised spine silhouette under grazing light.
Lantern Imp|Review elongated ear roots, bite closure, shoulder shapes and hand proportions.
Lantern Spider|Check warm eye response from a moving light and separate the legs in silhouette.
Lantern Warden|Check polearm grip and lantern swing envelope. The light is a material effect.
Marching Axeman|Check shoulder plate overlap and two-handed grip during the swing.
Moorland Bull|Compare the shoulder hump and broad nose from the front, plus hoof contact in stride.
Mottled Lantern Python|Inspect body contact through Ripple. Further soften pattern transitions at the belly.
Ruin Skulker|Inspect knuckle contact, tail joins and jaw profile in crouch.
Corrupted Knight|Inspect the helm slit, armor clearance and wrist angle during attack.
Veiled Ruin Wraith|Break up the lower veil edge and test cloth overlap during turns.
Winged Gargoyle|Check the weight on the wrists while crouching and the folded wing span.
Wolf Demon|Review gum and fang overlap, fur silhouette, pelt overdraw and the extended hand during Rake.
Antlered Lord|Check the transition from the skull to the black mane and the rib spacing.
Moonlit Spider|Inspect cold rim light on the spines and abdomen during recoil.
Skull Hound|Compare the cheek plates, rib attachment and the nasal cavity against the moonlit profile.
Coal Whelp|Check the size of the eye glints and the reach of the forward bite.
Ossuary Hound|Inspect the attachment of exposed bone to the shoulder and the weight on the back feet.
Thornback Cat|Compare muzzle length, the arch of the back and the tail curl before the pounce.
Horned Rootcoil|Check the crown silhouette, throat transition and individual scales in profile.
Obsidian Rootcoil|Check ridge-tip overlap and readability of dark scales in shadow.
Bronze Tree Constrictor|Verify support clearance while coiling. The trunk travels with the root.
Emerald Viper|Tune bright flank patches and inspect fang clearance and the forked tongue.
Demon|Check membrane tension and the readability of the luminous chest fissures.
Dragon|Review the second pair of arms against the coils, mouth interior and talon reach.
Horned Demon|Check the weight transfer to the forward leg and the tail clearance behind it.
Chained Pale Ghoul|Check the supporting palms and chain intersections. Inspect the revised gum line.
Graveyard Revenant|Match the burial height to the grave prop and inspect asymmetry in the cheeks.
Hooded Scythe Revenant|Check scythe clearance through the hood and shoulders. Inspect recessed eye sockets.
Antlered Horror|Compare the skull-to-rack ratio and the silhouette of the extended claws.
Skull Crawler|Check the low stance against the ground and the irregularity of the dorsal spikes.
Spiked Spider|Check spacing and wear of the dorsal spikes and jaw penetration in recoil.
Briar Boar|Inspect the tusk roots against the snout and the bristles over the shoulder plates.
Horned Toad|Compare eye placement, throat folds and the width of the jaw during the hop.
Ironhide Monitor|Inspect belly clearance, tail base flexion and overlap between the back plates.
Ram Chimera|Check horn clearance at the ears, forearm hair and the snake head at the belt.
Root Spriggan|Inspect the foot roots on uneven terrain and secondary twig silhouettes.
Spore Crawler|Check tentacle intersections and the armature response across the shell.
Timber Golem|Check club clearance against the knee, shoulder bark overlap and moss coverage."""
guide=dict(line.split('|') for line in notes.splitlines())
assert set(guide)==set(x['Subject'] for x in items)
lines=['# Creature coverage and remaining review','',
'All 53 individual portraits now have a dedicated skeletal mesh. This is a count of visual targets, including variants of the same species. The six solo original paintings are source references for existing entries. The [comparison viewer](MonsterReview.html) shows full bodies and face details. [Monsters.csv](Monsters.csv) records every build and the actual Unreal object paths.',
'','Use the newest mesh for foreground review. The earlier builds expose several issues that guided revisions, including washed-out eyes, similar skulls and uneven ground contact. The final column lists visual checks for art review. These models still need gameplay integration, performance profiling and animation cleanup.','',
'| Portrait | Editable GLB | Unreal capture | Review priorities |','|---|---|---|---|']
for x in items:
 n=x['Subject']
 lines.append(f"| [{n}](MonsterReview.html#{quote(n)}) | [{Path(x['GLB']).stem}]({quote(x['GLB'])}) | [Body]({x['Full capture']}) · [Face]({x['Face capture']}) | {guide[n]} |")
(d/'MonsterCoverage.md').write_text('\n'.join(lines)+'\n',encoding='utf8')
