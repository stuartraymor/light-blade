# Creature art and animation

Start in [DBMonster.cpp](DBMonster.cpp). `Build` selects a body once, `Step` advances the combat clock, and `Animate` presents the latest pose. The [roster](../Encounters/DBRoster.cpp) assigns the site and rank before the body is built. [CombatCore.cpp](../Core/CombatCore.cpp) owns damage, warning and contact timing.

## Current Handoff-05 gameplay switches

The campaign and both expanded art previews use [field-art.bat](../../../tools/field-art.bat). Keep this list in sync with the tested roster. The original comparison assets are retained.

| Flag | Actor | Where to look |
| --- | --- | --- |
| `-WolfVI` | Wolf Demon | Hollowpine Road, rank 0 |
| `-SpiderVI` | Spiked Spider | Hollowpine Road, rank 0 |
| `-SpiderVI` | Spotted Webspinner using the Orb Spider rig | Blackthorn Moor, rank 0, Hollowpine Road, rank 2, solo hunts and roaming packs |
| `-SkullVI` | Skull Hound | Hollowpine Road, rank 1 |
| `-OssuaryVI` | Ossuary Hound | Blackthorn Moor, rank 0 |
| `-SpineVI` | Spineback Corpse Crawler | Hollowpine Road, rank 1 |
| `-AntlerVI` | Antlered Forest Horror | Hollowpine Road, rank 2 and solo hunt |
| `-AntlerVI` | Rootwalker using the Root Spriggan rig | Daytime hunt at stop 12 and nighttime hunt at stop 15 |
| `-VanguardVI` | Lantern Warden and Marching Axeman | Rank 1 knights at Hollowpine Road and Blackthorn Moor |

These switches select the visual rig. The original species, collision, health, attacks and save indices stay intact. An incomplete rig falls back to the existing body. The [handoff roster](../../../SourceAssets/ArtExpansion/Documentation/CurrentMonsters.csv) covers the full art library, including creatures without a gameplay assignment.

### Rootwalker check

Use the village warrant fight to inspect the branch crown, layered bark and amber irises. Check for `RootVI: Rootwalker, 4 clips, 3 LODs` and a `Hunter eyes` entry for `SK_RootSprigganColonyVI`. The ground line and chest trace match the previous rig. The four authored clips are Watch, Stride, Slam and Recoil. Both attack timings pin the extended hand to key 18 of Slam. The rig has no death clip, so its final pose uses Recoil with a backward topple.

### Blackthorn spider check

The Webspinner on the right of the lead hound should have a high abdomen, articulated fangs and eight amber glints fixed to its head. Look for `SpiderVI: Webspinner Orb, 4 clips` in the field log. The Orb and Spiked spiders share animation timing but use different skeletons, socket positions and clips. Both use the independent meshes made by `tools/build_vanguard_lods.py` when available. The Webspinner keeps its original name and chest target. A missing clip or incompatible skeleton restores the previous rig.

Run `./Tests/Measure-Field.ps1 -Label Silk -RouteName Spider` for the Hollowpine Spiked Spider in daylight and moonlight, then the Orb on Blackthorn Moor. Check the pale eyes, fang roots and upper leg plates of the Spiked Spider. `SpiderVI: Orb shell pigment on 3 LODs` and `SpiderVI: Spiked shell pigment on 3 LODs` confirm that `DressColonyShell` applied the species colours at every distance. This is a per-component override applied once at spawn. A build that strips CPU access to vertex colours or normals retains the original paint at every distance.

### Blackthorn hound check

Travel to Blackthorn Moor with `-OssuaryVI`. The lead wolf uses six clips on the Ossuary Hound skeleton. Look for `OssuaryVI: Blackthorn hound, 6 clips` and the three-level `HunterLOD` entry for `SK_OssuaryHoundBeastVI` in the field log. The full source mesh remains available if the distance copy is missing or cinematic mode is active.

Generate the optional hide and ivory surfaces with `tools/build_ossuary_finishes.py` using the Unreal Python commandlet with `-AllowCommandletRendering -RenderOffscreen`. Material compilation requires a rendering device. The script skips existing assets under `World/Finishes`. Check for `OssuaryFinish: hide slot` in the game log. If either finish or source slot is absent the hound retains both original materials.

For a fixed roster capture, use `0.3 portrait 34 445 86 68` after arrival to inspect the silhouette and `0.3 portrait 16 204 92 75` for the face. In combat, check that the hound plants its feet during Prowl and Run, reaches full head extension at the first strike frame of Crush, then plays Recoil when broken and Fall on defeat. Both wolf attacks use the same Crush pose and keep their separate movement and damage rules.

## Adding a rig

1. Pick a specific existing role, site and rank. Keep the original model available for comparison. Use the exact VI mesh and clip paths from the CSV. Interchange abbreviates some names differently for each clip. IV and V models use different binds.
2. Follow [DBVanguard.cpp](DBVanguard.cpp). Validate required joints, positive clip lengths and matching skeletons before registering any components. Bind the weapon and light to the animated hand. The Warden already has a spear and lantern, so it skips the older knight equipment.
3. Measure offsets on the source model. The Haunted exports use metres and face +Z. Unreal uses centimetres and the imported meshes face +Y. The name `headIV` is still present on VI rigs. Attach facial highlights in bone space, as in [DBHorror.cpp](DBHorror.cpp).
4. Pin the grip's maximum extension to the first strike tick. Keep the existing windup and recovery lengths. Drive walking from the resolved displacement to keep feet planted when movement is blocked.
5. With Unreal's bundled Python, run `python -B Tests/check_creature_vanguard.py` from the project root. The optional log argument checks that both vanguard components and their visor details loaded. To review the result, compare a night approach, an attack at sword range, a stagger and a fall on both roads using a separate preview profile.
6. Compare frame timings with and without the flag at the same settings. Review distance meshes for missing materials, joints and silhouette changes. Generate skeletal LODs only on independent game copies. Never edit linked staging packages in place.
