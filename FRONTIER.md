# Light Blade · The Frontier

Double-click **play-light-blade.bat** in this folder with the editor closed. Keep the project and SourceAssets together. This Windows development build uses the local Unreal 5.9 installation and opens a 1280 × 720 game window. Give the terrain and shaders time to load on the first visit.

**play-light-blade.bat** now starts in Beautiful mode, with volumetric fog, light shafts, longer tree shadows and full render resolution. For about twice the frame rate, use **play-light-blade-fast.bat**. Press V to hide or restore the HUD during exploration. Combat brings it back automatically.

If movement feels slow, use **play-light-blade-performance.bat**. It reduces render resolution, shadows, post-processing and effects while keeping the same saves and controls.

## Field controls

If a wall or prop traps you outside combat, press **Backspace** to return to the closest arrival point. **H** returns you to Hearthhaven. Neither action rests the party.

## Houses and grazing grounds

At **Greenvale**, turn around at the arrival point and walk straight into the granary. Walk back through the same doorway to leave. Look past the building for the fenced sheep pasture. **Frostmere** has a second flock. **Rivers Bend**, **Ironridge**, **Shadowfen** and **Baywatch** each have a furnished lodge near the main street. Enter through the open doorway. Older closed facades remain scenery.

In **Golden Vale**, look left across the grass for deer and right near the road for hares. On arrival, watch the verge just ahead for a red squirrel and the grass farther right for a coyote. Their starting positions vary around obstacles. Approach slowly to see them feed before they scatter. These animals are separate from combat encounters.

## Fighting and travel

Press **M** or **F4** to open the world map. You can also hold **Left Alt** and click the minimap or its shortcut. The blue arrow shows your position and facing. The destination numbers match the list on the right. Outside combat, click a marker or its row to travel immediately. Press the same shortcut again or **Esc** to close the map.

Arrow keys move at a steady 4.2 m/s. Hold either **Shift** key while moving to sprint at 10.8 m/s. Release Shift to ease back to a run. Combat and target lock disable sprinting. Shift also works with optional WASD movement.

Start at Lanternwood Trail to fight a single Bark Spider by day or a Ghoul Wolf at night. Choose Hollowpine Road for a forest horde or Blackthorn Moor for a more open fight. See the [bestiary](BESTIARY.md) for the lineup. In settlements, approach a resident and press **G** or click their prompt to talk. You can also use **G** for Rowan and Tide's services.

The five gold buttons open stats, skills, supplies, travel and settings with **F1–F5**. The minimap tracks nearby destination markers, living enemies and camera direction. Gold and crystals come from rewarded kills. There is no spending menu yet.

Hold **Left Alt** and hover over a supply to see its effect, then click to use it. You can also press the key shown under each item. Switch movement layouts in **F5 → WASD movement**.

| Supply | Arrow keys | WASD | Effect |
| --- | --- | --- | --- |
| Healing draught | **Q** | **Q** | Restores up to 35% of maximum health |
| Focus tonic | **W** | **Z** | Restores up to 50 Focus |
| Stamina tonic | **E** | **E** or **X** | Restores up to 60 stamina |
| Ward | **R** | **R** | Halves incoming damage for 12 seconds |

The WASD bar shows **Q Z E R**. **X** is an alternate stamina key in that layout. A short message above the bar confirms use or explains why you couldn't use an item. The blue timer shows how long your ward will last. **B** rests in either layout.

Gold points beside an enemy health bar identify your selected target in a pack. **1–4** always use sword skills. **5–8** cast magic with the sword drawn. **Tab** changes only the highlighted group. Open **F2** and click two skills in the same group to exchange their positions for this session. Click a supply in **F3** to use it without closing the inventory.

| Default key | Move | Effect |
|---|---|---|
| 1 | Light slash | Three-hit sword combo |
| 2 | Heavy cut | Heavy sword strike |
| 3 | Low kick | Posture damage |
| 4 | Palm strike | Close strike |
| 5 | Crescent | Moving arc, 25 Focus |
| 6 | Light lance | Piercing beam, 50 Focus |
| 7 | Mend | Restores 15%, 20% or 25% of maximum health over two seconds for 25 Focus |
| 8 | Dawn surge | Restores up to 60%, 70% or 80% of maximum health for 75 Focus |
| Space | Radiant Shield | Absorbs up to 40%, 50% or 60% of maximum health for 25 Focus. Lasts eight seconds and recharges 15 seconds from casting. |

Press **9** or click the element above the shield to cycle through Arcane, Lightning, Fire, Water and Ice. This changes both sword and offensive magic. You can practise attacks without a target.

Mend and Dawn surge share healing practice. Radiant Shield advances separately. Each cast that restores health or absorbs damage counts once. After four effective casts the next cast uses rank II. After twelve it uses rank III.

Watch the green strip under Mend. You can cast Radiant Shield while healing. Starting a manual attack ends Mend early. Automatic attacks wait until the strip runs out.

The shield absorbs damage remaining after the R ward and physical defence. A perfect block leaves the barrier intact. The dark sweep shows move recovery. See the [graphics and HUD guide](GRAPHICS.md) for implementation details.

[Compare the game with the reference artwork](Previews/Compare.html) using the draggable divider. The first four landscapes and six monster views show the reference on the left and gameplay on the right. The other five views compare earlier builds. For the meadow view, travel to **Golden Vale** and press **T** from the swordswoman outfit. Keep Reference Art and Previews beside the project for the HUD artwork.

## First hunt

1. Use the arrow keys to move and move the mouse to look around. Aim with the centre dot and left-click an enemy. Hold Left Alt for a free cursor over HUD buttons or individual targets. Menus and the skill ring release the pointer automatically. Right-click still defends. Use the wheel to zoom and C to reset the distance. Combat pulls the camera back if you zoomed in. Press T to switch between the swordswoman and the hooded traveler for this session.
2. Press J to reach an active hunt. Click the creature to approach and attack. Hold the left button to choose a technique. Right-click when the attack flashes. Q drinks a healing draught.
3. After combat press H to go home. I shows what you gathered. Press F in Hearthhaven to spend materials or silk on a stronger blade. Each upgrade adds 11 attack, up to eight upgrades.
4. Press B at home to recover, refill draughts, change between day and night and repopulate the wilderness.
5. Use M to pick a destination, K for skills and Escape to close a menu or exit. Travel is unavailable during combat.

## Settlements and tougher hunts

Use M to reach the new villages. In **Alder Hollow**, press G near Rowan by the red stall to refill five draughts. At **Rivergate Quay**, press G near Tide at the approach to the bridge to recover Focus. **Frostmere** has a smith and a torchlit gate. B changes the time of day and restores the wilds in these towns too.

**Blighted Court** is home to the Corrupted Knight. Watch for his heavier downward strike and dodge the red warning. In **Whisperfang**, sidestep the Dark Forest Sorcerer's line of attack. You can return home with H once combat ends.

Press **F4** for **Bonewood** (Spineback Corpse Crawler by day, Graveyard Revenant by night), **Reaper’s Crossing** (Scythe Revenant) or **Veiled Ruins** (Veiled Ruin Wraith by day, Chained Pale Ghoul by night). The Antlered Wendigo hunts at **Sorcerer Ruin** by day and **Forest Ruins** at night. Press **B** in town to change the time. See the [bestiary](BESTIARY.md) for reference coverage.

## Saves and tests

**test-haunts.bat** captures the new creatures in a separate test profile and plays the Scythe Revenant duel. Verify it with the Unreal Python interpreter and **Tests/check_haunts.py**.

Frontier uses its own frontier_ files under Saved/SaveGames. The original Path map remains separate. The game saves when you travel, upgrade the blade or rest. Closing during combat can return you to the start of that encounter.

**verify-frontier.bat** checks for an open Unreal session, builds the editor module, runs a scripted hunt in performance mode with a fresh test profile and then reloads it at the cinematic settings for a tour and a second hunt. The final check validates the two victories, blade upgrade, restored save, arrivals and 52 fresh screenshots. Only test_frontier_ progress is reset. Look in Saved/Test for screenshots and Saved/frontier.log and Saved/tour.log for observations.

To check the two harder fights, run **test-adversaries.bat** after a successful tour. It continues from the test save, fights the Knight, rests at home and takes on the Sorcerer. Run the bundled Unreal Python interpreter with `Tests/check_frontier.py --adversaries` to verify all four wins and 56 captures.

## Visual references

Compare the [Lanternwood trail](Previews/Frontier-LampTrail.png) with [Hostile Lantern Road](Reference%20Art/Environments/Hostile%20Lantern%20Road.jpg). The reference shows the next details to work on, including curved iron supports, lanterns suspended from chains and mist between the trees. For settlement entrances, see [Lanternwood Palisade at Night](Reference%20Art/Environments/Lanternwood%20Palisade%20at%20Night.jpg) and [Sunlit Lanternwood Checkpoint](Reference%20Art/Environments/Sunlit%20Lanternwood%20Checkpoint.jpg).

## Encounter checks

The running, village, horde and monster tests use offscreen rendering so keyboard input and window resizing do not interfere with the scripted route. Offscreen frame times exclude presentation to the display. Run `test-running.bat` with the game closed to check the installed performance settings during a run out and back through Golden Vale. See `Saved/running.log` for travel distances, average frame rate and frame time percentiles. Run `test-living.bat` to capture the village, fire and landscape scenes and trace the six doorways.

With the game closed, run `test-hordes.bat` followed by `python Tests/check_hordes.py` to check conversations, both packs, both target selections and two consecutive kills. Run `test-haunts.bat` followed by `python Tests/check_haunts.py` for creature close-ups and a duel.

## Work in progress

This is a playable development version. Several settlements share buildings. The hunting locations, animation, materials and terrain still need refinement. The full bestiary, weather, companion system and story remain unfinished. Rowan and Tide have separate hair, palettes and clothing but share the swordswoman's face and base rig.
