# Light Blade art sources

This inventory applies to the art branch only. Keep the parent project's asset records with the handoff. No reference pictures were baked into materials. The capture files show renders from a local Unreal Engine 5.9 commandlet. They are review images, separate from the runtime assets.

| Content | Origin and credit |
| --- | --- |
| Creature geometry, rigs, procedural surfaces and authored motions | Original for Light Blade. The inspected project ghoul_wolf is a compatibility reference. See Creatures/README.md, Horde/README.md and Pack/README.md. |
| Hero and townsfolk | Project models hero.glb, folk_m.glb and folk_f.glb. The existing build_humans.py generator identifies CC0 MakeHuman data and Universal Animation Library inputs. Project face masks, eye and skin maps are described in Characters/CHARACTERS.md. Retain the project's original provenance records. New equipment, garment modifications, job motions and cloth panels are original. |
| Character tile maps | Project copies of [Rough Linen](https://polyhaven.com/a/rough_linen) and [Fabric Leather 02](https://polyhaven.com/a/fabric_leather_02). |
| Forest | Original trees, ground meshes and foliage sprites. Project [Pine Bark](https://polyhaven.com/a/pine_bark) and [Bark Brown 02](https://polyhaven.com/a/bark_brown_02), also a 4K copy of Bark Brown 02. |
| Sunfield | Original procedural foliage, rocks, terrain and linear blade maps. SourceAssets/tex supplies the existing [Mossy Rock](https://polyhaven.com/a/mossy_rock), [Mud Forest](https://polyhaven.com/a/mud_forest), [Withered Grass](https://polyhaven.com/a/withered_grass) and [Stony Dirt Path](https://polyhaven.com/a/stony_dirt_path) sets. |
| Capture scene | Project Kloofendal 48d Partly Cloudy and Qwantani Night panoramas in existing project sky materials for temporary review lighting and backgrounds. Unreal Engine built-in assets and glTF material parents are referenced by package path and require the engine and its import plugins. No engine binaries or plugin content are redistributed. |

The linked Poly Haven asset sets use the [CC0 asset license](https://polyhaven.com/license), which does not require attribution. Project-supplied files were identified by the local source names and build scripts. The upstream chain for every historical project file has not been independently audited. Confirm the original project's dependency records before external release.

Tools used for authoring include Unreal Engine, Python, NumPy, Pillow and trimesh. Their installations are not included. Rebuild scripts rely on the same source layout as the parent project.
