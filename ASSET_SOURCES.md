# Where the art and sound come from

Collected on 1 January 2027 from the notes inside the project (`SOURCES.md` files, `SOUND.md`, font licences, and the headers of the build scripts). "Unknown" means that the project holds no note about it; it does not mean that the asset is free. Nobody has checked the older entries against their original pages.

Apart from the front page's in-game pictures in `.github/images`, the files themselves are not in this repository. They are in the full project and, in packed form, in the released game.

## To settle before or soon after a public release

| Asset | In the released game? | Why |
|---|---|---|
| `SourceAssets/UI/places.jpg`, the pictures in the travel menu | Yes | Looks like crops of the project's reference pictures. Stuart Raymor generated those with Google Gemini. |
| `SourceAssets/UI/worldmap.jpg`, the painted map | Yes | Made for this project by its own threads. How it was painted is not written down. |
| `SourceAssets/UI/interface.png`, `lettering.png`, the icons and frames | Yes | Made for this project by its own threads, after the interface reference pictures. Whether any part was cut from them is not written down. |
| `SourceAssets/audio` (39 older sounds and 4 pieces of music) | No | No note on their origin. The newer sounds have replaced them, and `Config/DefaultGame.ini` keeps them out of the packed game. |
| `SourceAssets/samples/monsters`, `monsters2`, `hearthhaven` pieces | Partly | Brought in as "supplied Light Blade art". Believed to be this project's own work, but there is no note beside them. |
| `SourceAssets/models/snake.glb`, `spider.glb` and others without a build script | Partly | No note. |

## Table

| Asset or folder | Source | Licence |
|---|---|---|
| Code, tools, tests | Made for Light Blade | No licence chosen yet |
| `SourceAssets/ArtExpansion`: creatures, rigs, motions, forest, field plants, rocks, garments, tools | Made for Light Blade by the scripts beside them | Own work |
| `SourceAssets/ArtExpansion`: cloth and leather | Poly Haven: rough_linen, fabric_leather_02 | CC0 |
| `SourceAssets/ArtExpansion`: bark, ground, rock | Poly Haven: pine_bark, bark_brown_02, mossy_rock, mud_forest, withered_grass, stony_dirt_path | CC0 |
| `SourceAssets/models/hero.glb`, `folk_m.glb`, `folk_f.glb` | `tools/build_humans.py` from MakeHuman data and the Universal Animation Library | Both noted as CC0 |
| `SourceAssets/models/props`, `trees.glb`, `patches.glb`, `weapons.glb` | `tools/build_props.py`, `tools/build_nature.py`, from Poly Haven models and own shapes | Noted as CC0 for the Poly Haven parts |
| `SourceAssets/Heroes` | Own work; face shapes from MakeHuman, leather and linen from Poly Haven | CC0 for the outside parts |
| `SourceAssets/Bosses` | Own work, modelled by script after the project's reference portraits; surfaces from Poly Haven: medieval_blocks_03, medieval_wall_01, rock_face_03 | CC0 for the surfaces |
| `SourceAssets/DeepForest/GiantTrees` | Poly Haven: island_tree_01, shrub_01, jacaranda_tree, fir_tree_01, moss_01, pine_roots, bark_willow_02, metasequoia_bark, bark_brown_02, forest_ground_04, forrest_ground_01, lichen_rock; fir sprays and moss picture are own work | CC0 |
| `SourceAssets/Gorge` | Poly Haven: rock_face_03, marble_cliff_03; water picture and models are own work | CC0 |
| `SourceAssets/TownBuildings` | Poly Haven: medieval_blocks_03, medieval_red_brick, medieval_wall_01, snow_02, plastered_wall, rough_wood, reed_roof_03, roof_slates_02, castle_wall_slates; tint, wear and leaf pictures are own work | CC0 |
| `SourceAssets/TownRooms` | Poly Haven surfaces and about 55 pieces of furniture and goods, each listed in `SourceAssets/TownRooms/SOURCES.md`; rooms and painted light are own work | CC0 |
| `SourceAssets/sky` | Poly Haven names: kloofendal_48d_partly_cloudy_puresky, qwantani_dusk_2_puresky, qwantani_night_puresky | CC0 if they are the Poly Haven files their names say |
| `SourceAssets/tex` | Most file names match Poly Haven; skin and eye maps come from `tools/build_nature.py` | CC0 where the name matches; the rest unknown |
| `SourceAssets/Magic` | `tools/prepare_magic.py` says: painted by the project's script make_fx_textures.py | Own work |
| `SourceAssets/SpiderLair`, `NightMarch`, `Outlaws`, `Lantern`, `Gallows`, `HavenSquare`, `Drifts` | Models made by this project's threads. Their import scripts use the surfaces of the towns, the gorge and the giant trees, listed above | Own work; surfaces CC0 |
| `SourceAssets/samples`: swordswoman, blacksmith, guild hall, rootcoil-serpent, meadow, fire-sword | Made in this project by its own scripts | Own work |
| `SourceAssets/sound` | See "Sound" | CC0, MIT, own work |
| `SourceAssets/UI/lettering.*`, Barlow font | Barlow, text in `SourceAssets/UI/Barlow-OFL.txt` | SIL Open Font License 1.1 |
| `SourceAssets/fonts` | Cinzel and Alegreya Sans, texts beside them | SIL Open Font License 1.1 |
| `Previews/Frontier-Swordswoman.png`, a portrait the game reads | Picture of this project's own swordswoman model | Own work |
| `Reference Art`: monster portraits | Their notes say: made with an image generator from the project's reference pictures | Generated with Google Gemini by Stuart Raymor; not in the game files |
| `Reference Art`: everything else | Generated with Google Gemini by Stuart Raymor | Generated pictures. Not shipped, except as described for `places.jpg` |
| Unreal Engine 5.9 parts in the packed game | Epic Games | Unreal Engine EULA |

## Sound

From `SOUND.md`:

- Kenney (kenney.nl), OpenGameArt authors, and Freesound clips from FSD50K marked CC0, all through the npm package game-sound-effects 0.2.6. CC0 1.0. `SOUND.md` lists each file.
- Instruments: MuseScore General soundfont. Copyright 2018-2021 S. Christian Collins, 2014-2017 Michael Cowgill, 2000-2008 Frank Wen, and others. MIT licence, with parts in the public domain (Versilian Studios Chamber Orchestra, CC0). Full text: `SourceAssets/sound/MuseScore_General_License.md`; it goes into the packed game.
- Melodies, creature voices, wind, thunder and magic were written or synthesised for Light Blade.
