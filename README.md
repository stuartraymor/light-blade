<p align="center">
  <img src=".github/images/banner.jpg" alt="Light Blade: a hooded swordsman on a meadow path at sunset" width="100%">
</p>

<p align="center">
  <b>A dark fantasy adventure for Windows.</b><br>
  Walk an open world with a hooded swordsman: lit towns full of people, houses you can enter,<br>
  a deep forest that turns black at night, bandit camps, packs of monsters, and three bosses in their own ruins.
</p>

<p align="center">
  <a href="https://stuartraymor.github.io/light-blade/"><b>Visit the website</b></a><br><br>
  <a href="https://github.com/stuartraymor/light-blade/releases/latest/download/LightBlade-Setup.exe"><img src="https://img.shields.io/badge/Download_for_Windows-c8873a?style=for-the-badge" alt="Download for Windows" height="42"></a><br>
  <sub>About 4 GB to download, 9 GB free while installing. Windows 10 or 11 (64-bit), DirectX 12 graphics card, 16 GB of memory.<br>
  Windows may warn that the setup file isn't signed: choose <b>More info</b>, then <b>Run anyway</b>. <a href="https://github.com/stuartraymor/light-blade/releases/latest">All files and notes</a></sub>
</p>

| | |
|---|---|
| ![A paved town street hung with flags](.github/images/town.jpg) | ![A lamplit gate in the forest at night](.github/images/gate-at-night.jpg) |
| ![The deep forest by day, with huge roots across the path](.github/images/deep-forest.jpg) | ![Creatures with glowing eyes waiting on the moor at night](.github/images/moor-at-night.jpg) |
| ![The training square of Hearthhaven](.github/images/hearthhaven.jpg) | ![A boss waiting in a flooded cathedral](.github/images/boss.jpg) |

All pictures are from the game.

## Controls

| Keys | What they do |
|---|---|
| Arrow keys, Shift | Walk, sprint |
| Mouse | Look around |
| Left click, right click, Space | Attack, defend, shield |
| 1 to 4 | Sword moves |
| 5 to 8, 9 | Magic, change the element |
| Q, W, E, R | Healing, focus, stamina, ward |
| G | Talk |
| M | Map |
| H | Go home |
| B | Rest in town |
| F5 | Settings |

## What is here, and what is not

This repository holds the code, the tools that build the world, the tests and the notes. **Models, textures, sounds and maps are not in it**, so a clone alone cannot start the game. They are about 26 GB and are kept with the full project.

Where the art and sound come from: [ASSET_SOURCES.md](ASSET_SOURCES.md).

No licence has been chosen for the code yet. Until there is one, all rights are reserved.

## Building, with the full project

1. Install Unreal Engine 5.9, Visual Studio Build Tools 2022 (C++ tools, MSVC 14.44) and Windows SDK 10.0.26100.
2. Put the full project's `Content`, `SourceAssets`, `Reference Art` and `Previews` folders beside this code.
3. Run `run-combat-tests.bat`, then `build-unreal.bat`, then `play-village-roads.bat`.

`run-combat-tests.bat` checks the combat rules without Unreal and needs only this repository and the C++ tools.
If Unreal is somewhere unusual, set `LIGHTBLADE_UE` to its folder.

## Finding your way around

| Place | What |
|---|---|
| `Source/LightBlade/World` | Land, forest, light, boss places, camps |
| `Source/LightBlade/Settlement` | Towns, houses, rooms, people |
| `Source/LightBlade/Encounters` | Fights, packs, saves |
| `Source/LightBlade/Creatures` | Animals and monsters |
| `Source/LightBlade/Core` | Combat rules, testable without Unreal |
| `tools`, `build-*.bat` | Import models and make materials |
| `Tests` | Scripted walks, fights and pictures |
| `installer` | The Windows setup file and its tests |

[Developer guide](DEVELOPING.md) · [World](FRONTIER.md) · [Forest](FOREST_HANDOFF.md) · [Graphics](GRAPHICS.md) · [Bestiary](BESTIARY.md) · [Sound](SOUND.md) · [Contributing](CONTRIBUTING.md)

Some links in the notes point to models and pictures that are only in the full project.

## Credits

Light Blade uses Unreal® Engine. Unreal® is a trademark or registered trademark of Epic Games, Inc. in the United States of America and elsewhere. Unreal® Engine, Copyright 1998 – 2027, Epic Games, Inc. All rights reserved.
