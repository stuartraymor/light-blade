# Creature study set

Original procedural skeletal models in glTF metres, Y up, +Z forward. Meshes, skin, noise textures and motion were created here. No externally sourced meshes, textures, animations or reference pixels are embedded. Python, NumPy and Pillow are build dependencies only. Project-provided art informed the silhouettes. The project ghoul_wolf.glb was inspected for joint names and vertex paint conventions. Its quadruped bind pose and animation graph are incompatible with the large biped. Import as new skeletons and keep separate destinations. No existing skeleton edits are needed.

## Rebuild

Run Python 3 with numpy and Pillow in this folder. The exporter writes to the script directory and replaces only the selected generated file. Use a copy to preserve the authored exports.

- python diremaw.py builds the first Diremaw. Add --low to generate the crowd option.
- python diremaw.py --alpha builds the featured scarred wolf. Use --alpha --low for its smaller matching rig.
- python diremaw.py Hart builds the antlered forest horror. Substitute Griever, Shroud, Vesper, Blackthorn, Brood, Carrion or Whelp for the remaining designs.
- --4k optionally raises the full wolf's 2048 maps to 4096 when regenerating. Shipped maps are embedded 2048 wolf, 512 reduced wolf and 1024 others. The 4K option has no effect on the other families.
- python verify.py reads every GLB and checks headers, accessor bounds used by indices and joints, finite vectors, unit normals, normalized weights, timing and quaternion norms. These checks passed on the delivered exports.

| Model | Triangles | Joints | Clips |
|---|---:|---:|---:|
| Diremaw / Low | 79,992 / 13,008 | 34 | 0 |
| DiremawAlpha / Low | 150,872 / 19,584 | 34 | 8 |
| Hart | 56,508 | 29 | 8 |
| Griever | 58,236 | 29 | 8 |
| Shroud | 61,820 | 29 | 8 |
| Vesper | 75,708 | 31 | 8 |
| Blackthorn | 66,064 | 29 | 8 |
| Brood | 37,532 | 21 | 4 |
| Carrion | 31,912 | 22 | 4 |
| Whelp | 32,296 | 22 | 4 |

## Review and import

The Water Sword and Fire Sword wolf battles show a hunched biped with a pronounced shoulder shelf, raised spines, oversized hands and an exposed lower jaw. A source geometry review prompted Alpha's chin fringe, shoulder bone chips, narrower brow and longer swept mane. Antlered Forest Horror, Moonlit Antlered Horde, Whisperfang Horde, Graveyard Revenant, Dark Forest Creature Group and Spiders and Centipedes guided the remaining studies. Hart emphasizes the branching antlers and exposed rib cage. The other skeletal bipeds share that body plan, with a plated knight, veiled stalker, winged gargoyle and ragged graveyard undead. Carrion and Whelp form a related pack pair. Use actor scale for smaller Whelps.

Preserve COLOR_0 and multiply by the sRGB base texture. Without this the meshes look gray. ORM is linear occlusion R, roughness G and metallic B. For steel use a constant 0.88 metallic instead. Use tangent-space normals, verify glTF green-channel conversion, retain warm emissive eyes. The surface grain is procedural, shared across slots within a model. It needs further dedicated fur and skin texture work. For integrated graphics prefer reduced wolves and limit simultaneous close enemies. The reduced wolves use compatible joints but are separate exports, not configured Unreal LODs. No FPS target has been measured here.

Survey, Walk, Run, Bite, Lunge, Rake, Stagger and Fall are authored test motions for Alpha and the skeletal family. All share A_Diremaw_ clip prefixes. Isolate imports by model. Prowl, Rush, Snap and Breath are quadruped and spider tests. No root motion displacement on root, no notifies, physics assets or retarget setup are authored here. Additional wing joints are unkeyed. Expect foot sliding, overlap between layered anatomy and armor, and ground penetration in fall or stride poses until hand cleanup. Hair locks are geometric spikes. These are editable studies, short of cinematic close-up signoff. Refer to the integration handoff for actual Unreal import and screenshot status.

## Rime winter coat revision

The first Unreal Diremaw capture lost most of the dark brow and cheek contours against the forest. The new Rime variant accents those planes with silver guard hairs, raised brows, whiskers, wider ears, hanging cheek locks and a swept shoulder mantle. The source geometry review also revealed a gap under the chin, corrected by lifting the fringe roots. The mantle uses modeled locks and dedicated directional GuardHair and GuardNormal textures on the hair slot. Keep the hair nonmetallic and multiply the guard hair color by vertex paint. Use the same 34 joints and 8 test clips as Alpha.

Run python diremaw.py --rime for SK_DiremawRime (177,280 triangles) or append --low for the 26,528 triangle crowd export. Both passed verify.py. This is still a coarse clump treatment, with visible transitions from fur to bare hide. Inspect it in motion at target distance before replacing another variant.

## Defiant melee revision

The Rime Unreal capture showed glossy bare limbs, a hard transition between the deltoid and arm, simplified wrists and small gaps at claw roots. Defiant replaces the finger arcs and claws, moves digit pivots, adds extensor tendons, fills wrist and elbow transitions, adds patella and hock contours, and grows tapered guard locks from area-weighted samples of the skinned surfaces. Its brow, lips, throat and nasal wrinkles support the new threat display. Bind rotations remain neutral. Evaluate A_Diremaw_Defiance at 1.10 seconds of the 2.40 second clip for a crouched open-jaw snarl.

Run python diremaw.py --defiant for the close-up study SK_DiremawDefiant (370,380 triangles, 34 joints, 9 clips). Append --low for SK_DiremawDefiant_Low (51,624 triangles). Keep this pair on its own skeleton to preserve the altered digit pivots. Full detail is expensive and is intended for solo close-up evaluation. Both pass verify.py. A CPU-skinned frame at 1.10 seconds confirmed that the jaw, arms and fingers moved into the threat display. Check near-arm foreshortening and hair overlap in UE before use. These short geometric locks remain more angular than a full groom.

The separate Horde folder extends the other bipedal enemies. Its README covers the changed proportions and review findings.
