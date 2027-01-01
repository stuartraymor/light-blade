# Hearthhaven preview

![Unreal free-flight starting view](Previews/Hearthhaven.png)

The normal project opens Path and uses the existing game mode. The preview maps in Content/LightBlade/Trial use DBTrialMode and do not progress a save.

Run **explore-square.bat** to fly around TrainingSquare. Use the mouse to look, WASD to move, E to rise and Q to descend. Alt+F4 closes the preview. The buildings, props, plants and boar are scenery. This level has no combat, dialogue or NPC simulation.

## Repeating the measurements

Close the editor and other GPU workloads first. The scripts launch UE 5.9 in game mode, windowed at 1280 by 720 with VSync and audio off. A camera moves sideways for 10 seconds of warmup and 20 seconds of measurement. Timing is wall time between game ticks. The stats include stalls but do not measure display latency. Read the TrialResult line printed at exit. Screenshots go to Saved/Screenshots/WindowsEditor.

| Command | Content | FPS | 95th percentile ms | 99th percentile ms |
| --- | --- | ---: | ---: | ---: |
| benchmark-trial.bat | Landscape, guild hall and painted boar | 46.02 | 23.20 | 24.13 |
| benchmark-square.bat | Town and 3,794 plants | 30.64 | 34.93 | 36.05 |
| benchmark-square.bat balanced | Same town, shadow quality 2, 90% render scale | 31.35 | 32.83 | 33.47 |

![Final benchmark camera](Previews/TrainingSquare.png)

These are individual Radeon 740M runs. The elevated screenshot predates the distant fir shadow adjustment. With all trees casting shadows, the same layout measured 29.64 FPS at native scale and 30.29 FPS in balanced mode. The first town layout without undergrowth and with different lighting measured 36.28 FPS. Camera passes include no moving creatures or townspeople. Profile again with animation and crowds before choosing final mesh budgets. The source blacksmith alone has 487,465 triangles. Run tools/sample_inventory.py with Python 3 to inspect the other GLBs.

## Reproduction

The maps are checked in with Git LFS. Building from the supplied source assets on a fresh project copy requires the existing LightBlade textures and materials. With Unreal closed, run build-unreal.bat, import-trial.bat, build-square.bat, dress-square.bat and finish-square.bat in order. Existing trial terrain is preserved and the square builder refuses to overwrite an existing square. The dressing pass replaces Planting_ groups and changes trial lighting and fir materials. The finishing pass rebuilds Edge_ actors, including paving, houses and firs. Keep hand edits outside those generated groups.

The 4,033 square G16 image uses a 200 cm grid, Z scale 400 and sea code 32768. The centered landscape is a single level with 1,024 components. The two maps each store a landscape for independent comparisons. The ground blends four masks over a grass base. Other regions still need their own surfacing, water, planting, streaming and gameplay integration. No story content has been added.
