# Light Blade graphics guide

Use **Golden Vale by day** to judge sunlight, distant hills and the field HUD. Use **Hollowpine Road at night** to judge the lamp glow, tree silhouettes and visibility of the trail. Keep one screenshot from each location before adjusting anything.

This guide covers the Unreal Engine 5.9 Frontier map. It describes the project's source and the targets for this pass. A target still needs to be checked in a running build. The last section lists future work separately.

## 1. Set the light before changing surface colours

1. When Unreal is idle, open PowerShell in the project folder, and run `./build-unreal.bat` after C++ changes. Wait for a successful build. The launcher only builds automatically when the module is missing, so launching alone can show an older version.
2. Run `./play-light-blade.bat`. This selects `/Game/LightBlade/World/Frontier`. Opening the project directly can put you on the older Path map. Let shaders finish compiling before judging the view.
3. Travel with **M**. Use **C** to restore the default camera distance and **V** to hide the HUD outside combat. Match the horizon height in [Kaelen Meadow HUD](Reference%20Art/Interface/Kaelen%20Meadow%20HUD.jpg). Check that the pale seed heads separate from the earth, clouds retain detail, and the far slopes look cooler and softer than the foreground.
   **Time of day.** On the Frontier every light, fog, sky and grade value for open country comes from the table in [DBDaylight.cpp](Source/LightBlade/World/DBDaylight.cpp): night, dusk, sunset, golden and day. `DBDaylight.h` holds the hours for dawn, dusk and the lamps, and `SecondsPerHour` (120, so a day lasts 48 minutes). `LayDaylight` in DBDeepwood.cpp is the only place that writes the sun, skylight and fog colours, with the forest shade on top. Scripted runs hold 10:30 or 23:00. Use `hour 18.75` in a test script to jump, or `run 3 30` to pass three hours in 30 seconds. `Measure-Field.ps1 -RouteName Daylight` and `-RouteName Ground` take the comparison pictures. Rebuild the sky, cloud shadows and water with `build-daylight.bat`. The numbers in step 4 below describe the older fixed day and night, which the table replaces.
4. Open [DBWorld.cpp](Source/LightBlade/World/DBWorld.cpp). In `ADBWorld::SetNight`, work in the Frontier branch. Start with the sun direction and intensity, then adjust `SetLightSourceAngle` in `Build` to soften shadow edges. The source sets **5.36 daytime intensity with the cloud mask** (4.72 without it) and a **2.4° source angle**. Hold manual exposure steady while comparing them. The day and night sky materials sample the HDR panoramas in `SourceAssets/sky`. Use [prepare_clouds.py](tools/prepare_clouds.py) with `-AllowCommandletRendering` to rebuild only the two sky materials. The night sky combines a cool overcast with the night panorama. Tune the cloud sampling angle and bright areas above the Golden Vale ridge and Blackthorn Moor before adjusting the skylight. The skylight recaptures the scene after the sky changes. Compare the right edge of `MoorLantern` at night with `MoorDay`. If the distant hills have a white band, check the fog cutoff against the outer ring of [build_backdrop.py](SourceAssets/tools/build_backdrop.py). The backdrop extends 26.52 km and the furthest playable corner is 5.71 km from centre. The 34 km cutoff lies beyond both combined, inside the 43 km sky sphere from every playable viewpoint.
5. In `UpdateZone`, tune the transition between open ground and woodland. The daytime base density is **0.024**, with fog beginning 8.5 m away. The target forest contribution is **0.051 × ForestWeight**, added to the base fog density. A separate low layer adds **0.024 × ForestWeight** with a height falloff of 1.6. Its height follows the player smoothly between meadow tiles. Walk into the trees as well as travelling directly there. The nearest trunk should retain bark detail while two or three progressively lighter rows recede behind it. Compare with [Sunbeams on the Mossy Trail](Reference%20Art/Environments/Sunbeams%20on%20the%20Mossy%20Trail.jpg).
6. Set the overall saturation multiplier last. Start at **0.86 by day** and **0.76 by night**. Check skin, grass and metal together. If just one object looks too colourful, correct its material first.
7. Return to Hearthhaven and press **B** to rest and change the time. In [DBLamps.cpp](Source/LightBlade/Settlement/DBLamps.cpp), `TownLighting` pairs material slots ending in `_glass`, `_flame` and `_ember` with lit materials. Inspect the fixture up close, then step back until two pools of light are visible. If the flame glows but the path stays dark, inspect the point light's position, radius and strength. In `UpdateZone`, streetlights within 25 m receive small independent variations. Walk across that boundary and check for sudden brightness changes. Along the road, `UpdateLanternHaze` draws a depth-tested amber glow using the hearth material. It updates the shared mesh on a 20 Hz schedule and fades from 64 to 80 m with the point lights. Run `test-hordes.bat` and compare `MoorNight` with `MoorLantern` to check near and far falloff. The first frame-time sample in `Saved/hordes.log` measures the night road and the second measures combat.

8. Rest at Hearthhaven and inspect the cooking pit. `DBLamps.cpp` animates narrow flame ribbons and sparks around each fuel bed. `M_CooledFlame` masks the static tongues and `M_Hearthlight` uses vertex colour and opacity on the animated mesh. Rebuild these two materials with the Unreal Python commandlet running `tools/build_hearthlight.py` with `-AllowCommandletRendering`. Check both daylight and night so the innermost flames retain colour.

Compare the result with [Hostile Lantern Road](Reference%20Art/Environments/Hostile%20Lantern%20Road.jpg). Look for a warm centre, readable ironwork around the lamp, and cool shadow between fixtures. Rest again and confirm the original glass returns and local pools switch off in daylight.

For an open hearth, compare the Hearthhaven slider in [Compare.html](Previews/Compare.html) and the two frames in `Saved/Test/CookA.png` and `CookB.png` after running `test-living.bat`. In [DBLamps.cpp](Source/LightBlade/Settlement/DBLamps.cpp), adjust the point light for the reflected pool on the cook and paving first. The starting intensity is 9 lumens at night and 110 by day, multiplied by the fire scale and pulse. Then tune the vertex alpha of the flames to keep individual tips visible. The original square map also spawns two fixed bulbs over fires. The log should show two `Replaced fixed hearth light` entries on that map. If the paving or cook turns white, check for a duplicate point light before adjusting the shared hearth material, which also affects lantern halos.

After reimporting the town kit or wardrobe, run `tools/prepare_framing.py` through the Unreal Python commandlet with `-AllowCommandletRendering`. This rebuilds the timber, canvas, stone and plaster materials and enables instancing on the cloth used for wall hangings. Check `Saved/living.log` with `Tests/check_living.py`. A missing instancing flag can make every beam in the batch use Unreal's default material, even if it looks correct on a single prop.

For Kaelen, run [prepare_traveller.py](tools/prepare_traveller.py) in the Unreal Python commandlet with `-AllowCommandletRendering` to regenerate the two gear materials. Keep the colour and tangent inputs from [DBTraveller.cpp](Source/LightBlade/Player/DBTraveller.cpp). The fabric uses the market stall linen colour map because the shared rough linen diffuse asset was imported as a normal map. The cool fill uses the dyed surface colour and occlusion map. Check that seams stay dark on Blackthorn Moor and that silhouettes still read against the grass. Inspect the folds, shoulder straps and buckles in motion with the camera reset using **C**.

## 2. Fit the HUD around the playable view

The field HUD uses Unreal Canvas in [DBFieldHud.cpp](Source/LightBlade/UI/DBFieldHud.cpp), with the scale set in [DBHud.cpp](Source/LightBlade/UI/DBHud.cpp). Keep [Kaelen Controls](Reference%20Art/Interface/Kaelen%20Controls.png) open alongside the meadow reference. The game loads this atlas from the project folder at runtime. Keep the file at its current path when copying the project. Live values, navigation and recovery timers come from gameplay.

1. Build the layout in a **1920 × 1080** design space. Use `min(CanvasWidth / 1920.0, CanvasHeight / 1080.0)` as the uniform scale. At 1280 × 720 the scale is two thirds. Anchor corner groups to their respective screen edges. Scale the destination rectangles while keeping source crops in atlas pixels.
2. Check the portrait and bars at upper left, then open **F1** Hero, **F2** Skills, **F3** Supplies, **F4** Map and **F5** Settings. Check the upper-right minimap and currencies. Move along a road junction and rotate the camera. The map should reflect the local world masks and its direction indicator should follow the camera.
3. Hold **Left Alt** and hover over each supply. Check its effect, then click a tonic while its resource is low. Verify the count drops by one. Try again at full capacity and check that the count stays unchanged. With a ward active, verify that the tooltip and latest result sit above the timer. Switch between sword and magic with **Tab**. Trigger one of **1–4** and watch the recovery indicator complete.
4. Check both input layouts. Arrow movement shows **Q W E R** for supplies. Enable **F5 → WASD movement** and verify the bar shows **Q Z E R**. **W** should move forward and **Z** should restore Focus. **E** should restore stamina in both layouts. **X** is an alternate stamina key only in WASD mode. Press **E** and **X** together in that mode and verify a single tonic is consumed. **B** rests in either layout. Compare the key labels with [DBPlayerController.cpp](Source/LightBlade/Player/DBPlayerController.cpp).
5. Repeat at 1280 × 720 and 1920 × 1080. Open and close the quick menu, hide the field display, enter combat and take damage. The enemy's hands, weapon and ground warnings should stay visible.

### HUD hierarchy and input checks

Keep the field frame at the viewport root. Use the same rectangle for rendering and hit testing. In Canvas, submit the open menu after the field controls so it receives clicks first. Keep screen-centred overlays independent of the bottom-centre bank.

| Parent anchor | Children in draw order | Binding |
| --- | --- | --- |
| Upper left | Bar frames, HP, Focus, stamina, portrait, level, name | Hero rules, saved level and outfit |
| Upper centre | Engraved navigation buttons, hover and selected state | Click or F1 through F5 |
| Upper right | Terrain tile, tree and structure marks, living foes, travel points, heading, wallet | Local terrain samples, player position, camera yaw and rewards |
| Lower left | Four item frames, live quantities, key caps, ward timer, hover tooltip and latest result | Health, Focus, stamina, ward |
| Lower centre | Sword 1–4, central Space shield, magic 5–8, element 9 | Tab highlights a group. F2 reorders slots. The radial sweep ends when an attack can chain after a strike, dodge, guard or flinch. Mend’s green duration strip follows its assigned slot. |
| Lower right | Bag, book, helmet and gear | Supplies, skills, stats and settings |

Run `test-controls.bat` after building. Check the nine images in `Saved/Test` and run `Tests/check_controls.py` with the Unreal Python interpreter. The F keys must leave the viewport in Lit mode. Keep the five project-level removals in `Config/DefaultInput.ini` when merging input settings. The controls test uses its own test_controls_ save prefix.

## 3. Tune materials at three distances

The Python generators rewrite material graphs. Save any hand edits before running them and put lasting changes in the generator. Close the editor first. Changing light or HUD code alone needs no material regeneration.

For the next PBR pass, use these starting values on a duplicate material instance. These are tuning targets. The shipped surfaces have different map coverage.

1. Use matching 2K base colour, normal and packed masks for one trail section, one stone and one trunk. Reserve 4K for close surfaces that visibly benefit. Set base colour to sRGB, normal compression to Normalmap and packed masks to linear sampling. Confirm which channel carries each signal before wiring the material.
2. For an ORM texture, route R to ambient occlusion, G to roughness and B to metallic. Keep soil, moss, leather and fabric nonmetallic. Start worn leather at 0.62–0.80 roughness and fabric at 0.78–0.95. Check highlights while rotating past a lamp.
3. Multiply a large-scale noise mask by the trail's depression mask. Use it to blend dry earth toward slightly darker damp ground, lowering roughness from about 0.85 to 0.42 only in the wet patches. Blend fine grit normals at close range and fade detail across 8–20 m.
4. On rock, combine upward-facing world normals with moisture and noise to place moss. On bark, use trunk-relative height to concentrate moss near the base. Preserve broad rock and bark normals under the moss.
5. Test a small height offset only on the cinematic trail instance. Fade it out at grazing angles and by 8 m. Profile it against normal mapping alone before enabling it elsewhere. Avoid parallax on foliage, moving cloth and broad distant terrain.

| View | Existing material and generator | What to inspect |
| --- | --- | --- |
| At the player's feet | `M_Cart` in [build_finishes.py](tools/build_finishes.py) | The trail uses rocky colour, normal, occlusion and roughness textures. Vertex red controls moisture, green blends shoulder soil, blue identifies gravel, and alpha controls coverage. Check the centre for holes and the margins for grass breaking through. The mask clip value starts at 0.34. |
| Across the field | `M_Windgrass` in [build_frontier.py](tools/build_frontier.py) | Two-sided foliage uses vertex colour, reduced light transmission and two wind frequencies. A local height mask anchors the roots and reaches full strength at 31 cm. Watch for sliding roots or synchronized motion. |
| Across the valley | `M_Wilds` in [build_frontier.py](tools/build_frontier.py) | Regional masks mix ground colour and normals. A broad 63 m texture repeat varies the hillsides. Look for obvious tiling and sharp boundaries between soil, rock and pasture. |

Run `./build-finishes.bat` for changes to the trail material or `./build-frontier.bat` for changes to terrain, water and grass. Check `Saved/finishes.log` or `Saved/frontier-import.log` for failures before relaunching. In the editor, confirm the landscape uses `M_Wilds` and instanced plants use `M_Windgrass`. The detailed meadow tiles use `M_WindgrassTile`. Both materials can be rebuilt separately from the level with [prepare_windgrass.py](tools/prepare_windgrass.py) and `-AllowCommandletRendering`. The tiled version reads vertex alpha. Roots stay fixed at zero, the knee bends at 102 and the flower head follows the tip at 255. This keeps the wind independent of elevation across each sloping tile.

## 4. Shape the meadow and forest

Start with [DBFrontier.cpp](Source/LightBlade/World/DBFrontier.cpp) for level assembly and cart tracks. Edit [DBMeadow.cpp](Source/LightBlade/World/DBMeadow.cpp) for foreground grass, [DBWoodland.cpp](Source/LightBlade/World/DBWoodland.cpp) for larger plant batches and [DBTerrain.cpp](Source/LightBlade/World/DBTerrain.cpp) for ground and collision. They share [DBFrontierLayout.h](Source/LightBlade/World/DBFrontierLayout.h). World distances are in centimetres.

1. **Path.** Keep `FCartway::Centre` and `Width` shared between the trail mesh and grass exclusion. In Golden Vale follow the narrow bends past the stone groups. Check each bend in both directions for floating gravel or long bare strips.
2. **Foreground.** Four close patches at the Golden Vale approach add curved, tapered fescue blades with a separate seed head on selected stems. `RefreshMeadow` uses a 5 by 5 grid of ten-metre tiles for the finest blades. Walking one tile straight ahead replaces five tiles, retaining the other twenty. The game thread samples the roots, then worker tasks build separate vertex buffers for incoming tiles. Keep component uploads on the game thread after all tasks finish. The larger plant meshes track their source cells and batch instance additions and removals at the edge of the active area. Cross that distance slowly, then sprint. If the same flower jumps each time, check that placement uses stable cell seeds and that the generation area covers the visible radius.
3. **Middle distance.** `ScatterWoods` groups Golden Vale dry grass, bellflowers, mossy rock, shrubs, stumps and ferns in hierarchical instance batches. Adjust the number and spacing of groups before increasing the number of meshes in each. Keep the centre of hunting trails clear. Compare the near fir meshes against the lower-detail trees behind them, especially when their crowns cross the horizon.
4. **Horizon.** Golden Vale uses ten batches of irregular branch fans along terrain contours. The landscape blends dry grass within 172 m of the overlook and fades back to the biome maps by 372 m. Larger patterns use world scales of 63 m and 482 m. Check the ruined gatehouse against [Rolling Meadow and Distant Ruins](Reference%20Art/Environments/Rolling%20Meadow%20and%20Distant%20Ruins.jpg). In Whisperfang, turn in a full circle and check for sudden gaps in the canopy. Distant tree batches omit shadows to contain the cost. Keep near foliage and distant silhouettes on separate visibility budgets.

## 5. Measure the cost

Use the same camera, window size, time of day and route for every comparison. The launchers currently open a 1280 × 720 window and cap the game at 60 FPS.

| Launcher | Internal screen percentage | Main differences |
| --- | ---: | --- |
| `play-light-blade-performance.bat` | 72% | Lower shadow, post-processing and effects quality |
| `play-light-blade.bat`, `play-village-roads.bat` | 100% | Beautiful, the default. Volumetric fog, light shafts, three long shadow cascades with contact shadows, full-detail trees and rocks |
| `play-light-blade-fast.bat`, `play-village-roads-fast.bat`, `play-light-blade-native.bat` | 100% | The earlier default, about twice the frame rate |
| `play-light-blade-cinematic.bat` | 100% | Beautiful with its earlier settings: slightly shorter shadows and stronger sharpening |

Beautiful starts the game with `-CinematicFrontier` and the settings in [beautiful-detail.bat](tools/beautiful-detail.bat). In code it is `bCinematicSky` in [DBWorld.cpp](Source/LightBlade/World/DBWorld.cpp). The checks and the fast launchers keep [native-detail.bat](native-detail.bat).

1. Open the Unreal console with **~** and enter `stat unit` and `stat fps` separately. For an uncapped comparison use `t.MaxFPS 0`, then restore `t.MaxFPS 60` when finished.
2. Walk the Golden Vale path, turn through dense forest, then approach a row of lit windows. Repeat after the first traversal to separate loading stalls from steady rendering. Record Game, Draw and GPU milliseconds plus any repeatable spikes.
3. On the integrated GPU, aim for **40 ms per frame at 25 FPS**. Compare the 95th percentile and the longest sequence over 50 ms as well as the average. If GPU time dominates, inspect `stat gpu` and isolate fog, shadows or foliage overdraw one at a time. If Game time spikes at regular walking intervals, profile `RefreshMeadow` before lowering resolution.

## 6. Check the build

When Unreal is idle, run `./verify-frontier.bat`. It builds, runs a scripted hunt, reloads the test save for a tour and checks the results. Inspect the fresh captures in `Saved/Test` and logs in `Saved/frontier.log` and `Saved/tour.log`. Run `./test-adversaries.bat` after the tour for the Knight and Sorcerer encounters.

Check the first combat encounter for loading stalls. `StreamGameplayAssets` in [DBGameMode.cpp](Source/LightBlade/Encounters/DBGameMode.cpp) requests the hero clips and combat cues at startup. Keep the handle alive until the world closes. Compare `FlushAsyncLoading` lines from the first `DBSelection` to the second kill in `Saved/hordes.log`. Frame samples above 55 ms log the duration of any garbage collection in that frame. In a standalone game, the opening 15 seconds of combat can defer routine garbage collection. The guard leaves at least 45 seconds between protection windows, yields below 1 GiB of available physical memory and leaves forced and active collections alone. Check later frames as well, since the collection still has to run. A screenshot itself can stall the renderer, so compare with a run without captures before attributing a spike to gameplay.

Review the screenshots at full size and watch a live traversal. Still images cannot show shimmering hair, grass popping, lamp flicker, input mismatches or uneven frame pacing. Keep a record of the preset, location, time of day and frame time with each comparison.

### Character lighting

Use **T** to compare the two outfits in the same light. The traveler's cloak should turn with a slight delay while the pack follows the torso. Check the pocket flaps and stitching against the leather below them. In `tools/import_people.py`, the red and green channels of the packed textures supply occlusion and roughness for fabric, leather and steel. Watch the shoulder plates as you rotate past a lamp. They should show a broader highlight than the polished gold trim. Use `import-people.bat` after changing those material graphs.

### Verify vegetation and camera clearance

1. Run `test-gpu-pass.bat` with Unreal closed, then run `python Tests/check_grass.py`. The four views log the grass instances submitted by Unreal's hierarchical instancing system. The script compares each count with the same instances at full detail. GPU occlusion can reject more triangles. Use the native frame test for actual frame times.
2. Check the low grass fans, taller tips and dry stems in motion at the same camera height. Keep the full seven triangles per blade at close range. The second mesh retains the root, middle and tip with three triangles. Rebuild the reduced source meshes with `python tools/grass_lods.py` before running `tools/import_grass_lods.py` in Unreal Python. The importer validates material counts, bounds and mesh layout before saving.
3. Use `test-living.bat` and `python Tests/check_living.py` to check doors, wall slides and view clearance. When a wall forces the camera within 65 cm of the shoulder pivot, the local view hides the hero. Backing away beyond 85 cm restores the model. The gap keeps small movements along a wall from repeatedly toggling the character. Check `WallCamera`, `WallTilt` and `WallSky` in `Saved/Test`.
4. Run `test-hordes.bat` and `python Tests/check_hordes.py` to verify the two encounters. Defeat timing starts on the selection click and includes time spent capturing performance data. A vanished enemy without an observed death fails the check.

### Whisperfang's deep forest

`Depth` in [DBDeepwood.h](Source/LightBlade/World/DBDeepwood.h) runs from 0 outside the wood to 1 in its two dark hearts. Planting, leaf litter, light, fog, mist and lairs all read it, so move or resize the forest there. The trail and the seven lairs are listed in the same file.

1. To add a tree, import its mesh under `World/Deepwood` and add a row to `Timbers` in [DBDeepwood.cpp](Source/LightBlade/World/DBDeepwood.cpp). Each row sets the mesh, an optional distance mesh, its height and trunk radius, and how often it grows at the edge, in the middle and in the heart. Keep Nanite off on imported meshes. The project draws without it, and an enabled mesh shows only its reduced fallback.
2. Rebuild the first kit with `python SourceAssets/DeepForest/grow.py`, then `build-deepwood.bat` with Unreal closed. Without the kit the game keeps the regular forest.
   The giants, the twisted trees with faces and the extra shapes come from `build_forest.py`, `build_haunted.py` and `build_variants.py` in `SourceAssets/DeepForest/GiantTrees`. Each takes that folder as its argument and needs numpy and pillow. Then run `build-gianttrees.bat`, which also builds their bark, leaf, floor, mist and eye materials.
   To match the night in the dark heart to [Whisperfang Dark Forest](Reference%20Art/Environments/Whisperfang%20Dark%20Forest.jpeg), change the `db.Wood` console variables while the game runs (`Exposure`, `Sky`, `Moon`, `Gap`, `Shaft`, `Shadows`, `Mist`, `Fog`, `Vignette`), then copy the values into `DBDeepwood.cpp`. `db.Wood.Day` sets how warm and contrasty the wood is by day.
   The dark is uneven on purpose. `db.Wood.Pits` sets how far the light falls in the black stretches, which come round about every 60 m of trail (`TrailRun` in `DBDeepwood.h`). `db.Wood.Silver` scales the moonlit mist behind the trunks. It takes effect when the world loads, so set it on the command line. Aim for a picture average of 15 to 30 out of 255 in the heart, with the darkest twentieth under 5.
3. Most of the darkness comes from `ShadeDeepwood` and the shade painted into the litter. Real shadows use hidden, reduced copies of the nearest trees. `HauntDeepwood` runs what moves: the lair eyes, the figures in the mist, the shadow that crosses a moon shaft and the sounds. The trail lanterns reach only as far as the heart. The last is tagged `DBDead` and the one before it `DBFailing`, which `DBLamps.cpp` reads.
4. Compare `./Tests/Measure-Field.ps1 -Label <name> -RouteName Deepwood` before and after a change. `-RouteName Lairs` rests through eight outings, checks that lairs are sometimes empty and fights in one.

### Future passes

The current renderer settings in [DefaultEngine.ini](Config/DefaultEngine.ini) disable ray tracing, Nanite, virtual shadow maps and dynamic global illumination. Beautiful retains those project settings. Virtual shadow maps need the SM6 renderer, which the project does not use. Evaluate higher-cost lighting separately on the target hardware. Other follow-up work includes more varied cliff silhouettes, and close-up checks of skin shading, eyelids and hair edges under both sun and lantern light.
