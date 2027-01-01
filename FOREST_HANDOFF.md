# Whisperfang forest handoff

Written 31 December 2026 for branch `deep-forest`. Nothing on it has been pushed.

## Try it

Run `./play-light-blade.bat` for the campaign or `./play-village-roads.bat` for Golden Vale. Both start in Beautiful mode. If it feels too slow, use `./play-light-blade-fast.bat`. The desktop shortcut keeps its own older, faster settings and was left alone, so start from these files to see the new look.

To see the forest at its darkest, rest until night in a town and follow the trail into Whisperfang.

## What is in the forest now

* Giant ancient trees, tall canopy trees, titans, about 100 twisted trees with faces, and 750 boulders.
* A warm, sunlit edge by day that darkens with depth.
* At night, 50 moon shafts, pitch-dark stretches about every 60 m of trail, and silver mist that turns the trunks into black shapes.
* Six lanterns along the first part of the trail. The last is dead. The one before it gutters, dies and catches again.
* A dark figure in the mist on two long views. It vanishes when the hero comes within 25 m and stays away for 4 to 10 minutes.
* Something large that crosses a moon shaft in view every 1 to 3 minutes, so its shadow sweeps the trail.
* Growls and wind 24 to 95 seconds apart at night, with an occasional pair close together.
* A tipped cart, broken fence and spilled goods at three of the seven lairs.

## Beautiful mode against the fast settings

| Setting | Fast | Beautiful |
| --- | --- | --- |
| Shadow, post-process and effects quality | 1 | 3 |
| Foliage, texture and view distance quality | not set | 3 |
| Shadow reach (`r.Shadow.DistanceScale`) | not set | 1.6 |
| Texture sharpness at an angle (`r.MaxAnisotropy`) | not set | 8 |
| Volumetric fog | off | on, 12 px cells, 64 slices |
| Final sharpening | 0.12 | 0.4 |
| Tree and rock detail | reduced sooner | full |
| Screen percentage | 100 | 100 |

The settings live in `tools/beautiful-detail.bat` and `native-detail.bat`. The project's renderer settings are unchanged.

## Speed on the Radeon 740M at 1280 × 720

| | Fast settings, before | Beautiful, now |
| --- | --- | --- |
| Average by place | 22 to 39 fps | 13 to 19 fps |
| Slowest sampled frame, first view | 63 ms | 89 ms |
| Peak memory used by the game | 10.5 GB | 10.4 to 10.7 GB |
| Least memory left free | 0.9 GB | 0.7 to 1.1 GB |

Each figure averages a two-second sample at one place. An earlier run with other work going on fell to 55 MB free, so close other large programs while playing.

## Lumen trial

Lumen, SM6 and virtual shadow maps do start on this PC. They were tried from the command line only, so no project setting or branch changed. They stay off:

* 10 to 11 fps, below the 15 to 20 wanted.
* Only 85 MB of memory left free at the worst moment.
* The forest turned almost black by day (average 1 to 8 out of 255), because its light was tuned without Lumen. Every forest light would need retuning. The town looked about the same.

## Brightness against the reference art

Averages out of 255, without the interface.

| View | Game | Reference |
| --- | --- | --- |
| Sunlit edge | 44 (RGB 40/46/35) | Sunlit Ancient Forest, 49 (50/50/34) |
| Heart by day | 25 | goal 25 to 32 |
| Heart at night, in a black stretch | 13 (8/14/15) | Whisperfang Dark Forest, 20 (14/22/23) |
| Heart at night, between them | 22 (13/25/26) | the same |
| Lantern trail at night | 42 (49/41/31) | Lanternwood Night Trail, 34 |

## Night target for the terrain work

Picture: `E:\Light Blade\Pictures 2026-12-31\Night core target for the terrain work.png`

* View command: `viewpoint 129900 262200 ground 12 435`, at night, after `travel 21`, in Beautiful mode.
* Mean 13.0, median 5.6, darkest 5 percent at 0.9, brightest 5 percent at 55.7, RGB 8/14/15.
* Exposure is manual, 2.05 stops added at night, so it never brightens a dark spot by itself.
* Sky light 2.43, colour .60/.78/.84. A black stretch cuts it by up to 76 percent.
* Moon .585, falling to 70 percent in the heart, colour .48/.74/.95. A black stretch cuts it by up to 45 percent.
* Moon shafts 130 candela each, scaled by place. They are the only strong light.
* Fog colour .0052/.0090/.0100, cut by up to 65 percent in a black stretch. Volumetric fog extinction .22.
* Added vignette .32.

The forest blends from the open-air sun, sky and fog by `Depth` in `DBDeepwood.h`. When the terrain work changes the open-air values, compare this view again. GRAPHICS.md lists the `db.Wood` variables that tune the night.

## Tests

Run on the final code, all passing:

* Tree collision: 6 trunks passed sweep, walk, escape, retreat and bypass.
* Both hunts, the forge, saved progress, all 28 locations and 52 screenshots.
* Lairs: over eight outings, all 7 were sometimes empty and sometimes occupied.
* Fast mode in the deep forest: 30.5 to 32.8 fps, slowest frame 39 ms.

Run on earlier commits of this branch and not repeated, because the later work did not touch them:

* On 597d408: combat, native, first hit, spells, hordes, living town and elements passed.
* Sword contacts failed once there, when one heavy hit missed on Hollowpine. They passed on the next run, and again on the code of b5c66e6.

## What still differs from the reference art

**Sunlit Ancient Forest**
1. Crowns are flat leaf cards. The art has layered branches (`ancient*`, `canopy*`, `M_GiantLeaves`).
2. The path is wide and bare. The art has roots, moss and small plants right across it (`M_GiantFloor`, plant spacing in `DBDeepwood.cpp`).
3. Trunks lack thick moss cushions and deep bark relief (`M_GiantBark`).

**Whisperfang Dark Forest**
1. Roots look thick and smooth, and some seem detached from the soil (`tangle0`, root limbs in `build_forest.py`).
2. The art closes the view with a tangle of thin bare branches. The game has fewer (`haunted*`, `deadtree0`).
3. Ground light is still flat in the northern clearing.

**Lanternwood Night Trail**
1. The path is litter. The art has worn, cobbled stone.
2. There are no rail fences or warning signs along the trail.
3. Lantern light falls on a wide even patch and is a little brighter than the art.

**Forest Ruins and Stream**
1. There is no running stream in the wood, only still pools.
2. No mossy ruin of that size stands among the giant trees.
3. No game picture was taken for a side-by-side with this one.

**Forest Settlement Overview**
1. The titans do not stand out above the canopy from outside (`titan*` height and placing).
2. Far trees are small, thin firs in the meadow view. The art has a rolling, broad canopy.
3. No game picture was taken from a matching height.

**Smaller faults**
* Ragged dark shapes hang in front of the mist at one northern lair. They look like distant leaf cards, but the cause is not confirmed.
* `ivybed` still looks like flat rosettes, and `CopperLitter` like orange triangles.
* The first stretch of trail by day has bright grass and grey haze.

## Room for better trees

The game leaves about 0.7 to 1 GB of memory free, so there is little room for new textures. The twisted trees use about 42,000 triangles close up, and 100 of them ran at the speeds above. As an estimate, not a measurement: near trees could go to about 60,000 triangles if only a few are close at once, with shared 2K bark textures. A single shared 4K bark is worth one trial.

## Where things are

* Placing, light, mist and scares: `Source/LightBlade/World/DBDeepwood.cpp`
* Trail, lairs and depth: `Source/LightBlade/World/DBDeepwood.h`
* Tree and fern shapes: `SourceAssets/DeepForest/GiantTrees/build_forest.py`, `build_haunted.py`, `build_variants.py`
* Materials and import: `tools/prepare_gianttrees.py`, run by `build-gianttrees.bat`
* Pictures beside the reference art: `E:\Light Blade\Pictures 2026-12-31\Beside the reference art`

## If leaves turn into bare pale cards

This happened to some older trees when `M_DeepLeaf` was loaded from the shader cache. The cause was not proven. Rebuilding the material fixed it, and every picture run since has been clean. If it returns, close Unreal and run `build-deepwood.bat`.
