# Light Blade

Light Blade is a Windows action RPG built in C++ with Unreal Engine 5.9. The playable level is [Frontier](Content/LightBlade/World/Frontier.umap). Start here for a local build or see [Contributing](CONTRIBUTING.md) for the code map and tests.

## First run

1. Install Unreal Engine 5.9, Visual Studio C++ tools for x64 and a compatible Windows SDK. Keep the complete project together, including `Content`, `SourceAssets` and `Reference Art`. The live terrain reads files from [SourceAssets/world](SourceAssets/world) and the HUD uses a local atlas.
2. Open PowerShell in the folder containing [LightBlade.uproject](LightBlade.uproject). Run `./tools/Find-Engine.ps1`. The launchers look in your user folder and Program Files under `Epic Games\UE_5.9`. For a custom install set `$env:LIGHTBLADE_UE = 'C:\Unreal\UE_5.9'` to the folder containing `Engine`.
3. With the editor and game idle, run the following commands. The first command checks the combat and arrow-key code without loading Unreal. The build creates a Development Editor DLL.

```powershell
./run-combat-tests.bat
./build-unreal.bat
./play-village-roads.bat
```

## Which launcher should I use?

| Command | Where you start | Progress |
| --- | --- | --- |
| `./play-village-roads.bat` | Golden Vale on the first visit, with Kaelen and the expanded art | Separate `roads_preview_` saves |
| `./play-wolf-demon.bat` | Hollowpine Road at night with the expanded art | Separate `diremaw_preview_` saves |
| `./play-light-blade.bat` | Regular campaign | Campaign saves |
| `./play-light-blade.bat cinematic` | The same as the regular campaign, kept for older shortcuts | Campaign saves |
| `./play-light-blade-fast.bat` | Regular campaign with the lighter graphics settings | Campaign saves |
| `./play-village-roads-fast.bat` | Golden Vale with the lighter graphics settings | Separate `roads_preview_` saves |

The first four start in Beautiful mode, which ran at about 13 to 19 frames a second on a Radeon 740M at 1280 × 720. The fast ones trade shadows, haze and texture detail for speed.

The regular campaign, cinematic launcher and two art previews share [the same art selection](tools/field-art.bat). They start in Kaelen's green travelling coat. Press **T** to swap outfits. The campaign keeps its own saves and starting location. The previews run at 1280 × 720 and 100% screen percentage. Rebuild after C++ edits. Avoid running multiple Unreal sessions on the integrated GPU.

## Try the village roads

* Talk to Edric, the watch captain in Hearthhaven, with **G**. Defeat a monster and speak to him again for 8 gold. **F1** shows your progress. **F4** or **M** marks the village in green and shows when you can claim your reward. Cobb, Bran and Nils offer longer hunts. You can carry one bounty and one parcel together. Each bounty pays once per watch. Rest keeps an unfinished hunt active.
* Turn in a hunt to earn a local discount until you rest. Open **F3** by Mina after Edric’s hunt, Nessa after Cobb’s, Yara after Bran’s or Isa after Nils’s. Each of the four supplies costs one gold less there. Caravan prices and crafting costs stay the same.
* Speak to Wren, the shepherd in Greenvale, with **G**. Use **F4** to visit the Golden Vale. Keep a wild animal near the centre of your view until its name tag turns gold. Find three different species. Stags and hinds both count as deer. Check **F1** for the species you still need, then return to Wren for nine gold. Each watch offers one paid survey.
* Watch the Golden Vale verges for deer, hares, squirrels and coyotes. Approach quietly to see the animals feed. A passing wagon or nearby monster can send the whole group running.
* Follow the cart tracks in Golden Vale. Look for the ivory cart on the minimap, walk beside the merchant and press **G** to take a parcel. **M** or **F4** shows the recipient and highlights their settlement in blue. Follow the blue and white dot on the minimap to the recipient and press **G**. Each route pays once per watch.
* For an extra **5 gold**, travel alongside the sender's cart for **10 metres** after accepting a parcel. It pauses for conversation. Stay beside it, take short steps as it rolls and let it catch up. The counter below your portrait tracks progress. The recipient pays both amounts together. You can also leave right away for the regular delivery fee.
* Deliver parcels on **three different routes** in the same watch. Check **F1** for your progress. Find Orren near the Hearthhaven market and press **G** for a **12 gold guild bonus** before you rest. If you carry a parcel for Orren, press **G** once to hand it over and again for the bonus. He pays once per watch.
* In Greenvale, look for Nessa by the mill road. Villagers offer supplies when you have room. **H** returns you to Hearthhaven outside combat. **B** in town changes the watch, restores supplies and repopulates the wilds. An undelivered parcel stays in your bag.
* Nine residents follow short routes in seven settlements. Approach to get their attention, then press **G** to talk. People with fixed stalls and delivery contacts stay at their posts.
* Open **F3** beside a cart or a villager showing **Trade**. Click a price at the bottom of Supplies to buy one item. Healing costs 5 gold, focus 4, stamina 3 and a ward 8. Pouches hold five of each tonic and three wards. **G** still handles deliveries, conversation and free gifts.
* Look for **F3 Craft** to spend hunting materials or spider silk. Elsbeth in Hearthhaven makes a healing draught for two materials or a focus tonic for one silk. Wren in Greenvale makes a stamina tonic for one material or a ward for two silk. These materials also temper your blade, so check the recipe before clicking. You can talk with **G** without spending them.
* Use the arrows to run and hold **Shift** to sprint. Move the mouse to look around, hold **Left Alt** for the pointer and scroll to zoom. **Backspace** returns you to the nearest arrival point outside combat.
* Use **1–4** for sword techniques, **5–8** for magic and **9** to cycle elements. The default supply keys are **Q** for healing, **W** for focus, **E** for stamina and **R** for a ward.

See the [graphics guide](GRAPHICS.md), [world guide](FRONTIER.md), [bestiary](BESTIARY.md), [forest handoff](FOREST_HANDOFF.md) and [art handoff](ART_EXPANSION_HANDOFF.md).
