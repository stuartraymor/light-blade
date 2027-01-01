# Light Blade

A dark fantasy adventure for Windows, made with C++ and Unreal Engine 5.9. Walk an open world with a hooded swordsman: lit towns full of people, houses you can enter, a deep forest that turns black at night, bandit camps, packs of monsters, and three bosses in their own ruins.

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

## Controls

Arrow keys walk, Shift sprints, the mouse looks. Left click attacks, right click defends, Space shields. 1 to 4 are sword moves, 5 to 8 magic, 9 changes the element. Q, W, E and R use supplies. G talks, M opens the map, H goes home, B rests in town, F5 opens the settings.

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

[Developer guide](DEVELOPING.md) · [World](FRONTIER.md) · [Forest](FOREST_HANDOFF.md) · [Graphics](GRAPHICS.md) · [Bestiary](BESTIARY.md) · [Sound](SOUND.md) · [Contributing](CONTRIBUTING.md)

Some links in the notes point to models and pictures that are only in the full project.

## Credits

Light Blade uses Unreal® Engine. Unreal® is a trademark or registered trademark of Epic Games, Inc. in the United States of America and elsewhere. Unreal® Engine, Copyright 1998 – 2027, Epic Games, Inc. All rights reserved.
