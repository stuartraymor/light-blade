# Whisperfang hunting pack

Three original alternatives to the first Pack capture. These are forked from the project's own pack.py, diremaw.py and verify.py. All surfaces and meshes are generated locally. No external assets or artwork are embedded. See Moonlit Antlered Horde, Whisperfang Horde and Spiders and Centipedes under Reference Art/Monsters for the primary visual targets.

| Mesh | Triangles | Joints | Relative scale | Changes |
| --- | ---: | ---: | ---: | --- |
| SK_BroodRegent | 78,044 | 21 | 1.25 | Raised knees, compound eye group, fanged chelicerae, abdominal scutes, segmented leg guards, bristles |
| SK_CarrionFang | 64,136 | 22 | 1.10 | Long skull, recessed face planes, exposed ribs and vertebrae, narrowed haunches, individual toe tendons |
| SK_WhelpCinder | 81,288 | 22 | 0.73 | Paired curled horns, ember eyes, shorter stature, dorsal bristles and hooked claws |

Built in metres, Y up and +Z forward. Relative scales are baked into mesh and bind transforms. Import each file using a fresh skeleton in its own folder. Do not assign an existing character rig. Jaw, shoulders and feet are weighted on the hounds. The arachnid has independently articulated paired femur and tibia chains. Each file includes Prowl, Rush, Snap and Breath. Attack timing, contact, hit response, death animation and gameplay integration remain to be reviewed or authored. These are first-pass skinned models assembled from intersecting surfaces, with 1K texture detail and vertex tint. Inspect seams during extreme poses. No dedicated hand-optimized LOD is bundled.

Run the following in this folder with Python 3.13, NumPy and Pillow. The first three commands replace only the named generated GLBs. Verification checks lengths, finite attributes, index ranges, skin weights, normal lengths, bind matrix counts, animation key times and quaternion lengths.

~~~sh
python build.py Brood
python build.py Carrion
python build.py Whelp
python verify.py
~~~
