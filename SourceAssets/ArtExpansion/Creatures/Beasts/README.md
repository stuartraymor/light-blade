# Beast roster

These are original skinned mesh interpretations of the individual PNGs under Reference Art/Monsters/Individual Portraits. Each file uses SK_ followed by the portrait name without spaces, followed by Beast.glb. The source art guides the form and palette. No portrait is projected onto a model.

| Portrait under Individual Portraits | Triangles | Joints | Featured action |
|---|---:|---:|---|
| Lantern Road/Moorland Bull.png | 207596 | 30 | Gore |
| Pack/ThornbackCat.png | 142292 | 30 | Pounce |
| Woodland/Briar Boar.png | 206700 | 30 | TuskSweep |
| Woodland/Horned Toad.png | 184660 | 23 | Hop |
| Woodland/Ironhide Monitor.png | 201580 | 33 | Thrash |
| Encounters/Bramble Hound.png | 203660 | 30 | Savage |
| Lantern Road/Ashen Ridgeback.png | 164484 | 30 | Howl |
| Legends/Wolf Demon.png | 591546 | 34 | A_Diremaw_Rake |
| Moonlit/SkullHound.png | 90804 | 30 | Snap |
| Pack/CoalWhelp.png | 164900 | 30 | Bark |
| Pack/OssuaryHound.png | 104132 | 30 | Crush |
| Whisperfang/Skull Crawler.png | 91796 | 30 | Rend |

## Build and inspect

Use Python with NumPy and Pillow. From this directory run `python build.py BriarBoar` or substitute another quadruped name. The original loft system from the project's Diremaw generator supplies cross sections. Body proportions, paws, skulls, teeth, armor and tissue layers are parameterized in body.py and heads.py. Surfacing adds directional ribbons or dermal scales and an iris per species. The hounds share a body plan and animation logic. Each quadruped includes Idle, Prowl, Run, the listed action, Recoil and Fall. They face +Z with +Y up in meters and use in-place movement.

Use `python wolf.py` for Wolf Demon. This biped builds on ../Wild/SK_FenHowler.glb and ../Groom/groom.py with a leaner dark mane, shortened temple spurs, altered forearms, face scars, shoulder and arm spines and pale iris discs. The original 34-joint skeleton retains the nine A_Diremaw_ clips Defiance, Survey, Walk, Run, Bite, Lunge, Rake, Stagger and Fall.

Run `python verify.py` to check buffer and triangle bounds, skin palettes, normalized weights and normals, animation timestamps, rotation normalization and adjacent rotation steps. These are structural checks. In-engine assessment should cover foot contact, ground penetration on death, fur/skin intersections at joints and eye brightness. The motion system approximates sagittal leg IK. Attack translation, hit frames, collision bodies, lower LODs and gameplay integration need separate tuning. Hero source triangle counts include the groom.

Preserve linear COLOR_0 on import. Multiply the base texture by the vertex RGB for hide, hair, bone and wet materials. Use double-sided hair. Eyes sample embedded iris color and emission at TEXCOORD_0. Avoid replacing them with flat white emission. The procedural materials use embedded PNGs. No external model, texture or animation download was used.

